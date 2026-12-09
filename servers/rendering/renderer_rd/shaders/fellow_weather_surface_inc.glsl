// FellowEngine weather on surfaces (decisions 0124, 0128, 0130, 0136, 0138-0140, 0332): the rain's water (wet
// surfaces, puddles, ripples), hoarfrost, the snow's cover and its tracks, and the weathering's patina, streaks and
// damp — shared by the Forward+ and (milestone 373) Mobile scene shaders, included in their fragment stages where the
// material's normal is computed. It reads the `fellow_weather` block (FellowWeatherData `data`) and the textures
// `fellow_rain_occlusion` (the rain's heightfield), `fellow_rain_ripples` (ripples and the puddles' noise),
// `fellow_snow_tracks` and `fellow_weathering_layers`, with the renderers' samplers.
// The rain's water on a surface (decision 0124).
void fellow_wet_surface(in SceneData p_scene, in FellowWeatherData w, float wetness, float exposed, vec3 wp, vec3 gn, float wet_lod, inout vec3 r_albedo, inout float r_roughness, inout float r_metallic, inout vec3 r_normal) {
	mat4 inv_view = transpose(mat4(p_scene.inv_view_matrix[0], p_scene.inv_view_matrix[1], p_scene.inv_view_matrix[2], vec4(0.0, 0.0, 0.0, 1.0)));
	// The surface's own water: undersides stay nearly dry; porous (rough, non-metal) materials darken as water fills
	// their pores; a film makes every wet surface glossier.
	// Drying in patches (decision 0138): between wet and dry the surface is wet in patches — the puddles' noise taken as
	// the ground's lows (where the puddles stand) and highs, with a finer one at their edges and a broad one: the highs
	// dry first and wet last, the lows last and first.
	const float CELLS = 16.0;
	const mat2 ROT1 = mat2(0.8, 0.6, -0.6, 0.8);
	const mat2 ROT2 = mat2(-0.28, 0.96, -0.96, -0.28);
	float patches = (w.frost.z > 0.0 && wetness < 1.0) ? w.frost.z : 0.0;
	float wet_here = wetness;
	if (patches > 0.0) {
		vec2 puv = abs(gn.y) > 0.7 ? wp.xz : (abs(gn.x) > abs(gn.z) ? wp.zy : wp.xy);
		float lows = textureLod(sampler2D(fellow_rain_ripples, SAMPLER_LINEAR_WITH_MIPMAPS_REPEAT), puv * (0.23 / CELLS), wet_lod + log2(0.23 / CELLS)).a * 0.6;
		lows += textureLod(sampler2D(fellow_rain_ripples, SAMPLER_LINEAR_WITH_MIPMAPS_REPEAT), ROT1 * puv * (0.91 / CELLS) + vec2(0.31, 0.17), wet_lod + log2(0.91 / CELLS)).a * 0.3;
		lows += textureLod(sampler2D(fellow_rain_ripples, SAMPLER_LINEAR_WITH_MIPMAPS_REPEAT), ROT2 * puv * (3.7 / CELLS) + vec2(0.53, 0.71), wet_lod + log2(3.7 / CELLS)).a * 0.1;
		float fine = textureLod(sampler2D(fellow_rain_ripples, SAMPLER_LINEAR_WITH_MIPMAPS_REPEAT), ROT1 * puv * (11.0 / CELLS) + vec2(0.13, 0.89), wet_lod + log2(11.0 / CELLS)).a;
		// And a broad one (cells of 20 m, turned): the noise's 70 m repeat is not seen from above.
		float broad = textureLod(sampler2D(fellow_rain_ripples, SAMPLER_LINEAR_WITH_MIPMAPS_REPEAT), ROT2 * puv * (0.05 / CELLS) + vec2(0.47, 0.19), wet_lod + log2(0.05 / CELLS)).a;
		float high = 1.0 - (0.6 * lows + 0.25 * broad + 0.15 * fine);
		wet_here = mix(wetness, smoothstep(high - 0.08, high + 0.08, wetness * 1.4 - 0.2), patches);
	}
	float facing = mix(0.1, 1.0, smoothstep(-0.3, 0.3, gn.y));
	if (w.slant.z > 0.0) {
		// Wind-driven rain (decision 0139): a wall facing the wind is as wet as the ground.
		vec2 back = -w.slant.xy / max(length(w.slant.xy), 1e-4);
		facing = max(facing, smoothstep(0.0, 0.6, dot(gn.xz, back)) * w.slant.z);
	}
	float wet = wet_here * exposed * facing;
	float rough0 = r_roughness;
	float porous = (1.0 - r_metallic) * smoothstep(0.2, 0.6, rough0);
	r_albedo *= mix(1.0, 0.5, wet * porous);
	r_roughness = mix(r_roughness, min(r_roughness, 0.2), wet * 0.9);

	// Puddles on flat, rough, non-metal ground (noise thresholded by `puddles`, appearing once the surface is wet).
	// Walls and slopes have neither puddles nor the film's ripples: done.
	float flatness = smoothstep(0.95, 0.99, gn.y);
	if (flatness <= 0.0) {
		return;
	}
	// The noise: the ripple texture's alpha, a tiling value noise of 16 x 16 cells, at three scales (cells of 4.3 m,
	// 1.1 m and 27 cm; the two finer turned: no visible repeat).
	// Only where a puddle can be (flat, exposed, wet enough, rough and not metallic). Drying in patches (0138), the
	// puddles shrink to their deepest instead of fading: the threshold rises as the wetness falls.
	float puddle_amount = w.params.y;
	float puddle_wet = smoothstep(0.4, 0.9, wetness);
	if (patches > 0.0) {
		puddle_amount *= mix(1.0, smoothstep(0.15, 1.0, wetness), patches);
		puddle_wet = mix(puddle_wet, smoothstep(0.1, 0.3, wetness), patches);
	}
	float puddle = flatness * exposed * puddle_wet * (1.0 - r_metallic) * smoothstep(0.25, 0.45, rough0);
	if (puddle > 0.0 && puddle_amount > 0.0) {
		float n = textureLod(sampler2D(fellow_rain_ripples, SAMPLER_LINEAR_WITH_MIPMAPS_REPEAT), wp.xz * (0.23 / CELLS), wet_lod + log2(0.23 / CELLS)).a * 0.6;
		n += textureLod(sampler2D(fellow_rain_ripples, SAMPLER_LINEAR_WITH_MIPMAPS_REPEAT), ROT1 * wp.xz * (0.91 / CELLS) + vec2(0.31, 0.17), wet_lod + log2(0.91 / CELLS)).a * 0.3;
		n += textureLod(sampler2D(fellow_rain_ripples, SAMPLER_LINEAR_WITH_MIPMAPS_REPEAT), ROT2 * wp.xz * (3.7 / CELLS) + vec2(0.53, 0.71), wet_lod + log2(3.7 / CELLS)).a * 0.1;
		puddle *= clamp((n - 1.0 + puddle_amount) * 6.0, 0.0, 1.0);
	} else {
		puddle = 0.0;
	}

	// The rain's ripples (two lookups of the tiling texture, offset: no visible repeat), where it falls.
	vec2 slope = vec2(0.0);
	if (w.params.z > 0.0) {
		vec2 ruv = wp.xz * w.ripples.x;
		float rlod = wet_lod + log2(w.ripples.x);
		vec2 ra = textureLod(sampler2D(fellow_rain_ripples, SAMPLER_LINEAR_WITH_MIPMAPS_REPEAT), ruv, rlod).rg;
		vec2 rb = textureLod(sampler2D(fellow_rain_ripples, SAMPLER_LINEAR_WITH_MIPMAPS_REPEAT), ruv * 0.77 + vec2(0.37, 0.61), rlod + log2(0.77)).rg;
		slope = (ra + rb) * (w.ripples.y * w.params.z * exposed);
	}
	// Ice (decision 0136): frozen water does not ripple.
	slope *= 1.0 - w.frost.x;

	vec3 nw = normalize(mat3(inv_view) * r_normal);
	nw = normalize(mix(nw, normalize(vec3(-slope.x, 1.0, -slope.y)), puddle)); // standing water: flat, rippled
	nw = normalize(nw + vec3(-slope.x, 0.0, -slope.y) * (0.35 * wet * flatness * (1.0 - puddle))); // a film
	mat4 view = transpose(mat4(p_scene.view_matrix[0], p_scene.view_matrix[1], p_scene.view_matrix[2], vec4(0.0, 0.0, 0.0, 1.0)));
	r_normal = normalize(mat3(view) * nw);
	r_albedo *= mix(1.0, 0.8, puddle);
	r_roughness = mix(r_roughness, 0.03, puddle);
	r_metallic = mix(r_metallic, 0.0, puddle);
	if (w.frost.x > 0.0 && puddle > 0.0) {
		// The puddles frozen (decision 0136): dark clear ice, glossy still, a white rough rim where the ice is thin.
		float ice = puddle * w.frost.x;
		float rim = smoothstep(0.05, 0.15, puddle) * (1.0 - smoothstep(0.15, 0.3, puddle));
		r_albedo = mix(r_albedo, vec3(0.75, 0.8, 0.85), ice * (0.04 + 0.35 * rim));
		r_roughness = mix(r_roughness, 0.05 + 0.3 * rim, ice);
	}
}

// Hoarfrost (decision 0136): on what faces the sky (it cools there on a clear cold night), less on walls, none
// underneath; feathery (the puddles' noise, fine), white-grey crystals, rough, glinting.
void fellow_frost(in SceneData p_scene, in FellowWeatherData w, float frost, float exposed, vec3 wp, vec3 gn, float wet_lod, inout vec3 r_albedo, inout float r_roughness, inout float r_metallic, inout vec3 r_normal) {
	const float CELLS = 16.0;
	const mat2 ROT1 = mat2(0.8, 0.6, -0.6, 0.8);
	vec2 puv = abs(gn.y) > 0.7 ? wp.xz : (abs(gn.x) > abs(gn.z) ? wp.zy : wp.xy);
	float n = textureLod(sampler2D(fellow_rain_ripples, SAMPLER_LINEAR_WITH_MIPMAPS_REPEAT), puv * (5.0 / CELLS) + vec2(0.17, 0.59), wet_lod + log2(5.0 / CELLS)).a * 0.35;
	n += textureLod(sampler2D(fellow_rain_ripples, SAMPLER_LINEAR_WITH_MIPMAPS_REPEAT), ROT1 * puv * (19.0 / CELLS) + vec2(0.83, 0.41), wet_lod + log2(19.0 / CELLS)).a * 0.65;
	float fine = textureLod(sampler2D(fellow_rain_ripples, SAMPLER_LINEAR_WITH_MIPMAPS_REPEAT), ROT1 * puv * (47.0 / CELLS) + vec2(0.29, 0.71), wet_lod + log2(47.0 / CELLS)).a;
	float face = smoothstep(-0.2, 0.6, gn.y);
	// It grows in fine grains (5 cm), sooner in places (20 cm), and stays a thin veil, thicker here and there (the
	// finest noise): the surface shows through it.
	float grow = smoothstep(0.0, 0.3, n - 1.0 + frost * 1.3);
	float f = exposed * face * grow * min(frost * 2.0, 1.0);
	if (f <= 0.0) {
		return;
	}
	float veil = f * mix(0.2, 0.5, fine);
	r_albedo = mix(r_albedo, vec3(0.76, 0.8, 0.85), veil);
	r_roughness = mix(r_roughness, max(r_roughness, 0.75), f); // matte crystals (a gloss would mirror the sky white)
	r_metallic = mix(r_metallic, 0.0, f);
	// Glints: a crystal facing the light, here and there (cells of 5 mm).
	ivec3 cell = ivec3(floor(wp * 200.0));
	uint h = uint(cell.x) * 73856093u ^ uint(cell.y) * 19349663u ^ uint(cell.z) * 83492791u;
	h ^= h >> 16u;
	h *= 0x7feb352du;
	h ^= h >> 15u;
	h *= 0x846ca68bu;
	h ^= h >> 16u;
	float px = exp2(wet_lod) * (1.0 / 256.0); // metres per pixel
	float k = f * smoothstep(0.01, 0.004, px) * step(0.93, float(h & 0xffffu) / 65535.0);
	if (k > 0.0) {
		mat4 inv_view = transpose(mat4(p_scene.inv_view_matrix[0], p_scene.inv_view_matrix[1], p_scene.inv_view_matrix[2], vec4(0.0, 0.0, 0.0, 1.0)));
		mat4 view = transpose(mat4(p_scene.view_matrix[0], p_scene.view_matrix[1], p_scene.view_matrix[2], vec4(0.0, 0.0, 0.0, 1.0)));
		vec3 nw = normalize(mat3(inv_view) * r_normal);
		vec3 t = vec3(float((h >> 16u) & 0xffu), float((h >> 24u) & 0xffu), float(h & 0xffu)) / 127.5 - 1.0;
		r_normal = normalize(mat3(view) * normalize(mix(nw, normalize(nw + t * 0.6), k)));
		r_roughness = mix(r_roughness, 0.1, k);
	}
}

// Snow on a surface (decision 0128): it lies on what faces up (the geometry, and the material's own bumps a little),
// patchy while thin (the puddles' noise), and covers everything facing up once deep. Fresh snow: white with a little
// blue, rough, its surface smooth (the snow fills the material's relief), glinting where a crystal faces the sun.
void fellow_snow_cover(in SceneData p_scene, in FellowWeatherData w, float snow, float exposed, vec3 wp, vec3 gn, float wet_lod, inout vec3 r_albedo, inout float r_roughness, inout float r_metallic, inout vec3 r_normal) {
	mat4 inv_view = transpose(mat4(p_scene.inv_view_matrix[0], p_scene.inv_view_matrix[1], p_scene.inv_view_matrix[2], vec4(0.0, 0.0, 0.0, 1.0)));
	vec3 nw = normalize(mat3(inv_view) * r_normal);
	float up = mix(gn.y, nw.y, 0.35);
	if (up <= 0.5) {
		return;
	}
	// The noise: the puddles' (the ripple texture's alpha), cells of 2.7 m, 43 cm and 7 cm (the finest gives thin
	// snow's patches their ragged edges).
	const float CELLS = 16.0;
	const mat2 ROT1 = mat2(0.8, 0.6, -0.6, 0.8);
	const mat2 ROT2 = mat2(-0.28, 0.96, -0.96, -0.28);
	const float FINE = 2.3 / CELLS;
	vec2 fuv = ROT1 * wp.xz * FINE + vec2(0.71, 0.29);
	float flod = wet_lod + log2(FINE);
	float nc = textureLod(sampler2D(fellow_rain_ripples, SAMPLER_LINEAR_WITH_MIPMAPS_REPEAT), wp.xz * (0.37 / CELLS) + vec2(0.11, 0.43), wet_lod + log2(0.37 / CELLS)).a;
	float nf = textureLod(sampler2D(fellow_rain_ripples, SAMPLER_LINEAR_WITH_MIPMAPS_REPEAT), fuv, flod).a;
	float nx = textureLod(sampler2D(fellow_rain_ripples, SAMPLER_LINEAR_WITH_MIPMAPS_REPEAT), ROT2 * wp.xz * (14.0 / CELLS) + vec2(0.37, 0.83), wet_lod + log2(14.0 / CELLS)).a;
	float n = nc * 0.6 + nf * 0.28 + nx * 0.12;
	// How deep the snow is here (0: none, 1: it covers): the cover, none on slopes steeper than 60 degrees, thinner
	// where the noise is low.
	float depth = snow * 1.5 * smoothstep(0.5, 0.85, up) - (1.0 - n) * 0.75;
	float cover = smoothstep(0.0, 0.15, depth) * exposed;
	if (cover <= 0.0) {
		return;
	}
	// Tracks (decision 0130): how deep they go here (m; negative: a rim of pushed-up snow), from a world-anchored
	// wrapping texture around the camera. Where they reach the snow's depth the ground shows; their walls turn the
	// normal; the packed snow at their bottom is greyer and smoother.
	float track = 0.0;
	vec2 track_slope = vec2(0.0);
	if (w.snow.w > 0.5 && all(lessThan(abs(wp.xz - w.tracks.xy), vec2(w.tracks.w)))) {
		vec2 tuv = wp.xz * w.tracks.z;
		vec2 tsize = vec2(textureSize(sampler2D(fellow_snow_tracks, SAMPLER_LINEAR_REPEAT), 0));
		track = textureLod(sampler2D(fellow_snow_tracks, SAMPLER_LINEAR_REPEAT), tuv, 0.0).r;
		if (track != 0.0) {
			float tx = textureLod(sampler2D(fellow_snow_tracks, SAMPLER_LINEAR_REPEAT), tuv + vec2(1.0 / tsize.x, 0.0), 0.0).r;
			float tz = textureLod(sampler2D(fellow_snow_tracks, SAMPLER_LINEAR_REPEAT), tuv + vec2(0.0, 1.0 / tsize.y), 0.0).r;
			track_slope = vec2(tx - track, tz - track) * (w.tracks.z * tsize.x); // per metre (one texel apart)
			float sl = length(track_slope);
			track_slope *= sl > 3.0 ? 3.0 / sl : 1.0;
		}
	}
	float tdepth = clamp(track / w.snow.z, -1.0, 1.0);
	cover *= 1.0 - smoothstep(0.85, 1.0, tdepth); // the ground at the bottom of the deepest
	if (cover <= 0.0) {
		return;
	}
	float packed = max(tdepth, 0.0);
	// Its surface: smooth (it fills the material's relief), with gentle undulations of a centimetre or two (the fine
	// noise's slopes, 8 cm differences; flat where its mip levels blur it).
	const float D = 0.08;
	float nfx = textureLod(sampler2D(fellow_rain_ripples, SAMPLER_LINEAR_WITH_MIPMAPS_REPEAT), fuv + ROT1 * vec2(D, 0.0) * FINE, flod).a;
	float nfz = textureLod(sampler2D(fellow_rain_ripples, SAMPLER_LINEAR_WITH_MIPMAPS_REPEAT), fuv + ROT1 * vec2(0.0, D) * FINE, flod).a;
	vec2 slope = vec2(nfx - nf, nfz - nf) * (0.015 / D);
	// The tracks' walls: the snow's surface is -track, so its normal leans along +grad(track).
	vec3 sn = normalize(normalize(mix(nw, gn, 0.8)) + vec3(track_slope.x - slope.x, 0.0, track_slope.y - slope.y));
	float rough = mix(0.62, 0.45, packed);
	// Glints: a crystal in a cell of 8 mm, one cell in 20, turned at random; faded where a cell is under a pixel.
	if (w.snow.y > 0.0) {
		ivec3 cell = ivec3(floor(wp * 125.0));
		uint h = uint(cell.x) * 73856093u ^ uint(cell.y) * 19349663u ^ uint(cell.z) * 83492791u;
		h ^= h >> 16u;
		h *= 0x7feb352du;
		h ^= h >> 15u;
		h *= 0x846ca68bu;
		h ^= h >> 16u;
		float r = float(h & 0xffffu) / 65535.0;
		float px = exp2(wet_lod) * (1.0 / 256.0); // metres per pixel
		float k = w.snow.y * cover * (1.0 - packed) * (1.0 - w.frost.w) * smoothstep(0.016, 0.006, px) * step(0.95, r);
		if (k > 0.0) {
			vec3 t = vec3(float((h >> 16u) & 0xffu), float((h >> 24u) & 0xffu), float(h & 0xffu)) / 127.5 - 1.0;
			sn = normalize(mix(sn, normalize(sn + t * 0.5), k));
			rough = mix(rough, 0.12, k);
		}
	}
	mat4 view = transpose(mat4(p_scene.view_matrix[0], p_scene.view_matrix[1], p_scene.view_matrix[2], vec4(0.0, 0.0, 0.0, 1.0)));
	r_normal = normalize(mat3(view) * normalize(mix(nw, sn, cover)));
	vec3 snow_albedo = vec3(0.86, 0.89, 0.93) * (1.0 - 0.3 * packed);
	if (w.frost.w > 0.0) {
		// Slush (decision 0140): melting snow soaks with its water — greyer (wet snow's albedo is lower), glossier, no
		// glints, its thin parts first (where the cover is partial, the water shows).
		float sl = w.frost.w * mix(1.0, 0.7, smoothstep(0.5, 1.0, cover));
		snow_albedo = mix(snow_albedo, vec3(0.45, 0.48, 0.52), sl * 0.85);
		rough = mix(rough, 0.25, sl);
	}
	r_albedo = mix(r_albedo, snow_albedo, cover);
	r_roughness = mix(r_roughness, rough, cover);
	r_metallic = mix(r_metallic, 0.0, cover);
}

// FellowEngine weathering (decision 0332): years of weather on the opaque surfaces of the instances in a
// FellowWeathering3D's layers, from the scene's shape seen from above in horizontal layers (binding 55: each layer's
// highest surface, so that a sill is seen under the cornice above it):
// * a patina: the albedo's tone varying over metres;
// * streaks: dark lanes hanging from the nearest ledge above a wall's point (a sill, a cornice, a balcony, an eave: a
//   surface in the column just outside the wall), thinning and fading down the wall, each lane its own width, length
//   and darkness; none under a mass that rises on (a recess, a jetty: sheltered);
// * damp at the foot of a wall (the ground half a metre and a metre and a half out, the lower: not a balcony's floor
//   over the street), darker up to a ragged tide line with salt above it, and the splashes' grime in its lowest 35 cm.
// Albedo only, in the colour passes; each pattern fades to its mean where it is finer than a pixel (TAA, milestone 189).
uint fellow_wx_pcg(uvec2 v) {
	v = v * 1664525u + 1013904223u;
	v.x += v.y * 1664525u;
	v.y += v.x * 1664525u;
	v = v ^ (v >> 16u);
	v.x += v.y * 1664525u;
	v.y += v.x * 1664525u;
	v = v ^ (v >> 16u);
	return v.x;
}

float fellow_wx_hash(vec2 p_cell) {
	return float(fellow_wx_pcg(uvec2(ivec2(floor(p_cell)) + ivec2(32768)))) * (1.0 / 4294967296.0);
}

float fellow_wx_noise(vec2 p) {
	vec2 i = floor(p);
	vec2 f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(fellow_wx_hash(i), fellow_wx_hash(i + vec2(1.0, 0.0)), f.x), mix(fellow_wx_hash(i + vec2(0.0, 1.0)), fellow_wx_hash(i + vec2(1.0, 1.0)), f.x), f.y);
}

#define FELLOW_WX_EMPTY 0
#define FELLOW_WX_SURFACE 1
#define FELLOW_WX_SOLID 2

// Layer p_layer's highest surface over a point (m), nearest texel (a bilinear lookup across a ledge's edge would blend
// its height with the ground's). r_state: FELLOW_WX_EMPTY (nothing in the layer there, or outside the layers),
// FELLOW_WX_SURFACE, FELLOW_WX_SOLID (a mass rising through the layer's top: a wall, a pier).
float fellow_wx_layer(in FellowWeatherData w, int p_layer, vec2 p_xz, out int r_state) {
	r_state = FELLOW_WX_EMPTY;
	if (p_layer < 0 || p_layer >= int(w.weathering_occ2.z)) {
		return 0.0;
	}
	vec4 cc = w.weathering_centers[p_layer >> 1];
	vec2 uv = (p_xz - ((p_layer & 1) == 0 ? cc.xy : cc.zw)) * w.weathering_occ.xy + 0.5;
	if (any(lessThan(uv, vec2(0.001))) || any(greaterThan(uv, vec2(0.999)))) {
		return 0.0;
	}
	float h = textureLod(sampler2DArray(fellow_weathering_layers, SAMPLER_NEAREST_CLAMP), vec3(uv, float(p_layer)), 0.0).r;
	float span = w.weathering_occ2.y + w.weathering4.w; // the layer's box: its height and the overlap below it
	r_state = h <= 1e-6 ? FELLOW_WX_EMPTY : (h >= 1.0 - 0.01 / span ? FELLOW_WX_SOLID : FELLOW_WX_SURFACE);
	return w.weathering_occ2.x + float(p_layer + 1) * w.weathering_occ2.y - (1.0 - h) * span;
}

#define FELLOW_WX_GROUND 0 // the ground found
#define FELLOW_WX_UNSEEN 1 // under a surface above the point (an awning) or in a mass (a wall across an alley)
#define FELLOW_WX_BELOW 2 // nothing within p_reach layers: the ground is far below (a balcony's edge)

// The ground under a wall's point, seen at p_xz: the highest surface below it in its layer, or in the first layer below
// that is not empty there (down to p_reach layers).
float fellow_wx_ground(in FellowWeatherData w, int p_layer, int p_reach, vec2 p_xz, float p_y, out int r_found) {
	int st;
	float a = fellow_wx_layer(w, p_layer, p_xz, st);
	for (int i = 1; i <= 4 && st == FELLOW_WX_EMPTY && i <= p_reach; i++) {
		a = fellow_wx_layer(w, p_layer - i, p_xz, st);
	}
	r_found = st == FELLOW_WX_EMPTY ? FELLOW_WX_BELOW : ((st == FELLOW_WX_SURFACE && a <= p_y + 0.05) ? FELLOW_WX_GROUND : FELLOW_WX_UNSEEN);
	return a;
}

void fellow_weathering_apply(in SceneData p_scene, inout vec3 r_albedo, float p_metallic, vec3 p_vertex, vec3 p_geometric_normal) {
	FellowWeatherData w = fellow_weather.data;
	mat4 inv_view = transpose(mat4(p_scene.inv_view_matrix[0], p_scene.inv_view_matrix[1], p_scene.inv_view_matrix[2], vec4(0.0, 0.0, 0.0, 1.0)));
	vec3 wp = (inv_view * vec4(p_vertex, 1.0)).xyz;
	vec3 gn = normalize(mat3(inv_view) * p_geometric_normal);
	// The pixel's footprint (m): the patterns finer than it fade to their means (here, where every pixel of the quad
	// still runs: the call's condition is the draw's).
	float fp = max(length(dFdx(wp)), length(dFdy(wp)));
	float seed = w.weathering2.w;
	vec3 alb = r_albedo;

	// Patina: two octaves over the surface's own plane, about 3 m and 0.8 m across.
	vec2 puv = (abs(gn.y) > 0.7 ? wp.xz : (abs(gn.x) > abs(gn.z) ? wp.zy : wp.xy)) + seed * 17.0;
	float fine = mix(fellow_wx_noise(puv * 1.3 + 7.1), 0.5, smoothstep(0.25, 0.6, fp * 1.3));
	float pat = 0.65 * fellow_wx_noise(puv * 0.35) + 0.35 * fine;
	alb *= 1.0 + w.weathering2.y * 0.3 * (pat - 0.5);
	alb = mix(alb, alb * vec3(1.04, 1.0, 0.92), w.weathering2.y * 0.5 * smoothstep(0.55, 0.8, pat));

	if (w.weathering_occ2.z > 0.5 && abs(gn.y) < 0.6) {
		// A wall: its outward direction on the ground and the direction along it.
		vec2 nh = normalize(gn.xz + vec2(1e-5, 0.0));
		vec2 along = vec2(-nh.y, nh.x);
		float u = dot(wp.xz, along) + seed * 13.0;
		float texel = 1.0 / max(w.weathering_occ2.w, 1e-3);
		int layer = int(floor((wp.y - w.weathering_occ2.x) / w.weathering_occ2.y));

		if (w.weathering.y > 0.0) {
			// The nearest ledge above, in the column 1.2 texels out (nearest texel: never the wall's own, whose texels
			// lie inside its face): in the point's layer, else in the one above.
			vec2 col = wp.xz + nh * (1.2 * texel);
			int st;
			float a = fellow_wx_layer(w, layer, col, st);
			float ledge = -1e6;
			int layer_at = layer + 1; // where the ledge was seen
			if (st != FELLOW_WX_EMPTY && a > wp.y + 0.02) {
				if (st == FELLOW_WX_SURFACE) {
					ledge = a;
					layer_at = layer;
				} else {
					// A mass through the layer's top: a ledge across the layers' boundary (a cornice) ends in the
					// layer above; one rising on shelters the point (a recess, a jetty).
					int st2;
					float b = fellow_wx_layer(w, layer + 1, col, st2);
					ledge = st2 == FELLOW_WX_SURFACE ? b : -1e6;
				}
			} else {
				// The first layer above that is not empty there, as far as five streak lengths: a surface is the
				// ledge, a mass shelters the point.
				int reach = int(ceil(5.0 / (w.weathering.z * w.weathering_occ2.y)));
				for (int i = 1; i <= 6 && i <= reach; i++) {
					int st2;
					float b = fellow_wx_layer(w, layer + i, col, st2);
					if (st2 != FELLOW_WX_EMPTY) {
						ledge = st2 == FELLOW_WX_SURFACE ? b : -1e6;
						layer_at = layer + i;
						break;
					}
				}
			}
			float above = ledge - wp.y;
			if (above > 0.02) {
				float fall = above * w.weathering.z; // in streak lengths below the ledge
				// Lanes 4 a metre, wavy, about half of them running; each its own width, length and darkness; soft
				// edges, box-filtered across.
				float lane = u * 4.0 + 0.6 * fellow_wx_noise(vec2(u * 0.7, wp.y * 0.6));
				float id = floor(lane);
				float x = abs(fract(lane) - 0.5);
				float runs = step(fellow_wx_hash(vec2(id, 1.0 + seed)), 0.55);
				float len = mix(0.4, 1.6, fellow_wx_hash(vec2(id, 3.0 + seed)));
				float dark = mix(0.3, 1.0, fellow_wx_hash(vec2(id, 7.0 + seed)));
				float width = mix(0.15, 0.45, fellow_wx_hash(vec2(id, 11.0 + seed))) * (1.0 - 0.45 * min(fall / len, 1.0));
				float fw = fp * 4.0;
				float in_lane = clamp((width - x) / max(fw + 0.35 * width, 1e-4) + 0.5, 0.0, 1.0);
				// Lumpy down its length: water runs in pulses.
				float lump = 0.75 + 0.5 * mix(fellow_wx_noise(vec2(id * 3.1, wp.y * 3.0)), 0.5, smoothstep(0.1, 0.3, fp * 3.0));
				float streak = runs * in_lane * dark * lump * exp(-fall / len);
				// Finer than a pixel: the lanes' mean (their share, mean width and darkness, their mean length's fade).
				streak = mix(streak, 0.55 * 0.6 * 0.65 * exp(-fall / 0.9), smoothstep(0.35, 0.9, fw));
				// A broad, faint wash under the lanes (a metre's curtains of grime), and the ledge's own shadow of dirt
				// right under it.
				float wash = fellow_wx_noise(vec2(u * 1.1 + 3.7, 0.5 + seed));
				streak = max(streak, 0.3 * smoothstep(0.35, 0.75, wash) * exp(-fall * 1.2));
				streak = max(streak, 0.4 * exp(-fall * 6.0));
				// A ledge's ends drip most (the water runs off a sill's corners): within 20 cm of where the ledge in
				// the column stops along the wall, a darker, longer streak.
				int se1, se2, se3, se4;
				float e1 = fellow_wx_layer(w, layer_at, col + along * 0.1, se1);
				float e2 = fellow_wx_layer(w, layer_at, col - along * 0.1, se2);
				float e3 = fellow_wx_layer(w, layer_at, col + along * 0.2, se3);
				float e4 = fellow_wx_layer(w, layer_at, col - along * 0.2, se4);
				float ends = 0.5 * (float(se1 != FELLOW_WX_SURFACE || abs(e1 - ledge) > 0.04) + float(se2 != FELLOW_WX_SURFACE || abs(e2 - ledge) > 0.04));
				ends = max(ends, 0.5 * max(float(se3 != FELLOW_WX_SURFACE || abs(e3 - ledge) > 0.04), float(se4 != FELLOW_WX_SURFACE || abs(e4 - ledge) > 0.04)));
				streak = max(streak, ends * 0.85 * lump * exp(-fall / 1.4));
				// A short ledge (a sill, a hood: it stops within 80 cm along the wall) hangs a curtain of grime its
				// width, mottled, fading over most of a streak length; a long one (a cornice) only its lanes.
				int sf1, sf2;
				float f1 = fellow_wx_layer(w, layer_at, col + along * 0.8, sf1);
				float f2 = fellow_wx_layer(w, layer_at, col - along * 0.8, sf2);
				float short_ledge = max(float(sf1 != FELLOW_WX_SURFACE || abs(f1 - ledge) > 0.04), float(sf2 != FELLOW_WX_SURFACE || abs(f2 - ledge) > 0.04));
				float mottle = mix(fellow_wx_noise(vec2(u * 2.7, wp.y * 2.1 + seed)), 0.5, smoothstep(0.2, 0.5, fp * 2.7));
				streak = max(streak, short_ledge * (0.3 + 0.25 * mottle) * exp(-fall * 1.1));
				float s = clamp(streak, 0.0, 1.0) * w.weathering.y;
				alb = mix(alb, alb * w.weathering3.rgb, s);
			}
		}

		if (w.weathering.w > 0.0) {
			float dh = w.weathering2.x;
			// The ground: the lower of what lies half a metre and a metre and a half out (a kerb is the street's;
			// a balcony's floor is not: beyond its edge the street is out of the damp's reach).
			int g1, g2;
			int reach = int(ceil((dh * 1.6 + 0.4) / w.weathering_occ2.y)); // the layers within the damp's reach
			float ga = fellow_wx_ground(w, layer, reach, wp.xz + nh * 0.5, wp.y, g1);
			float gb = fellow_wx_ground(w, layer, reach, wp.xz + nh * 1.5, wp.y, g2);
			bool found = (g1 == FELLOW_WX_GROUND || g2 == FELLOW_WX_GROUND) && g1 != FELLOW_WX_BELOW && g2 != FELLOW_WX_BELOW;
			float ground = (g1 == FELLOW_WX_GROUND && g2 == FELLOW_WX_GROUND) ? min(ga, gb) : (g1 == FELLOW_WX_GROUND ? ga : gb);
			float h = wp.y - ground;
			if (found && h > -0.05 && h < dh * 1.6 + 0.3) {
				// Damp up to a ragged tide line; salt in a broken band just above it; the splashes' grime lowest.
				float ragged = mix(0.16 * (fellow_wx_noise(vec2(u * 3.3, 5.1 + seed)) - 0.5) + 0.07 * (fellow_wx_noise(vec2(u * 11.0, 8.3 + seed)) - 0.5), 0.0, smoothstep(0.1, 0.3, fp * 11.0));
				float edge = dh * (0.75 + 0.5 * fellow_wx_noise(vec2(u * 0.9, 3.3 + seed))) + ragged;
				float soft = max(0.03, fp);
				// Wettest at the foot.
				float damp = (1.0 - smoothstep(edge - 0.08 - soft, edge, h)) * mix(1.0, 0.75, clamp(h / max(edge, 0.05), 0.0, 1.0));
				float salt = smoothstep(edge - soft, edge + 0.02 + soft, h) * (1.0 - smoothstep(edge + 0.03, edge + 0.1 + soft, h));
				salt *= mix(smoothstep(0.4, 0.7, fellow_wx_noise(vec2(u * 2.3, 9.7 + seed))), 0.3, smoothstep(0.2, 0.5, fp * 2.3));
				float splash = (1.0 - smoothstep(0.05, 0.35, h)) * mix(fellow_wx_noise(vec2(u * 9.0, wp.y * 9.0)), 0.5, smoothstep(0.1, 0.3, fp * 9.0));
				float d = clamp(0.75 * damp + 0.45 * splash, 0.0, 1.0) * w.weathering.w;
				alb = mix(alb, alb * w.weathering4.rgb, d);
				alb = mix(alb, max(alb, vec3(0.78, 0.76, 0.7) * dot(r_albedo, vec3(0.3333)) * 1.4), salt * 0.25 * w.weathering.w);
			}
		}
	}
	r_albedo = mix(r_albedo, alb, w.weathering.x * (1.0 - 0.7 * clamp(p_metallic, 0.0, 1.0)));
}

// FellowEngine weather (decision 0124): a material wetted after its own code and its decals, where the rain reaches it;
// covered with snow where the snow falls (decision 0128).
void fellow_wetness_apply(in SceneData p_scene, inout vec3 r_albedo, inout float r_roughness, inout float r_metallic, inout vec3 r_normal, vec3 p_vertex, vec3 p_geometric_normal) {
	FellowWeatherData w = fellow_weather.data;
	float wetness = w.params.x;
	float snow = w.snow.x;
	float frost = w.frost.y;
	if (wetness <= 0.0 && snow <= 0.0 && frost <= 0.0) {
		return;
	}
	mat4 inv_view = transpose(mat4(p_scene.inv_view_matrix[0], p_scene.inv_view_matrix[1], p_scene.inv_view_matrix[2], vec4(0.0, 0.0, 0.0, 1.0)));
	vec3 wp = (inv_view * vec4(p_vertex, 1.0)).xyz;
	vec3 gn = normalize(mat3(inv_view) * p_geometric_normal);
	// The mip level of the ripple texture (256²) at one texel per metre, from the position's derivatives while every
	// pixel of the quad is here (the early returns below are not uniform); each lookup adds log2 of its texels per
	// metre. Explicit levels: lookups with explicit gradients run at a fraction of the rate (RTX: 0.05 ms of the
	// pre-pass for five of them).
	float wet_lod = log2(max(max(length(dFdx(wp.xz)), length(dFdy(wp.xz))), 1e-6) * 256.0);

	// Where the rain reaches: below the scene's top as seen from above it does not. A wall looks just outside itself
	// (the roof above its own footprint would keep it dry); the bilinear lookup and the 25 cm ramp soften the edges.
	float exposed = 1.0;
	// The snow's shelter: the heightfield eroded by 35 cm (the lowest of five points), so that thin things overhead —
	// wires, strings of lights, lamps — leave no bare spots below them; under a roof the snow reaches 35 cm in.
	float exposed_snow = 1.0;
	if (w.occlusion2.z > 0.5) {
		vec3 sp = wp + vec3(gn.x, 0.0, gn.z) * (w.occlusion2.w + 0.1);
		vec2 uv = (sp.xz - w.occlusion.xy) * w.occlusion.zw + 0.5;
		if (all(greaterThan(uv, vec2(0.0))) && all(lessThan(uv, vec2(1.0)))) {
			float h = textureLod(sampler2D(fellow_rain_occlusion, SAMPLER_LINEAR_CLAMP), uv, 0.0).r;
			float top = w.occlusion2.x + (h * 2.0 - 1.0) * w.occlusion2.y;
			exposed = smoothstep(top - w.occlusion2.w * 2.0, top - w.occlusion2.w, wp.y);
			if (snow > 0.0) {
				vec2 r = 0.35 * w.occlusion.zw;
				h = min(h, textureLod(sampler2D(fellow_rain_occlusion, SAMPLER_LINEAR_CLAMP), uv + vec2(r.x, 0.0), 0.0).r);
				h = min(h, textureLod(sampler2D(fellow_rain_occlusion, SAMPLER_LINEAR_CLAMP), uv - vec2(r.x, 0.0), 0.0).r);
				h = min(h, textureLod(sampler2D(fellow_rain_occlusion, SAMPLER_LINEAR_CLAMP), uv + vec2(0.0, r.y), 0.0).r);
				h = min(h, textureLod(sampler2D(fellow_rain_occlusion, SAMPLER_LINEAR_CLAMP), uv - vec2(0.0, r.y), 0.0).r);
				top = w.occlusion2.x + (h * 2.0 - 1.0) * w.occlusion2.y;
				exposed_snow = smoothstep(top - w.occlusion2.w * 2.0, top - w.occlusion2.w, wp.y);
			}
		}
	}
	// Wind-driven rain (decision 0139): the drops fall slanted, drifting w.slant.xy per metre of fall; the rain reaches
	// a point where its slanted path up into the rain is open — the heightfield back along the drift (up to 1 m, as
	// far as the path rises 3 m) below the height the drop had there. Walls facing the wind get it under their eaves,
	// the lee of a building stays drier.
	if (w.occlusion2.z > 0.5 && w.slant.z > 0.0) {
		float s = length(w.slant.xy);
		vec2 back = -w.slant.xy / max(s, 1e-4);
		float d = min(1.0, s * 3.0);
		vec3 sp = wp + vec3(gn.x, 0.0, gn.z) * (w.occlusion2.w + 0.1) + vec3(back.x, 0.0, back.y) * d;
		vec2 uv = (sp.xz - w.occlusion.xy) * w.occlusion.zw + 0.5;
		float exposed_slant = 1.0;
		if (all(greaterThan(uv, vec2(0.0))) && all(lessThan(uv, vec2(1.0)))) {
			float h = textureLod(sampler2D(fellow_rain_occlusion, SAMPLER_LINEAR_CLAMP), uv, 0.0).r;
			float top = w.occlusion2.x + (h * 2.0 - 1.0) * w.occlusion2.y;
			exposed_slant = smoothstep(top - w.occlusion2.w * 2.0, top - w.occlusion2.w, wp.y + d / max(s, 1e-4));
		}
		exposed = mix(exposed, exposed_slant, w.slant.z);
	}
	if (exposed <= 0.0 && (snow <= 0.0 || exposed_snow <= 0.0)) {
		return; // sheltered: dry
	}
	if (wetness > 0.0 && exposed > 0.0) {
		fellow_wet_surface(p_scene, w, wetness, exposed, wp, gn, wet_lod, r_albedo, r_roughness, r_metallic, r_normal);
	}
	if (frost > 0.0 && exposed > 0.0) {
		fellow_frost(p_scene, w, frost, exposed, wp, gn, wet_lod, r_albedo, r_roughness, r_metallic, r_normal);
	}
	if (snow > 0.0 && exposed_snow > 0.0) {
		fellow_snow_cover(p_scene, w, snow, exposed_snow, wp, gn, wet_lod, r_albedo, r_roughness, r_metallic, r_normal);
	}
}
