#[compute]

#version 450

#VERSION_DEFINES

// FellowEngine volumetric clouds (docs/decisions/0109-volumetric-clouds.md), after Schneider's Nubis (Horizon Zero
// Dawn, SIGGRAPH 2015/2017) and Hillaire's physically based clouds (SIGGRAPH 2016): a layer of clouds in a spherical
// shell over the ground, its density from tileable 3D noise (Perlin-Worley for the shapes, Worley for the eroded
// edges) under a coverage, lit by the sun (Beer-Lambert with Wrenninge's multiple-scattering octaves and a dual-lobe
// Henyey-Greenstein phase) and an ambient term from the sky.
//
// MODE_NOISE_SHAPE: the 128^3 shape noise (r: Perlin-Worley, gba: Worley octaves).
// MODE_NOISE_DETAIL: the 32^3 detail noise (rgb: Worley octaves).
// MODE_TRACE: the clouds seen from the camera, at half resolution, one ray per pixel (rgb: the in-scattered light, a:
// the transmittance). With the sky atmosphere (decision 0108) the sun reaches each sample through the atmosphere's
// transmittance (orange at sunset) and the sky's light comes from its sky-view table.
// MODE_TEMPORAL: this frame's trace blended with the previous result at the reprojected position.
// MODE_COMPOSITE: the clouds over the sky's pixels of the colour buffer (bilinear from half resolution).
// MODE_PROBE: showers (decision 0137): the rain the clouds let fall at the camera, one thread.

#if defined(MODE_NOISE_SHAPE) || defined(MODE_NOISE_DETAIL)
layout(local_size_x = 4, local_size_y = 4, local_size_z = 4) in;
#else
layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;
#endif

layout(set = 0, binding = 0, std140) uniform Params {
	mat4 inv_view_projection; // NDC (x, y, depth * 2 - 1) to the position relative to the camera (decision 0211)
	mat4 prev_view_projection; // relative to the camera, to the previous frame's clip (the reprojection of the clouds' far points)
	vec4 camera_position; // world, metres; w: the ground's height
	vec4 sun_direction; // world, towards the sun; w: the time (s)
	vec4 sun_color; // the sun's illuminance (colour * energy)
	vec4 ambient_color; // the sky's light on the clouds' tops (without the atmosphere); w: the ground's albedo
	vec4 layer; // bottom altitude, thickness (km), coverage, density
	vec4 shape; // shape scale (1 / km), detail scale (1 / km), wind x, wind z (km / s)
	vec4 misc; // max distance (km), fade distance (km), history blend, frame
	ivec4 sizes; // trace w, h; screen w, h
	ivec4 flags; // x: 1 the atmosphere's tables are bound (the sun through the atmosphere, the sky's light); y: 1 interleaved; w: 1 the detail (decision 0310), 2 its realism too (decision 0324)
	// (each frame one pixel of every 2 x 2 block traced, decision 0115); z: this frame's pixel in the block (0-3)
	vec4 flash; // a lightning flash (decision 0131): its position relative to the camera (m), the radius it lights (m)
	vec4 flash_color; // its light (colour * energy); w: 1 when there is one
	vec4 shadow; // the clouds' shadow map (decision 0133): its centre x, z (m), its side (m), the ground's height (m)
	vec4 precip; // rain shafts (decision 0135): the rain's rate (0..1), 1 when it snows
	vec4 field; // xy: the world's x, z (km) at the planet-centred frame's top, (0, PLANET_RADIUS, 0) (decision 0211)
	vec4 light; // rgb: the clouds' scattered light multiplied by it (milestone 257, post/clouds/light_color)
}
params;

// The noise's world position (km) at a planet-centred one: the frame is centred on the camera (the trace, the probe) or
// on the shadow map (decision 0211: the camera stayed on top of the planet however far it went; before, 100 km out
// it stood 1.7 km above the ground, in or over the clouds).
vec3 field_position(vec3 p) {
	return p + vec3(params.field.x, 0.0, params.field.y);
}

#define PLANET_RADIUS 6360.0
#define EXTINCTION 40.0 // per km at density 1 (clouds' extinction coefficient, about 0.04 per metre)
#define WEATHER_SCALE 0.4 // the weather's frequency relative to the shapes'
#define DOME_SPAN 0.8 // milestone 257: the share of the coverage over which a footprint's top rises to the layer's
#define DOME_CARVE 0.5 // the share of a dome's height below which the shape noise does not carve it

float hash13(vec3 p) {
	p = fract(p * 0.1031);
	p += dot(p, p.zyx + 31.32);
	return fract((p.x + p.y) * p.z);
}

vec3 hash33(vec3 p) {
	p = fract(p * vec3(0.1031, 0.1030, 0.0973));
	p += dot(p, p.yxz + 33.33);
	return fract((p.xxy + p.yxx) * p.zyx);
}

float remap(float v, float lo, float hi, float new_lo, float new_hi) {
	return new_lo + (clamp(v, lo, hi) - lo) / max(hi - lo, 1e-5) * (new_hi - new_lo);
}

#if defined(MODE_NOISE_SHAPE) || defined(MODE_NOISE_DETAIL)
layout(rgba8, set = 1, binding = 0) uniform restrict writeonly image3D noise_dest;

// Tileable Worley noise: 1 - the distance to the nearest feature point of a grid of p_cells cells per period.
float worley(vec3 p_uvw, float p_cells) {
	vec3 p = p_uvw * p_cells;
	vec3 cell = floor(p);
	float best = 1e9;
	for (int z = -1; z <= 1; z++) {
		for (int y = -1; y <= 1; y++) {
			for (int x = -1; x <= 1; x++) {
				vec3 c = cell + vec3(x, y, z);
				vec3 wrapped = mod(c, p_cells);
				vec3 feature = c + hash33(wrapped * 17.0 + 1.0);
				vec3 d = feature - p;
				best = min(best, dot(d, d));
			}
		}
	}
	return 1.0 - clamp(sqrt(best), 0.0, 1.0);
}

// Tileable gradient (Perlin) noise with period p_period, in [0, 1].
vec3 grad3(vec3 p_cell, float p_period) {
	vec3 h = hash33(mod(p_cell, p_period) * 13.0 + 7.0) * 2.0 - 1.0;
	return normalize(h + 1e-4);
}

float perlin(vec3 p_uvw, float p_period) {
	vec3 p = p_uvw * p_period;
	vec3 i = floor(p);
	vec3 f = p - i;
	vec3 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
	float n000 = dot(grad3(i + vec3(0, 0, 0), p_period), f - vec3(0, 0, 0));
	float n100 = dot(grad3(i + vec3(1, 0, 0), p_period), f - vec3(1, 0, 0));
	float n010 = dot(grad3(i + vec3(0, 1, 0), p_period), f - vec3(0, 1, 0));
	float n110 = dot(grad3(i + vec3(1, 1, 0), p_period), f - vec3(1, 1, 0));
	float n001 = dot(grad3(i + vec3(0, 0, 1), p_period), f - vec3(0, 0, 1));
	float n101 = dot(grad3(i + vec3(1, 0, 1), p_period), f - vec3(1, 0, 1));
	float n011 = dot(grad3(i + vec3(0, 1, 1), p_period), f - vec3(0, 1, 1));
	float n111 = dot(grad3(i + vec3(1, 1, 1), p_period), f - vec3(1, 1, 1));
	float n = mix(mix(mix(n000, n100, u.x), mix(n010, n110, u.x), u.y), mix(mix(n001, n101, u.x), mix(n011, n111, u.x), u.y), u.z);
	return clamp(n * 0.9 + 0.5, 0.0, 1.0);
}

void main() {
	ivec3 pos = ivec3(gl_GlobalInvocationID.xyz);
	ivec3 size = imageSize(noise_dest);
	if (any(greaterThanEqual(pos, size))) {
		return;
	}
	vec3 uvw = (vec3(pos) + 0.5) / vec3(size);
#ifdef MODE_NOISE_SHAPE
	// The octaves' sums stretched to about [0, 1] (their spread is a fifth of it), the Perlin noise then dilated by the
	// Worley noise (Schneider's Perlin-Worley: billowy shapes).
	float p = perlin(uvw, 4.0) * 0.5 + perlin(uvw, 8.0) * 0.3 + perlin(uvw, 16.0) * 0.2;
	p = clamp((p - 0.5) * 2.2 + 0.5, 0.0, 1.0);
	float w1 = worley(uvw, 4.0);
	float w2 = worley(uvw, 8.0);
	float w3 = worley(uvw, 16.0);
	float w4 = worley(uvw, 32.0);
	float wfbm = clamp((w1 * 0.625 + w2 * 0.25 + w3 * 0.125 - 0.5) * 2.0 + 0.5, 0.0, 1.0);
	float perlin_worley = remap(p, 0.0, 1.0, wfbm, 1.0);
	imageStore(noise_dest, pos, vec4(perlin_worley, w2 * 0.625 + w3 * 0.25 + w4 * 0.125, w3 * 0.625 + w4 * 0.375, w4));
#else
	float w1 = worley(uvw, 4.0);
	float w2 = worley(uvw, 8.0);
	float w3 = worley(uvw, 16.0);
	imageStore(noise_dest, pos, vec4(w1, w2, w3, 1.0));
#endif
}
#endif

#if defined(MODE_TRACE) || defined(MODE_SHADOW) || defined(MODE_PROBE)
layout(set = 0, binding = 1) uniform sampler3D shape_noise;
layout(set = 0, binding = 2) uniform sampler3D detail_noise;
#endif
#if defined(MODE_TRACE)
layout(set = 0, binding = 3) uniform sampler2D atmosphere_transmittance;
layout(set = 0, binding = 4) uniform sampler2D atmosphere_sky_view;
layout(set = 0, binding = 5) uniform sampler2D depth_buffer;
layout(rgba16f, set = 1, binding = 0) uniform restrict writeonly image2D trace_dest;
#endif
#if defined(MODE_SHADOW)
layout(r16f, set = 1, binding = 0) uniform restrict writeonly image2D shadow_dest;
#endif
#if defined(MODE_PROBE)
layout(set = 1, binding = 0, std430) restrict writeonly buffer Probe {
	vec4 value; // x: the rain's share at the camera (0..1), y: the local coverage there
}
probe;
#endif

#if defined(MODE_TRACE) || defined(MODE_SHADOW) || defined(MODE_PROBE)
#define ATMOSPHERE_TOP 6460.0

vec2 transmittance_uv(float r, float mu) {
	float H = sqrt(max(0.0, ATMOSPHERE_TOP * ATMOSPHERE_TOP - PLANET_RADIUS * PLANET_RADIUS));
	float rho = sqrt(max(0.0, r * r - PLANET_RADIUS * PLANET_RADIUS));
	float discriminant = r * r * (mu * mu - 1.0) + ATMOSPHERE_TOP * ATMOSPHERE_TOP;
	float d = max(0.0, -r * mu + sqrt(max(discriminant, 0.0)));
	float d_min = ATMOSPHERE_TOP - r;
	float d_max = rho + H;
	return vec2((d - d_min) / max(d_max - d_min, 1e-6), rho / H);
}

float ray_sphere_far(vec3 o, vec3 d, float r) {
	float b = dot(o, d);
	float c = dot(o, o) - r * r;
	float disc = b * b - c;
	if (disc < 0.0) {
		return -1.0;
	}
	return -b + sqrt(disc);
}

float ray_sphere_near(vec3 o, vec3 d, float r) {
	float b = dot(o, d);
	float c = dot(o, o) - r * r;
	float disc = b * b - c;
	if (disc < 0.0) {
		return -1.0;
	}
	return -b - sqrt(disc);
}

// The weather field at q (km) spread to about [0, 1]: decision 0109's Perlin-Worley noise (about 16 km across its
// period; its mean 0.70, its deviation 0.14). Decision 0324 (the realism): two finer octaves of the shape noise's
// Worley channels added (at 4 and 16 times its frequency, weighted 0.35 and 0.16), so that the clouds' outlines are
// rough at more scales instead of round (real clouds' are fractal, Lovejoy 1982).
float weather_field(vec3 q) {
	vec3 wq = vec3(q.x, 0.0, q.z) * params.shape.x * WEATHER_SCALE;
	float w = textureLod(shape_noise, wq, 0.0).r;
	float wn = (w - 0.70) * (1.0 / (0.14 * 3.46)) + 0.5;
	if (params.flags.w >= 2) {
		// (Milestone 257, with the domes: the finer octaves in three dimensions — flat, they were the same at every
		// height and fluted the clouds' sides with vertical streaks.)
		vec3 wf = params.flags.w == 3 ? q * (params.shape.x * WEATHER_SCALE) : wq;
		float o2 = textureLod(shape_noise, wf * 4.0 + vec3(0.37, 0.5, 0.11), 0.0).g;
		float o3 = textureLod(shape_noise, wf * 16.0 + vec3(0.13, 0.25, 0.71), 0.0).b;
		wn = (wn + (o2 - 0.47) * 0.35 + (o3 - 0.47) * 0.16) * (1.0 / 1.06);
	}
	return clamp(wn, 0.0, 1.0);
}

// The clouds' local coverage over p's ground point (the weather field; 0 in the clear, 1 in a cloud's middle).
float cloud_cover_at(vec3 p) {
	vec3 q = field_position(p) + vec3(params.shape.z, 0.0, params.shape.w) * params.sun_direction.w;
	return clamp((weather_field(q) - (1.0 - params.layer.z)) * 2.0, 0.0, 1.0);
}

// The detail noise's octaves' sum stretched to about [0, 1] (decision 0310: its mean 0.48, its deviation 0.12).
float detail_fbm(vec3 p_uvw) {
	vec3 dn = textureLod(detail_noise, p_uvw, 0.0).rgb;
	return clamp((dn.r * 0.625 + dn.g * 0.25 + dn.b * 0.125 - 0.48) * (1.0 / (0.117 * 3.46)) + 0.5, 0.0, 1.0);
}

// Density at p (km, planet-centred); p_detail: with the eroded edges (the light samples skip them). p_distance (km, from
// the camera): decision 0324's finer octaves only as far as they are more than a pixel or two.
float cloud_density_lod(vec3 p, bool p_detail, float p_distance, bool p_sharp) {
	float r = length(p);
	float h = (r - PLANET_RADIUS - params.layer.x) / params.layer.y; // 0 at the bottom, 1 at the top
	if (h < 0.0 || h > 1.0) {
		return 0.0;
	}
	vec3 wind = vec3(params.shape.z, 0.0, params.shape.w) * params.sun_direction.w;
	vec3 q = field_position(p) + wind;
	// The weather: where the clouds stand, a 2D field (the shape noise's Perlin-Worley, about 16 km across its period)
	// spread to about [0, 1] (its mean 0.70 and deviation 0.14); the clouds cover where it exceeds 1 - coverage, the
	// more the further (local coverage, from 0 at their rims to 1 in their middles).
	float wf = weather_field(q);
	float local_coverage = clamp((wf - (1.0 - params.layer.z)) * 2.0, 0.0, 1.0);
	if (local_coverage <= 0.0) {
		return 0.0;
	}
	vec3 qs = q;
	vec3 warp_field = vec3(0.0);
	if (params.flags.w >= 2) {
		// Decision 0324: the shapes' coordinates warped by a smooth field (the detail noise over 10 km; typically
		// ±200 m across, ±70 m up): the noise's round cells into irregular, sheared outlines. (The edges' warp below is
		// the same field.)
		warp_field = textureLod(detail_noise, q * (0.1 * params.shape.y) + vec3(0.71, 0.23, 0.37), 0.0).rgb - 0.48;
		qs += warp_field * vec3(1.6, 0.6, 1.6);
	}
	vec4 s = textureLod(shape_noise, qs * params.shape.x, 0.0);
	float fbm = s.g * 0.625 + s.b * 0.25 + s.a * 0.125;
	float base = remap(s.r, -(1.0 - fbm), 1.0, 0.0, 1.0);
	// Flat bottoms; the tops rounded and the higher the denser the clouds stand (cumulus).
	float top = 0.3 + 0.7 * local_coverage;
	float profile = smoothstep(0.0, 0.08, h) * smoothstep(top, top * 0.3, h);
	if (params.flags.w == 3) {
		// Milestone 257: a cloud stands as a dome over its footprint — its top over a ground point rising from the rim
		// as a dome's (the footprint's depth, the weather field over its threshold, as the distance in from the rim:
		// sqrt(x (2 - x))), the tallest only where the field peaks — its base flat and broad, its upper part carved by
		// the shape noise into bulges. (The tops at 0.3 of the layer at the rims had stood the footprints up as walls:
		// clouds like boxes and, over narrow footprints, towers.)
		float x = clamp((wf - (1.0 - params.layer.z)) / max(params.layer.z * DOME_SPAN, 0.05), 0.0, 1.0);
		top = 0.03 + 0.97 * sqrt(x * (2.0 - x));
		profile = smoothstep(0.0, 0.05, h) * smoothstep(top, top * DOME_CARVE, h);
	}
	// (Milestone 257, the domes: the shape noise thresholded by the profile and the coverage, as Schneider's — where the
	// profile thins, at the domes' tops and rims, only the noise's crests stay: bulges. Thresholding the product, the
	// noise's narrow spread (0.55-1) moved the surface by a few per cent of the height: flat, smooth tops.)
	float c = params.flags.w == 3 ? remap(base, 1.0 - profile * local_coverage, 1.0, 0.0, 1.0) * local_coverage : remap(base * profile, 1.0 - local_coverage, 1.0, 0.0, 1.0) * local_coverage;
	if (c <= 0.0) {
		return 0.0;
	}
	// Decision 0324: a cloud's boundary sharp (its water appears within metres of its edge, the air outside dry): the
	// density ramp at the edges made this much steeper (three times at the bottoms, the wisps, eight at the tops), the
	// inside even. The ramp had spread the edge over 100-200 m of thin cloud — a soft, cottony halo, 40 pixels wide on
	// a cloud overhead.
	float sharp = params.flags.w >= 2 && p_sharp ? mix(3.0, 8.0, clamp(h * 4.0, 0.0, 1.0)) : 1.0;
	if (!p_detail && params.flags.w >= 2) {
		return min(c * sharp, 1.0) * params.layer.w;
	}
	if (p_detail) {
		// The edges eroded by the detail noise (wispy at the bottoms, billowy at the tops).
		// Decision 0310: with the detail, the noise's features 150-600 m (a 2.5 km period): at 60-250 m they were a pixel
		// or less on clouds 5 to 15 km away.
		vec3 qd = q * params.shape.y * (params.flags.w != 0 ? 0.4 : 1.0);
		if (params.flags.w >= 2) {
			// Decision 0324: the clouds' realism. The edges' noise warped by the shapes' field (typically ±50 m at the
			// bottoms, ±25 m at the tops: ragged, wispy bases), eroded by its billows of 150-600 m (decision 0310's), then
			// bumped in and out by two finer octaves — cauliflower of 40-150 m, turbulence of 10-40 m — where the cloud
			// is thin (its edges; in and out, so that the clouds cover as much), as far as they are a pixel or more. A
			// cloud's visible surface is its outer few tens of metres (at density 1 the light goes 25 m into it): eroded
			// at 150 m and coarser it was smooth, rounded, dough-like, and read as a small near thing.
			vec3 warp = warp_field.gbr;
			qd += warp * mix(0.16, 0.08, clamp(h * 3.0, 0.0, 1.0));
			float tops = clamp(h * 4.0, 0.0, 1.0);
			float f1 = detail_fbm(qd);
			c = remap(c, mix(f1, 1.0 - f1, tops) * 0.45, 1.0, 0.0, 1.0);
			// (Milestone 257, the domes: their surfaces are mostly thin cloud, where these octaves act — at their full
			// weights the cauliflower and the turbulence covered the domes in a white foam; less of them, the billows read.)
			const bool domes = params.flags.w == 3;
			float w2 = smoothstep(25.0, 12.0, p_distance);
			if (c > 0.0 && w2 > 0.0) {
				float f2 = detail_fbm(qd * 4.0 + warp * 0.5);
				c += (mix(f2, 1.0 - f2, tops) - 0.5) * (domes ? 0.35 : 0.5) * w2 * (1.0 - smoothstep(0.3, 0.7, c));
			}
			float w3 = smoothstep(6.0, 3.0, p_distance);
			if (c > 0.0 && w3 > 0.0) {
				float f3 = detail_fbm(qd * 16.0 - warp);
				c += (mix(f3, 1.0 - f3, tops) - 0.5) * (domes ? 0.12 : 0.3) * w3 * (1.0 - smoothstep(0.15, 0.45, c));
			}
			return clamp(c * sharp, 0.0, 1.0) * params.layer.w;
		}
		vec3 dn = textureLod(detail_noise, qd, 0.0).rgb;
		float dfbm = dn.r * 0.625 + dn.g * 0.25 + dn.b * 0.125;
		float depth = 0.3;
		if (params.flags.w != 0) {
			// Decision 0310: the octaves' sum stretched to about [0, 1] (its mean 0.48 and deviation 0.12: unstretched it
			// varied the erosion by a tenth, every edge eroded alike, smooth), and eroded deeper.
			dfbm = clamp((dfbm - 0.48) * (1.0 / (0.117 * 3.46)) + 0.5, 0.0, 1.0);
			depth = 0.45;
		}
		float erosion = mix(dfbm, 1.0 - dfbm, clamp(h * 4.0, 0.0, 1.0));
		c = remap(c, erosion * depth, 1.0, 0.0, 1.0);
	}
	return max(c, 0.0) * params.layer.w;
}

float cloud_density(vec3 p, bool p_detail) {
	return cloud_density_lod(p, p_detail, 1e4, true);
}
#endif

#if defined(MODE_SHADOW)
// The clouds' shadow map (decision 0133): for each texel, a point on the ground around the camera, the sun's light that
// passes the cloud layer above it towards the sun (with the eroded edges, as the clouds are drawn: a sun seen past a
// cloud's edge lights the ground). The scene's surfaces multiply the sun by it.
void main() {
	ivec2 pos = ivec2(gl_GlobalInvocationID.xy);
	if (any(greaterThanEqual(pos, params.sizes.xy))) {
		return;
	}
	vec3 sun = params.sun_direction.xyz;
	if (sun.y < 0.01) {
		imageStore(shadow_dest, pos, vec4(1.0));
		return;
	}
	vec2 xz = ((vec2(pos) + 0.5) / vec2(params.sizes.xy) - 0.5) * params.shadow.z; // from the map's centre (m)
	// Planet-centred km around the map's centre (params.field: its x, z), on the ground.
	vec3 o = vec3(xz.x * 0.001, PLANET_RADIUS, xz.y * 0.001);
	float r_bottom = PLANET_RADIUS + params.layer.x;
	float t0 = max(ray_sphere_far(o, sun, r_bottom), 0.0);
	float t1 = ray_sphere_far(o, sun, r_bottom + params.layer.y);
	const int STEPS = 32;
	float dt = max(t1 - t0, 0.0) / float(STEPS);
	float od = 0.0;
	for (int i = 0; i < STEPS; i++) {
		od += cloud_density(o + sun * (t0 + (float(i) + 0.5) * dt), true) * EXTINCTION * dt;
		if (od > 10.0) {
			break; // no light left
		}
	}
	imageStore(shadow_dest, pos, vec4(exp(-od)));
}
#endif

#if defined(MODE_PROBE)
// Showers (decision 0137): at the camera (params.shadow.xy, m), the share of the rain the shafts let fall there (decision
// 0135): none below 0.7 of the local coverage, all of it from 0.95.
void main() {
	if (gl_LocalInvocationIndex != 0) {
		return;
	}
	float c = cloud_cover_at(vec3(0.0, PLANET_RADIUS, 0.0)); // the camera's ground point (params.field)
	probe.value = vec4(smoothstep(0.7, 0.95, c), c, 0.0, 0.0);
}
#endif

#if defined(MODE_TRACE)

float hg(float g, float cos_theta) {
	float g2 = g * g;
	return (1.0 - g2) / (4.0 * 3.14159265 * pow(max(1.0 + g2 - 2.0 * g * cos_theta, 1e-4), 1.5));
}

// The light a sample at p (its density, a step dt long) scatters towards the camera, added to L under the transmittance
// T. p_powder (decision 0310): the single scattering darkened where the cloud is thin (Schneider's powder term), the
// more the further from the sun one looks: the billows' sunlit edges dark, their middles bright; towards the sun the
// silver lining kept.
void integrate_sample(vec3 p, float p_density, float dt, vec3 sun, float cos_theta, bool atmosphere, vec3 sky_top, float r_bottom, bool p_powder, inout vec3 L, inout float T) {
	float sigma = p_density * EXTINCTION;
	// Light march towards the sun: six samples over about 2 km (the shape alone; with p_powder, the detail decision 0310,
	// its first three within 300 m with the eroded edges too: the billows shade one another).
	float od = 0.0;
	float ls = 0.05;
	vec3 lp = p;
	for (int j = 0; j < 6; j++) {
		lp += sun * ls;
		od += cloud_density(lp, p_powder && j < 3) * EXTINCTION * ls;
		ls *= 1.8;
	}
	// Multiple scattering (Wrenninge: four octaves, each with less extinction and a flatter phase; the light of the
	// later ones reaches deep into the clouds, their undersides grey rather than black).
	vec3 sun_at_p = params.sun_color.rgb;
	if (atmosphere) {
		float rp = length(p);
		sun_at_p *= textureLod(atmosphere_transmittance, transmittance_uv(rp, dot(p / rp, sun)), 0.0).rgb;
	}
	vec3 sun_light = vec3(0.0);
	float a = 1.0;
	float b = 1.0;
	float c = 1.0;
	float powder = 1.0;
	if (p_powder) {
		powder = mix(1.0, 1.0 - exp(-sigma * 0.12), 0.5 - 0.5 * cos_theta);
	}
	for (int k = 0; k < 4; k++) {
		float phase = mix(hg(0.8 * c, cos_theta), hg(-0.3 * c, cos_theta), 0.5);
		sun_light += a * phase * exp(-od * b) * sun_at_p * (k == 0 ? powder : 1.0);
		a *= 0.6;
		b *= 0.3;
		c *= 0.5;
	}
	// The sky's light from above (less at the bottoms) and the sunlit ground's from below (ambient_color.w: the
	// ground's albedo), scattered isotropically.
	float hf = clamp((length(p) - r_bottom) / params.layer.y, 0.0, 1.0);
	vec3 ground = sun_at_p * (params.ambient_color.w * max(sun.y, 0.0));
	vec3 ambient = (sky_top * mix(0.5, 1.0, hf) + ground * (1.0 - hf)) * (1.0 / (4.0 * 3.14159265));
	vec3 S = (sun_light + ambient) * sigma;
	float step_t = exp(-sigma * dt);
	L += T * (S - S * step_t) / max(sigma, 1e-5);
	T *= step_t;
}

// Decision 0324: a sample's light with the clouds' realism. The light march's first samples within 120 m with the
// finer octaves and the sharp edges (8, 16, 32, 64 m: the billows and cauliflower shade one another), on to 2 km
// (the shapes' smooth density); the cloud above (three samples to the layer's top) for the light diffused down
// through it; the single scattering, the multiple scattering by diffusion, the sky's and the ground's light.
void integrate_sample_real(vec3 p, float p_density, float dt, float p_distance, vec3 sun, float cos_theta, bool atmosphere, vec3 sky_top, float r_bottom, inout vec3 L, inout float T) {
	float sigma = p_density * EXTINCTION;
	float od = 0.0;
	float od_near = 0.0; // within 120 m: the billow the sample is on, between it and the sun
	float ls = 0.008;
	float lt = 0.0;
	for (int j = 0; j < 8; j++) {
		lt += ls;
		// (the far ones the shapes' smooth density: summed, the sharp edges' steps had drawn contours)
		// (Milestone 257, the domes: the light samples without the turbulence's octave — the light diffuses over tens of
		// metres in a cloud, so its finest bumps do not shade one another; shaded by it, the domes were speckled.)
		od += cloud_density_lod(p + sun * (lt - ls * 0.5), j < 4, params.flags.w == 3 ? max(p_distance, 6.0) : p_distance, j < 4) * EXTINCTION * ls;
		if (j == 3) {
			od_near = od;
		}
		ls *= 2.0;
	}
	// The cloud above the sample (three samples to the layer's top, the shapes): its optical depth.
	vec3 up = normalize(p);
	float hf = clamp((length(p) - r_bottom) / params.layer.y, 0.0, 1.0);
	float above = (1.0 - hf) * params.layer.y;
	float od_up = (cloud_density_lod(p + up * (above * 0.15), false, 1e4, false) + cloud_density_lod(p + up * (above * 0.45), false, 1e4, false) + cloud_density_lod(p + up * (above * 0.8), false, 1e4, false)) * EXTINCTION * above * (1.0 / 3.0);
	// The light diffused down through it (two-stream diffusion: 1 / (1 + 3/4 (1 - g) tau), g 0.85): the sun's on the
	// layer's top and the sky's — a base under a thin part lighter than under a thick one.
	float diffuse = 1.0 / (1.0 + 0.1125 * od_up);
	vec3 sun_at_p = params.sun_color.rgb;
	if (atmosphere) {
		float rp = length(p);
		sun_at_p *= textureLod(atmosphere_transmittance, transmittance_uv(rp, dot(p / rp, sun)), 0.0).rgb;
	}
	// The single scattering (the dual-lobe phase: the silver lining towards the sun), darkened where the cloud is thin
	// looking away from the sun (decision 0310's powder term).
	float powder = mix(1.0, 1.0 - exp(-sigma * 0.12), 0.5 - 0.5 * cos_theta);
	vec3 sun_light = sun_at_p * (mix(hg(0.8, cos_theta), hg(-0.3, cos_theta), 0.5) * exp(-od) * powder);
	// The multiple scattering: a thick cloud gives back most of the light it takes (its albedo over 0.8), the light
	// diffused into it falling off as 1 / (1 + 3/4 (1 - g) tau) (two-stream diffusion), not exponentially — along the
	// sun's path or down from the layer's top, whichever brings more. A cloud's sunlit side is as bright as white paper
	// in the sun (radiance 0.8 E / pi), its shaded side lit by what diffuses through it and by the sky. It builds up
	// only where the cloud is thick enough (a thin wisp has its single scattering). Wrenninge's octaves (decision
	// 0109's four, each 0.6 of the energy) had given a sunlit side a third of that: grey, dough-like (milestone 168 had
	// brightened the whole sky four times for it).
	// A billow's side turned from the sun gets less of it than one facing it (a surface's cosine, which a volume has
	// no normal for): the cloud the sun's light crosses within 120 m of the sample — none on a side facing the sun,
	// some on one it grazes, the billow itself on one turned away — dims it, down to a third.
	float buildup = 1.0 - exp(-sigma * 0.03 - od);
	float facing = 0.35 + 0.65 * exp(-0.25 * od_near);
	sun_light += sun_at_p * ((0.8 / 3.14159265) * buildup * facing * max(1.0 / (1.0 + 0.1125 * od), max(sun.y, 0.0) * diffuse));
	vec3 ground = sun_at_p * (params.ambient_color.w * max(sun.y, 0.0));
	vec3 ambient = (sky_top * diffuse + ground * (1.0 - hf) * 0.7) * (1.0 / (4.0 * 3.14159265));
	vec3 S = (sun_light + ambient) * sigma;
	float step_t = exp(-sigma * dt);
	L += T * (S - S * step_t) / max(sigma, 1e-5);
	T *= step_t;
}

// Decision 0324: the sky's in-scattered light per unit of the sun's illuminance in direction d (the atmosphere's
// sky-view table, as the sky shader reads it) and the air's transmittance from the camera at r_o along d.
vec3 sky_view_radiance(vec3 d, vec3 sun, float r_o) {
	float beta = acos(clamp(sqrt(max(0.0, r_o * r_o - PLANET_RADIUS * PLANET_RADIUS)) / r_o, -1.0, 1.0));
	float horizon_zenith = 3.14159265 - beta;
	float zenith = acos(clamp(d.y, -1.0, 1.0));
	float v = zenith < horizon_zenith ? (1.0 - sqrt(max(0.0, 1.0 - zenith / horizon_zenith))) * 0.5 : 0.5 + sqrt(clamp((zenith - horizon_zenith) / beta, 0.0, 1.0)) * 0.5;
	float az = atan(d.z, d.x) - atan(sun.z, sun.x);
	az = mod(az + 3.14159265, 2.0 * 3.14159265) - 3.14159265;
	return textureLod(atmosphere_sky_view, vec2(az / (2.0 * 3.14159265) + 0.5, v), 0.0).rgb;
}

ivec2 interleave_offset() {
	// The 2 x 2 block's pixels in a diagonal order (0, 0), (1, 1), (1, 0), (0, 1).
	int k = params.flags.z & 3;
	return ivec2((k == 1 || k == 2) ? 1 : 0, (k == 1 || k == 3) ? 1 : 0);
}

void main() {
	ivec2 pos = ivec2(gl_GlobalInvocationID.xy);
	if (params.flags.y != 0) {
		pos = pos * 2 + interleave_offset(); // one thread per 2 x 2 block
	}
	if (any(greaterThanEqual(pos, params.sizes.xy))) {
		return;
	}
	// Only where the composite can show clouds: a sky pixel among the full-resolution pixels whose bilinear sample
	// reads this one (its own 2 x 2 and a pixel around them). Under surfaces (most of an interior, a street) nothing
	// is traced.
	{
		bool sky = false;
		ivec2 base = pos * 2 - 1;
		ivec2 last = params.sizes.zw - 1;
		for (int y = 0; y < 4 && !sky; y++) {
			for (int x = 0; x < 4; x++) {
				if (texelFetch(depth_buffer, clamp(base + ivec2(x, y), ivec2(0), last), 0).r == 0.0) {
					sky = true;
					break;
				}
			}
		}
		if (!sky) {
			imageStore(trace_dest, pos, vec4(0.0, 0.0, 0.0, 1.0));
			return;
		}
	}
	vec2 uv = (vec2(pos) + 0.5) / vec2(params.sizes.xy);
	vec4 wp = params.inv_view_projection * vec4(uv * 2.0 - 1.0, 0.5, 1.0);
	vec3 d = normalize(wp.xyz / wp.w);
	// Decision 0324: the finer octaves' reach scales with the trace's pixels (the angle between neighbouring rays,
	// against 0.0019 rad: 640 pixels across 70 degrees) — at 512 x 288 their 10-40 m were noise at 6 km, at 4K they
	// reach three times as far.
	vec4 wp_right = params.inv_view_projection * vec4((uv + vec2(1.0 / float(params.sizes.x), 0.0)) * 2.0 - 1.0, 0.5, 1.0);
	float lod_scale = max(length(normalize(wp_right.xyz / wp_right.w) - d), 1e-6) * (1.0 / 0.0019);
	float cam_h = max(params.camera_position.y - params.camera_position.w, 0.0) * 0.001;
	vec3 o = vec3(0.0, PLANET_RADIUS + cam_h, 0.0); // the camera on top (params.field: its x, z)
	float r_bottom = PLANET_RADIUS + params.layer.x;
	float r_top = r_bottom + params.layer.y;
	float t0, t1;
	float r_o = length(o);
	if (r_o < r_bottom) {
		t0 = ray_sphere_far(o, d, r_bottom);
		t1 = ray_sphere_far(o, d, r_top);
		// Below the horizon the ray meets the ground first.
		float tg = ray_sphere_near(o, d, PLANET_RADIUS);
		if (tg > 0.0) {
			imageStore(trace_dest, pos, vec4(0.0, 0.0, 0.0, 1.0));
			return;
		}
	} else if (r_o < r_top) {
		t0 = 0.0;
		float tb = ray_sphere_near(o, d, r_bottom);
		t1 = tb > 0.0 ? tb : ray_sphere_far(o, d, r_top);
	} else {
		t0 = ray_sphere_near(o, d, r_top);
		t1 = ray_sphere_near(o, d, r_bottom);
		if (t1 < 0.0) {
			t1 = ray_sphere_far(o, d, r_top);
		}
	}
	float jitter = fract(52.9829189 * fract(dot(vec2(pos) + 5.588238 * float(int(params.misc.w) & 63), vec2(0.06711056, 0.00583715))));
	vec3 sun = params.sun_direction.xyz;
	float cos_theta = dot(d, sun);
	bool atmosphere = (params.flags.x & 1) != 0;
	vec3 sky_top = params.ambient_color.rgb;
	if (atmosphere) {
		// The sky's light from above (its zenith and mid-elevation radiance, over the upper hemisphere).
		vec3 zenith = textureLod(atmosphere_sky_view, vec2(0.5, 0.02), 0.0).rgb;
		vec3 mid = textureLod(atmosphere_sky_view, vec2(0.25, 0.3), 0.0).rgb;
		sky_top = (zenith + mid) * 0.5 * 3.14159265 * params.sun_color.rgb;
	}
	// Rain shafts (decision 0135): below the cloud base, under the clouds' dense parts, while it rains or snows — grey
	// curtains in the distance (not within 2 km: the rain around the camera is its own), streaked along the fall, lit
	// by the light under the clouds.
	vec3 Ls = vec3(0.0);
	float Ts = 1.0;
	if (params.precip.x > 0.0 && r_o < r_bottom && t0 > 0.0) {
		const int SHAFT_STEPS = 16;
		float ts = min(t0, 40.0); // a curtain further than 40 km is lost in the haze
		float sdt = ts / float(SHAFT_STEPS);
		float snow = params.precip.y;
		vec3 shaft_light = (sky_top * 0.25 + params.sun_color.rgb * (max(sun.y, 0.0) * 0.04)) * (mix(1.0, 2.0, snow) / (4.0 * 3.14159265));
		vec3 fall = vec3(params.shape.z, 0.0, params.shape.w) * params.sun_direction.w;
		for (int i = 0; i < SHAFT_STEPS; i++) {
			float t = (float(i) + jitter) * sdt;
			vec3 p = o + d * t;
			float hb = (length(p) - PLANET_RADIUS) / max(params.layer.x, 0.05); // 0 at the ground, 1 at the cloud base
			float dens = smoothstep(0.7, 0.95, cloud_cover_at(p)) * smoothstep(1.0, 3.0, t) * smoothstep(1.05, 0.8, hb) * smoothstep(40.0, 25.0, t);
			if (dens <= 0.0) {
				continue;
			}
			vec3 q = field_position(p) + fall;
			float streak = textureLod(shape_noise, vec3(q.x * 0.8, q.y * 0.08, q.z * 0.8) * (params.shape.x * 3.0), 0.0).g;
			float sigma = dens * params.precip.x * (0.25 + 0.75 * streak) * 0.6; // per km at the heaviest rain
			vec3 S = shaft_light * sigma;
			float st = exp(-sigma * sdt);
			Ls += Ts * (S - S * st) / max(sigma, 1e-5);
			Ts *= st;
		}
	}
	if (t0 < 0.0 || t1 <= t0 || t0 > params.misc.x) {
		imageStore(trace_dest, pos, vec4(Ls, Ts));
		return;
	}
	t1 = min(t1, params.misc.x);
	vec3 L = vec3(0.0);
	float T = 1.0;
	float first_hit = -1.0;
	float depth_sum = 0.0; // decision 0324: the clouds' mean distance, weighted by the light each sample hides
	float depth_weight = 0.0;
	if (params.flags.w != 0) {
		// Decision 0310: coarse steps (the shape alone) through the clear air; on meeting a cloud, back a coarse step and
		// on in fine steps with the detail (25 m near the camera, longer with the distance); coarse again after eight
		// empty fine samples (not back again until the shape has been clear). At most 160 samples.
		float dt_coarse = max((t1 - t0) / 48.0, 0.05);
		float t = t0 + jitter * dt_coarse;
		bool fine = false;
		bool can_back = true;
		int empty = 0;
		for (int i = 0; i < 160 && t < t1; i++) {
			vec3 p = o + d * t;
			if (!fine) {
				if (cloud_density(p, false) > 0.0) {
					fine = true;
					empty = 0;
					if (can_back) {
						t = max(t - dt_coarse * (1.0 - jitter * 0.5), t0);
					}
					can_back = false;
					continue;
				}
				can_back = true;
				t += dt_coarse;
				continue;
			}
			bool real = params.flags.w >= 2;
			// Decision 0324: finer steps for the finer octaves (12 m near the camera, 21 m at 3 km).
			float dt = min(real ? 0.012 + t * 0.003 : 0.025 + t * 0.004, dt_coarse);
			if ((params.flags.x & 2) != 0 && T < 0.25) {
				// Milestone 269 (decision 0411): deep in a cloud — under a quarter of the light behind it still showing —
				// a sample counts for a quarter or less: twice the step.
				dt = min(dt * 2.0, dt_coarse);
			}
			float density = cloud_density_lod(p, true, real ? t * lod_scale : 1e4, true);
			if (density <= 0.0) {
				empty++;
				if (empty > 8) {
					fine = false;
				}
				t += dt;
				continue;
			}
			empty = 0;
			if (first_hit < 0.0) {
				first_hit = t;
			}
			if (real) {
				float T_before = T;
				integrate_sample_real(p, density, dt, t * lod_scale, sun, cos_theta, atmosphere, sky_top, r_bottom, L, T);
				depth_sum += (T_before - T) * t;
				depth_weight += T_before - T;
			} else {
				integrate_sample(p, density, dt, sun, cos_theta, atmosphere, sky_top, r_bottom, true, L, T);
			}
			if (T < 0.01) {
				T = 0.0;
				break;
			}
			t += dt;
		}
	} else {
		const int STEPS = 64;
		float dt = (t1 - t0) / float(STEPS);
		for (int i = 0; i < STEPS; i++) {
			float t = t0 + (float(i) + jitter) * dt;
			vec3 p = o + d * t;
			float density = cloud_density(p, true);
			if (density <= 0.0) {
				continue;
			}
			if (first_hit < 0.0) {
				first_hit = t;
			}
			integrate_sample(p, density, dt, sun, cos_theta, atmosphere, sky_top, r_bottom, false, L, T);
			if (T < 0.01) {
				T = 0.0;
				break;
			}
		}
	}
	L *= params.light.rgb; // milestone 257: the clouds' light (post/clouds/light_color), not the air's in front of them
	if (params.flags.w >= 2 && atmosphere && depth_weight > 0.0) {
		// Decision 0324: the aerial perspective — the air between the camera and the clouds (at their mean distance)
		// dims and blues their light and lays its own in-scattered light over them: a share of the sky's in-scattering
		// along the ray (to the atmosphere's top), as much as the air's optical depth to the clouds is of the whole ray's
		// (a source even along the optical depth). The sky behind is already the whole ray's; the composite puts the
		// clouds over it by their transmittance, so the share in front of them is added back where they hide the sky.
		vec3 pc = o + d * (depth_sum / depth_weight);
		float rc = length(pc);
		float mu_c = dot(pc / rc, d);
		vec3 t_air;
		vec3 front;
		if (d.y >= 0.0 || ray_sphere_near(o, d, PLANET_RADIUS) < 0.0) {
			vec3 t_inf = textureLod(atmosphere_transmittance, transmittance_uv(r_o, d.y), 0.0).rgb;
			vec3 t_beyond = textureLod(atmosphere_transmittance, transmittance_uv(rc, mu_c), 0.0).rgb;
			t_air = clamp(t_inf / max(t_beyond, vec3(1e-4)), 0.0, 1.0);
			front = sky_view_radiance(d, sun, r_o) * clamp((1.0 - t_air) / max(1.0 - t_inf, vec3(1e-4)), 0.0, 1.0);
		} else {
			// Looking down on them (the ray goes on to the ground: the table's transmittances of the reversed ray, as
			// Bruneton's), the air's own light that of the horizon's sky above them (a long path's, the source itself).
			vec3 t_cam = textureLod(atmosphere_transmittance, transmittance_uv(r_o, -d.y), 0.0).rgb;
			vec3 t_cloud = textureLod(atmosphere_transmittance, transmittance_uv(rc, -mu_c), 0.0).rgb;
			t_air = clamp(t_cloud / max(t_cam, vec3(1e-4)), 0.0, 1.0);
			vec3 h = normalize(vec3(d.x, 0.0, d.z) + vec3(0.0, 1e-3, 0.0));
			vec3 t_h = textureLod(atmosphere_transmittance, transmittance_uv(r_o, h.y), 0.0).rgb;
			front = sky_view_radiance(h, sun, r_o) / max(1.0 - t_h, vec3(0.05)) * (1.0 - t_air);
		}
		L = L * t_air + front * params.sun_color.rgb * (1.0 - T);
	} else if (first_hit > 0.0) {
		// Distant clouds fade into the sky (a stand-in for the aerial perspective over tens of kilometres).
		float fade = exp(-first_hit / params.misc.y);
		L *= fade;
		T = mix(1.0, T, fade);
	}
	imageStore(trace_dest, pos, vec4(Ls + Ts * L, Ts * T));
}
#endif

#if defined(MODE_TEMPORAL)
layout(set = 0, binding = 1) uniform sampler2D trace_tex;
layout(set = 0, binding = 2) uniform sampler2D history_tex;
layout(rgba16f, set = 1, binding = 0) uniform restrict writeonly image2D history_dest;

void main() {
	ivec2 pos = ivec2(gl_GlobalInvocationID.xy);
	if (any(greaterThanEqual(pos, params.sizes.xy))) {
		return;
	}
	vec2 uv = (vec2(pos) + 0.5) / vec2(params.sizes.xy);
	vec4 cur = texelFetch(trace_tex, pos, 0);
	// Interleaved (decision 0115): one pixel of each 2 x 2 block was traced this frame; the others hold traces of up to
	// three frames ago, at the screen positions of then. A pixel not traced follows its reprojected history, clamped to
	// this frame's traces around it (one to four in the 3 x 3), or, without history (uncovered by the camera's motion),
	// takes their mean.
	bool interleaved = params.flags.y != 0;
	ivec2 o = ivec2(0);
	bool fresh = true;
	if (interleaved) {
		int k = params.flags.z & 3;
		o = ivec2((k == 1 || k == 2) ? 1 : 0, (k == 1 || k == 3) ? 1 : 0);
		fresh = all(equal(pos & 1, o));
	}
	vec4 lo = cur;
	vec4 hi = cur;
	vec4 sum = vec4(0.0);
	float count = 0.0;
	bool first = interleaved;
	for (int y = -1; y <= 1; y++) {
		for (int x = -1; x <= 1; x++) {
			ivec2 q = clamp(pos + ivec2(x, y), ivec2(0), params.sizes.xy - 1);
			if (interleaved && !all(equal(q & 1, o))) {
				continue;
			}
			vec4 n = texelFetch(trace_tex, q, 0);
			if (first) {
				lo = n;
				hi = n;
				first = false;
			}
			lo = min(lo, n);
			hi = max(hi, n);
			sum += n;
			count += 1.0;
		}
	}
	vec4 result = (fresh || count == 0.0) ? cur : sum / count;
	if (interleaved) {
		// The history's bounds from this frame's traces in the 3 x 3 blocks around (decision 0155): within the 3 x 3
		// pixels a traced pixel has no other trace of this frame, so its history was clamped to its own trace and
		// discarded — every pixel showed one trace, each of a 2 x 2 block's from another frame (a checker of noise).
		ivec2 b = (pos & ~1) + o;
		first = true;
		for (int y = -1; y <= 1; y++) {
			for (int x = -1; x <= 1; x++) {
				ivec2 q = b + ivec2(x, y) * 2;
				if (any(lessThan(q, ivec2(0))) || any(greaterThanEqual(q, params.sizes.xy))) {
					continue;
				}
				vec4 n = texelFetch(trace_tex, q, 0);
				if (first) {
					lo = n;
					hi = n;
					first = false;
				}
				lo = min(lo, n);
				hi = max(hi, n);
			}
		}
	}
	// The clouds' far point reprojected: rotation and slow translation (the clouds are kilometres away).
	vec4 wp = params.inv_view_projection * vec4(uv * 2.0 - 1.0, 0.5, 1.0);
	vec3 dir = normalize(wp.xyz / wp.w);
	vec4 prev_clip = params.prev_view_projection * vec4(dir * 5000.0, 1.0);
	vec2 prev_uv = (prev_clip.xy / prev_clip.w) * 0.5 + 0.5;
	if (params.misc.z > 0.0 && prev_clip.w > 0.0 && all(greaterThanEqual(prev_uv, vec2(0.0))) && all(lessThanEqual(prev_uv, vec2(1.0)))) {
		// Clamped to this frame's neighbourhood (moving clouds, uncovered sky).
		vec4 hist = clamp(textureLod(history_tex, prev_uv, 0.0), lo, hi);
		// A fresh trace each fourth frame when interleaved: a lighter history keeps about the same response time.
		float blend = interleaved ? 0.7 : params.misc.z;
		result = fresh ? mix(cur, hist, blend) : hist;
	}
	imageStore(history_dest, pos, result);
}
#endif

#if defined(MODE_COMPOSITE)
layout(set = 0, binding = 1) uniform sampler2D clouds_tex;
layout(set = 0, binding = 2) uniform sampler2D depth_buffer;
layout(rgba16f, set = 1, binding = 0) uniform restrict image2D color_image;

void main() {
	ivec2 pos = ivec2(gl_GlobalInvocationID.xy);
	if (any(greaterThanEqual(pos, params.sizes.zw))) {
		return;
	}
	if (texelFetch(depth_buffer, pos, 0).r != 0.0) {
		return; // a surface in front of the sky (the clouds are kilometres away)
	}
	vec2 uv = (vec2(pos) + 0.5) / vec2(params.sizes.zw);
	vec4 c;
	if (params.flags.w >= 2) {
		// Decision 0324: the half-resolution clouds upsampled by Catmull-Rom (nine bilinear taps), clamped to their
		// 2 x 2 texels (no ringing): bilinear had blurred their edges over three or four pixels — soft, near, out of
		// focus.
		vec2 size = vec2(params.sizes.xy);
		vec2 st = uv * size - 0.5;
		vec2 f = fract(st);
		vec2 b = floor(st) + 0.5;
		vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
		vec2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
		vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
		vec2 w3 = f * f * (-0.5 + 0.5 * f);
		vec2 w12 = w1 + w2;
		vec2 o12 = w2 / w12;
		vec2 t0 = (b - 1.0) / size;
		vec2 t3 = (b + 2.0) / size;
		vec2 t12 = (b + o12) / size;
		c = vec4(0.0);
		c += textureLod(clouds_tex, vec2(t0.x, t0.y), 0.0) * w0.x * w0.y;
		c += textureLod(clouds_tex, vec2(t12.x, t0.y), 0.0) * w12.x * w0.y;
		c += textureLod(clouds_tex, vec2(t3.x, t0.y), 0.0) * w3.x * w0.y;
		c += textureLod(clouds_tex, vec2(t0.x, t12.y), 0.0) * w0.x * w12.y;
		c += textureLod(clouds_tex, vec2(t12.x, t12.y), 0.0) * w12.x * w12.y;
		c += textureLod(clouds_tex, vec2(t3.x, t12.y), 0.0) * w3.x * w12.y;
		c += textureLod(clouds_tex, vec2(t0.x, t3.y), 0.0) * w0.x * w3.y;
		c += textureLod(clouds_tex, vec2(t12.x, t3.y), 0.0) * w12.x * w3.y;
		c += textureLod(clouds_tex, vec2(t3.x, t3.y), 0.0) * w3.x * w3.y;
		ivec2 i0 = clamp(ivec2(b - 0.5), ivec2(0), params.sizes.xy - 1);
		ivec2 i1 = clamp(i0 + 1, ivec2(0), params.sizes.xy - 1);
		vec4 a00 = texelFetch(clouds_tex, i0, 0);
		vec4 a10 = texelFetch(clouds_tex, ivec2(i1.x, i0.y), 0);
		vec4 a01 = texelFetch(clouds_tex, ivec2(i0.x, i1.y), 0);
		vec4 a11 = texelFetch(clouds_tex, i1, 0);
		c = clamp(c, min(min(a00, a10), min(a01, a11)), max(max(a00, a10), max(a01, a11)));
	} else {
		c = textureLod(clouds_tex, uv, 0.0);
	}
	vec4 col = imageLoad(color_image, pos);
	col.rgb = col.rgb * c.a + c.rgb;
	if (params.flash_color.w > 0.0 && c.a < 1.0) {
		// A lightning flash inside the clouds (decision 0131): the clouds glow by how near the view ray passes to it,
		// as much as they are opaque. Here, at full resolution, every frame: the traces' accumulation over frames would
		// smear a flash of a few frames.
		vec4 wp = params.inv_view_projection * vec4(uv * 2.0 - 1.0, 0.5, 1.0);
		vec3 dir = normalize(wp.xyz / wp.w);
		vec3 to_flash = params.flash.xyz;
		float t = dot(to_flash, dir);
		if (t > 0.0) {
			float miss = length(to_flash - dir * t) / params.flash.w;
			col.rgb += params.flash_color.rgb * (exp(-miss * miss * 1.5) + 0.25 * exp(-miss)) * (1.0 - c.a);
		}
	}
	imageStore(color_image, pos, col);
}
#endif
