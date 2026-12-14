/* clang-format off */
#[modes]

mode_density = #define MODE_DENSITY
mode_filter = #define MODE_FILTER
mode_scan = #define MODE_SCAN
mode_light = #define MODE_LIGHT

#[specializations]

USE_SHADOWS = false
USE_LIGHT_FUNCTION = false
USE_SKY = false
USE_POSITIONAL = false
USE_PROJECTORS = false
LIGHT_SPOT = false
USE_GRID = false

#[vertex]

layout(location = 0) in vec2 vertex_attrib;

/* clang-format on */

void main() {
	gl_Position = vec4(vertex_attrib, 0.0, 1.0);
}

/* clang-format off */
#[fragment]

/* clang-format on */

// FellowEngine's volumetric fog on the Compatibility renderer (milestone 411, decision 0568): the froxel volume of the
// RenderingDevice renderers (renderer_rd/shaders/environment/volumetric_fog_process.glsl) as fragment passes over an
// atlas, its depth slices side by side in rows (drivers/gles3/effects/fellow_volumetric_fog.h). The density pass lights
// each froxel as their density pass does (the environment's density, scattering and emission, the directional lights
// with their shadows and the sun's light function, the ambient light), averaging the Halton offsets their temporal
// reprojection steps through; the filter passes are their Gaussian along x and y; the scan passes integrate along depth
// (their Beer's-law accumulation, as an inclusive scan of log2(depth) passes: compose(a, b) = (a.rgb + a.a b.rgb,
// a.a b.a)).

// volume: the slices' width, height, count, and the atlas's columns. frustum: the volume's half size at its near end
// (x, y) and at its far end (z, w). fog: its length, detail spread, density and anisotropy. scattering: the scattering
// (linear albedo) times the density, w: the ambient light's injection. emission: the emission times the density, w: the
// sky's contribution. ambient: the ambient light's colour (linear, its energy), w: the sky's lod. counts: the
// directional lights, the light with the light function (-1: none), the samples, the filter's axis or the scan's step.
// dir_color: a directional light's colour times energy and fog energy, w: its shadow's slot (-1: none). dir_direction:
// its direction (view space, towards the light), w: its shadow's opacity. lf: the light function's axes and offsets,
// then its strength and layer. positional (milestone 413): the omni and spot lights in their blocks, and for a light's
// own pass its index in its block and its shadow's. grid_p, grid_b (milestone 416): the light grid's (decision 0571)
// tiles across and down and a tile's words; 1 / the near plane, its bins per doubling of the depth, its bins. (The
// builder reads these lines: no comments on them.)
uniform highp vec4 volume;
uniform highp vec4 frustum;
uniform highp vec4 fog;
uniform highp vec4 scattering;
uniform highp vec4 emission;
uniform highp vec4 ambient;
uniform highp ivec4 counts;
uniform highp vec4 dir_color[4];
uniform highp vec4 dir_direction[4];
uniform highp vec4 lf_x;
uniform highp vec4 lf_y;
uniform highp vec4 lf_params;
uniform highp mat4 radiance_xform;
uniform highp ivec4 positional;
uniform highp vec4 grid_p;
uniform highp vec4 grid_b;

#if defined(USE_POSITIONAL) || defined(MODE_LIGHT) || defined(USE_GRID)
// FellowEngine (milestone 413, decision 0570): the omni and spot lights, from the scene's own blocks. pad.x holds a
// light's fog energy, pad.y 1 when its shadow is in the fog through a pass of its own (MODE_LIGHT), pad.z its shadow's
// index (milestone 416: -1 for a light of the light grid, read from it); area_width a projector's layer + 1 and the
// light's +X, area_height.x a spot light's cotangent (decision 0556).
struct LightData {
	highp vec3 position;
	highp float inv_radius;
	highp vec3 direction;
	highp float size;
	highp vec3 color;
	highp float attenuation;
	highp float inv_spot_attenuation;
	highp float cos_spot_angle;
	highp float specular_amount;
	highp float shadow_opacity;
	highp vec3 pad;
	highp uint bake_mode;
	highp vec4 area_width;
	highp vec4 area_height;
};

layout(std140) uniform OmniLightData { // ubo:5
	LightData omni_lights[MAX_LIGHT_DATA_STRUCTS];
};

layout(std140) uniform SpotLightData { // ubo:6
	LightData spot_lights[MAX_LIGHT_DATA_STRUCTS];
};

#ifdef USE_PROJECTORS
uniform mediump sampler2DArray projectors; // texunit:6
#endif
#endif

#ifdef MODE_LIGHT
struct PositionalShadowData {
	highp mat4 shadow_matrix;
	highp vec3 light_position;
	highp float shadow_normal_bias;
	vec3 pad;
	highp float shadow_atlas_pixel_size;
};

layout(std140) uniform PositionalShadows { // ubo:10
	PositionalShadowData positional_shadows[MAX_LIGHT_DATA_STRUCTS];
};

#ifdef LIGHT_SPOT
uniform highp sampler2DShadow spot_shadow; // texunit:5
#else
uniform highp samplerCubeShadow omni_shadow; // texunit:4
#endif
#endif

#ifdef MODE_DENSITY

#ifdef USE_SHADOWS
struct DirectionalShadowData {
	highp vec3 direction;
	highp float shadow_atlas_pixel_size;
	highp vec4 shadow_normal_bias;
	highp vec4 shadow_split_offsets;
	highp mat4 shadow_matrix1;
	highp mat4 shadow_matrix2;
	highp mat4 shadow_matrix3;
	highp mat4 shadow_matrix4;
	mediump float fade_from;
	mediump float fade_to;
	mediump vec2 pad;
	highp vec4 fellow_filter; // (milestone 423: the scene shader's; the array's stride)
	highp vec4 fellow_bias;
};

layout(std140) uniform DirectionalShadows { // ubo:11
	DirectionalShadowData directional_shadows[MAX_DIRECTIONAL_LIGHT_DATA_STRUCTS];
};

uniform highp sampler2DShadow directional_shadow_atlas; // texunit:0
#endif

#ifdef USE_LIGHT_FUNCTION
uniform mediump sampler2DArray light_function; // texunit:1
#endif

#ifdef USE_SKY
uniform mediump samplerCube radiance_map; // texunit:2
#endif

#ifdef USE_GRID
// Milestone 416 (decision 0573): the light grid's lights (LightData, seven texels a light, a light a row) and its tiles'
// masks with a last row of depth bins, as the scene shader reads them.
uniform highp sampler2D grid_lights; // texunit:7
uniform highp usampler2D grid; // texunit:8
#endif

#endif

#if !defined(MODE_DENSITY)
uniform highp sampler2D source; // texunit:3
#endif

layout(location = 0) out highp vec4 frag_color;

ivec3 froxel_of(ivec2 p_texel, out bool r_inside) {
	ivec2 size = ivec2(volume.xy);
	ivec2 tile = p_texel / size;
	int k = tile.y * int(volume.w) + tile.x;
	r_inside = k < int(volume.z);
	return ivec3(p_texel - tile * size, k);
}

ivec2 texel_of(ivec3 p_froxel) {
	int cols = int(volume.w);
	return ivec2(p_froxel.z % cols, p_froxel.z / cols) * ivec2(volume.xy) + p_froxel.xy;
}

#if defined(MODE_DENSITY) || defined(MODE_LIGHT)

const vec3 halton_map[16] = vec3[](
		vec3(0.5, 0.33333333, 0.2),
		vec3(0.25, 0.66666667, 0.4),
		vec3(0.75, 0.11111111, 0.6),
		vec3(0.125, 0.44444444, 0.8),
		vec3(0.625, 0.77777778, 0.04),
		vec3(0.375, 0.22222222, 0.24),
		vec3(0.875, 0.55555556, 0.44),
		vec3(0.0625, 0.88888889, 0.64),
		vec3(0.5625, 0.03703704, 0.84),
		vec3(0.3125, 0.37037037, 0.08),
		vec3(0.8125, 0.7037037, 0.28),
		vec3(0.1875, 0.14814815, 0.48),
		vec3(0.6875, 0.48148148, 0.68),
		vec3(0.4375, 0.81481481, 0.88),
		vec3(0.9375, 0.25925926, 0.12),
		vec3(0.03125, 0.59259259, 0.32));

float henyey_greenstein(float cos_theta, float g) {
	const float k = 0.0795774715459; // 1 / (4 * PI)
	return k * (1.0 - g * g) / (pow(1.0 + g * g - 2.0 * g * cos_theta, 1.5));
}

vec3 safe_normalize(vec3 v) {
	float length_squared = dot(v, v);
	return (length_squared > 1e-12) ? v * inversesqrt(length_squared) : vec3(0.0);
}

#if defined(USE_SKY) && !defined(FELLOW_LINEAR_RADIANCE)
vec3 srgb_to_linear(vec3 color) {
	// The scene shader's (tonemap_inc.glsl): the radiance as it reads it.
#ifdef FELLOW_EXACT_SRGB
	// FellowEngine (milestone 425, decision 0583): the exact curve, as the other renderers' (shading/compatibility_exact_srgb).
	color = max(color, vec3(0.0));
	return mix(pow((color + vec3(0.055)) * (1.0 / 1.055), vec3(2.4)), color * (1.0 / 12.92), lessThan(color, vec3(0.04045)));
#else
	return color * (color * (color * 0.305306011 + 0.682171111) + 0.012522878);
#endif
}
#endif

// The froxel's place on the screen at a sample (0 at the top: the view's y flipped below), for the light grid.
vec2 froxel_screen_uv(ivec3 p_froxel, int p_sample, int p_samples) {
	return ((vec3(p_froxel) + (p_samples == 1 ? vec3(0.5) : halton_map[p_sample * (16 / p_samples)])) / volume.xyz).xy;
}

// The froxel's place at a sample, as Forward+'s density pass places it (a Halton offset within the froxel).
vec3 froxel_view_pos(ivec3 p_froxel, int p_sample, int p_samples) {
	vec3 unit = (vec3(p_froxel) + (p_samples == 1 ? vec3(0.5) : halton_map[p_sample * (16 / p_samples)])) / volume.xyz;
	unit.z = pow(unit.z, fog.y);
	vec3 view_pos;
	view_pos.xy = (unit.xy * 2.0 - 1.0) * mix(frustum.xy, frustum.zw, vec2(unit.z));
	view_pos.z = -fog.x * unit.z;
	view_pos.y = -view_pos.y;
	return view_pos;
}

#if defined(USE_POSITIONAL) || defined(MODE_LIGHT) || defined(USE_GRID)
float get_omni_attenuation(float dist, float inv_range, float decay) {
	float nd = dist * inv_range;
	nd *= nd;
	nd *= nd; // nd^4
	nd = max(1.0 - nd, 0.0);
	nd *= nd; // nd^2
	return nd * pow(max(dist, 0.0001), -decay);
}

#ifdef USE_PROJECTORS
// A projector's texel, decoded after filtering (the array holds the textures as stored, decision 0556).
vec3 projector_decode(vec4 p_texel) {
	vec3 c = p_texel.rgb;
	vec3 lin = mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));
	return lin * p_texel.a;
}

// The scene shader's (decision 0556) at the base level, as Forward+'s fog reads its projectors (lod 0).
vec3 projector_omni(highp vec3 p_to_light, vec3 p_dir, vec4 p_axes) {
	vec3 z = -p_dir;
	vec3 x = p_axes.xyz;
	vec3 y = cross(z, x);
	highp vec3 n = safe_normalize(vec3(dot(p_to_light, x), dot(p_to_light, y), dot(p_to_light, z)));
	highp vec2 uv = vec2(atan(n.x, n.z) * 0.159154943, acos(clamp(n.y, -1.0, 1.0)) * 0.318309886);
	uv.x = fract(uv.x);
	return projector_decode(textureLod(projectors, vec3(uv, p_axes.w - 1.0), 0.0));
}

vec3 projector_spot(highp vec3 p_to_light, vec3 p_dir, vec4 p_axes, float p_cot) {
	highp vec3 d = -p_to_light;
	vec3 x = p_axes.xyz;
	vec3 y = cross(-p_dir, x);
	highp float depth = max(dot(d, p_dir), 1e-4);
	highp vec2 ndc = vec2(dot(d, x), dot(d, y)) * (p_cot / depth);
	highp vec2 uv = vec2(0.5 + 0.5 * ndc.x, 0.5 - 0.5 * ndc.y);
	highp float half_texel = 0.5 / float(textureSize(projectors, 0).x);
	uv = clamp(uv, vec2(half_texel), vec2(1.0 - half_texel));
	return projector_decode(textureLod(projectors, vec3(uv, p_axes.w - 1.0), 0.0));
}
#endif

// An omni or spot light's in-scattering at a point, without its shadow: Forward+'s fog (volumetric_fog_process.glsl's
// omni and spot loops): the range's attenuation, a spot light's cone, the projector, the phase, the fog energy.
vec3 omni_light(LightData p_light, vec3 view_pos) {
	float d = distance(p_light.position, view_pos);
	if (p_light.pad.x <= 0.001 || d * p_light.inv_radius >= 1.0) {
		return vec3(0.0);
	}
	vec3 light = p_light.color * get_omni_attenuation(d, p_light.inv_radius, p_light.attenuation);
#ifdef USE_PROJECTORS
	if (p_light.area_width.w > 0.5) {
		light *= projector_omni(p_light.position - view_pos, p_light.direction, p_light.area_width);
	}
#endif
	return light * henyey_greenstein(dot(safe_normalize(p_light.position - view_pos), safe_normalize(view_pos)), fog.w) * p_light.pad.x;
}

vec3 spot_light(LightData p_light, vec3 view_pos) {
	vec3 light_rel_vec = p_light.position - view_pos;
	float d = length(light_rel_vec);
	if (p_light.pad.x <= 0.001 || d * p_light.inv_radius >= 1.0) {
		return vec3(0.0);
	}
	float attenuation = get_omni_attenuation(d, p_light.inv_radius, p_light.attenuation);
	float cone_angle = p_light.cos_spot_angle;
	float scos = max(dot(-safe_normalize(light_rel_vec), p_light.direction), cone_angle);
	float spot_rim = max(0.0001, (1.0 - scos) / (1.0 - cone_angle));
	attenuation *= 1.0 - pow(spot_rim, 1.0 / p_light.inv_spot_attenuation);
	vec3 light = p_light.color * attenuation;
#ifdef USE_PROJECTORS
	if (p_light.area_width.w > 0.5) {
		light *= projector_spot(light_rel_vec, p_light.direction, p_light.area_width, p_light.area_height.x);
	}
#endif
	return light * henyey_greenstein(dot(safe_normalize(light_rel_vec), safe_normalize(view_pos)), fog.w) * p_light.pad.x;
}
#endif

#if defined(MODE_DENSITY) && defined(USE_GRID)
// Milestone 416 (decision 0573): a light of the grid, as the scene shader's fellow_grid_light() reads it, with its pad
// (its fog energy in x); area_height.w is 1 for a spot light.
LightData grid_light(highp int p_index) {
	highp vec4 t0 = texelFetch(grid_lights, ivec2(0, p_index), 0);
	highp vec4 t1 = texelFetch(grid_lights, ivec2(1, p_index), 0);
	highp vec4 t2 = texelFetch(grid_lights, ivec2(2, p_index), 0);
	highp vec4 t3 = texelFetch(grid_lights, ivec2(3, p_index), 0);
	highp vec4 t4 = texelFetch(grid_lights, ivec2(4, p_index), 0);
	LightData light;
	light.position = t0.xyz;
	light.inv_radius = t0.w;
	light.direction = t1.xyz;
	light.size = t1.w;
	light.color = t2.xyz;
	light.attenuation = t2.w;
	light.inv_spot_attenuation = t3.x;
	light.cos_spot_angle = t3.y;
	light.specular_amount = t3.z;
	light.shadow_opacity = t3.w;
	light.pad = t4.xyz;
	light.bake_mode = 0u;
	light.area_width = texelFetch(grid_lights, ivec2(5, p_index), 0);
	light.area_height = texelFetch(grid_lights, ivec2(6, p_index), 0);
	return light;
}

// The grid's lights reaching a point of the volume, its place on the screen (0 at the top) giving its tile and its
// depth its bin, as the scene shader finds a pixel's.
vec3 grid_lights_at(highp vec3 view_pos, highp vec2 p_uv) {
	vec3 total = vec3(0.0);
	highp ivec2 tiles = ivec2(grid_p.xy);
	highp ivec2 tile = clamp(ivec2(p_uv * grid_p.xy), ivec2(0), tiles - 1);
	highp int bin = clamp(int(log2(max(-view_pos.z * grid_b.x, 1.0)) * grid_b.y), 0, int(grid_b.z) - 1);
	highp uint range = texelFetch(grid, ivec2(bin, tiles.y), 0).r;
	highp uint first = range & 0xFFFFu;
	highp uint last = range >> 16u;
	highp int words = int(grid_p.z);
	if (first > last) {
		return total;
	}
	for (highp uint w = first >> 5u; w <= (last >> 5u); w++) {
		highp uint mask = texelFetch(grid, ivec2(tile.x * words + int(w), tile.y), 0).r;
		if (w == (first >> 5u)) {
			mask &= 0xFFFFFFFFu << (first & 31u);
		}
		if (w == (last >> 5u)) {
			mask &= 0xFFFFFFFFu >> (31u - (last & 31u));
		}
		while (mask != 0u) {
			highp uint bit = mask & (~mask + 1u);
			mask ^= bit;
			LightData light = grid_light(int(w * 32u) + int(log2(float(bit)) + 0.5));
			total += light.area_height.w > 0.5 ? spot_light(light, view_pos) : omni_light(light, view_pos);
		}
	}
	return total;
}
#endif

#endif // MODE_DENSITY || MODE_LIGHT

#ifdef MODE_DENSITY

// The in-scattered light and emission at a point of the volume (view space; p_uv its place on the screen, 0 at the top),
// and the density.
vec4 froxel_light(vec3 view_pos, vec2 p_uv) {
	float density = fog.z;
	vec3 total_light = vec3(0.0);
	if (density > 0.00005) {
		for (int i = 0; i < counts.x; i++) {
			vec3 attenuation = vec3(1.0);
#ifdef USE_SHADOWS
			int slot = int(dir_color[i].w);
			if (slot >= 0 && dir_direction[i].w > 0.001) {
				float depth_z = -view_pos.z;
				vec4 splits = directional_shadows[slot].shadow_split_offsets;
				vec4 v = vec4(view_pos, 1.0);
				vec4 coord;
				if (depth_z < splits.x) {
					coord = directional_shadows[slot].shadow_matrix1 * v;
				} else if (depth_z < splits.y) {
					coord = directional_shadows[slot].shadow_matrix2 * v;
				} else if (depth_z < splits.z) {
					coord = directional_shadows[slot].shadow_matrix3 * v;
				} else {
					coord = directional_shadows[slot].shadow_matrix4 * v;
				}
				float shadow = textureProjLod(directional_shadow_atlas, coord, 0.0);
				shadow = mix(shadow, 1.0, smoothstep(directional_shadows[slot].fade_from, directional_shadows[slot].fade_to, view_pos.z));
				attenuation = vec3(mix(1.0 - dir_direction[i].w, 1.0, shadow));
			}
#endif
#ifdef USE_LIGHT_FUNCTION
			if (i == counts.y) {
				// The sun's light function at the point, its mip by the froxel's width against the texture's texels.
				vec2 uv = vec2(dot(view_pos, lf_x.xyz) + lf_x.w, dot(view_pos, lf_y.xyz) + lf_y.w);
				float texels_per_metre = length(lf_x.xyz) * float(textureSize(light_function, 0).x);
				float cell = frustum.z / volume.x * (-view_pos.z / fog.x);
				float lod = max(0.0, log2(cell * texels_per_metre));
				attenuation *= mix(vec3(1.0), textureLod(light_function, vec3(uv, lf_params.y), lod).rgb, lf_params.x);
			}
#endif
			total_light += attenuation * dir_color[i].rgb * henyey_greenstein(dot(safe_normalize(view_pos), dir_direction[i].xyz), fog.w);
		}

#ifdef USE_POSITIONAL
		// The omni and spot lights whose shadows are not in the fog through their own passes (milestone 413); with the
		// grid, those of the blocks not in it (pad.z -1: in the grid, milestone 416).
		for (int i = 0; i < positional.x; i++) {
			if (omni_lights[i].pad.y < 0.5 && omni_lights[i].pad.z > -0.5) {
				total_light += omni_light(omni_lights[i], view_pos);
			}
		}
		for (int i = 0; i < positional.y; i++) {
			if (spot_lights[i].pad.y < 0.5 && spot_lights[i].pad.z > -0.5) {
				total_light += spot_light(spot_lights[i], view_pos);
			}
		}
#endif
#ifdef USE_GRID
		total_light += grid_lights_at(view_pos, p_uv); // (milestone 416: every light of the grid, not the blocks' 32)
#endif

		if (scattering.w > 0.0) {
			vec3 isotropic = vec3(0.0);
			vec3 anisotropic = vec3(0.0);
#ifdef USE_SKY
			if (emission.w > 0.0) {
				float lod = min(ambient.w, ambient.w * (2.0 + density * 5.0) / 7.0);
				vec3 scatter_direction = mat3(radiance_xform) * safe_normalize(view_pos) * sign(fog.w);
				isotropic = textureLod(radiance_map, vec3(0.0, 1.0, 0.0), lod).rgb; // (the sky's up, as theirs)
				anisotropic = textureLod(radiance_map, scatter_direction, lod).rgb;
#ifndef FELLOW_LINEAR_RADIANCE
				isotropic = srgb_to_linear(isotropic);
				anisotropic = srgb_to_linear(anisotropic);
#endif
			}
#endif
			total_light += mix(ambient.rgb, mix(isotropic, anisotropic, abs(fog.w)), emission.w) * scattering.w;
		}
	}
	return vec4(total_light * scattering.rgb + emission.rgb, density);
}

#endif // MODE_DENSITY

#ifdef MODE_SCAN
// A slice's own in-scattering and transmittance: its froxels' light over the distance from the slice before.
float slice_depth(int k) {
	return fog.x * pow((float(k) + 0.5) / volume.z, fog.y);
}

vec4 slice_local(vec4 p_density, int k) {
	float d = slice_depth(k) - (k > 0 ? slice_depth(k - 1) : 0.0);
	float transmittance = exp(-d * p_density.a);
	return vec4((p_density.rgb - p_density.rgb * transmittance) / max(p_density.a, 0.00001), transmittance);
}
#endif

void main() {
	bool inside;
	ivec3 froxel = froxel_of(ivec2(gl_FragCoord.xy), inside);
	if (!inside) {
		frag_color = vec4(0.0);
		return;
	}

#ifdef MODE_DENSITY
	vec4 sum = vec4(0.0);
	int samples = max(counts.z, 1);
	for (int s = 0; s < samples; s++) {
		sum += froxel_light(froxel_view_pos(froxel, s, samples), froxel_screen_uv(froxel, s, samples));
	}
	frag_color = clamp(sum / float(samples), vec4(0.0), vec4(65504.0));
#endif

#ifdef MODE_LIGHT
	// One shadowed omni or spot light added to the froxels (milestone 413): its in-scattering times its shadow (the
	// scene's comparison at the point, as its own light pass reads it), times the scattering.
	vec4 current = texelFetch(source, texel_of(froxel), 0);
	if (fog.z > 0.00005) {
		int samples = max(counts.z, 1);
		vec3 sum = vec3(0.0);
		for (int s = 0; s < samples; s++) {
			vec3 view_pos = froxel_view_pos(froxel, s, samples);
#ifdef LIGHT_SPOT
			LightData light = spot_lights[positional.z];
			vec3 l = spot_light(light, view_pos);
			if (l != vec3(0.0)) {
				vec4 coord = positional_shadows[positional.w].shadow_matrix * vec4(view_pos, 1.0);
				l *= mix(1.0 - light.shadow_opacity, 1.0, textureProjLod(spot_shadow, coord, 0.0));
			}
#else
			LightData light = omni_lights[positional.z];
			vec3 l = omni_light(light, view_pos);
			if (l != vec3(0.0)) {
				vec3 light_ray = (positional_shadows[positional.w].shadow_matrix * vec4(view_pos, 1.0)).xyz;
				l *= mix(1.0 - light.shadow_opacity, 1.0, texture(omni_shadow, vec4(light_ray, 1.0 - length(light_ray) * light.inv_radius)));
			}
#endif
			sum += l;
		}
		current.rgb += sum / float(samples) * scattering.rgb;
	}
	frag_color = clamp(current, vec4(0.0), vec4(65504.0));
#endif

#ifdef MODE_FILTER
	const float gauss[7] = float[](0.071303, 0.131514, 0.189879, 0.214607, 0.189879, 0.131514, 0.071303);
	ivec3 offset = counts.w == 0 ? ivec3(1, 0, 0) : ivec3(0, 1, 0);
	ivec3 last = ivec3(volume.xyz) - ivec3(1);
	vec4 accum = vec4(0.0);
	for (int i = -3; i <= 3; i++) {
		accum += texelFetch(source, texel_of(clamp(froxel + offset * i, ivec3(0), last)), 0) * gauss[i + 3];
	}
	frag_color = accum;
#endif

#ifdef MODE_SCAN
	// counts.w: the step (1, 2, 4, ...); negative for the first, which reads the densities.
	int step = abs(counts.w);
	vec4 current = texelFetch(source, texel_of(froxel), 0);
	if (counts.w < 0) {
		current = slice_local(current, froxel.z);
	}
	if (froxel.z >= step) {
		ivec3 before = ivec3(froxel.xy, froxel.z - step);
		vec4 prev = texelFetch(source, texel_of(before), 0);
		if (counts.w < 0) {
			prev = slice_local(prev, before.z);
		}
		current = vec4(prev.rgb + prev.a * current.rgb, prev.a * current.a);
	}
	bool invalid = any(isnan(current)) || any(isinf(current));
	frag_color = invalid ? vec4(0.0) : clamp(current, vec4(0.0), vec4(65504.0));
#endif
}
