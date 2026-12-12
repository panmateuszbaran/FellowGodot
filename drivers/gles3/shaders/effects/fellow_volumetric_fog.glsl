/* clang-format off */
#[modes]

mode_density = #define MODE_DENSITY
mode_filter = #define MODE_FILTER
mode_scan = #define MODE_SCAN

#[specializations]

USE_SHADOWS = false
USE_LIGHT_FUNCTION = false
USE_SKY = false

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
// then its strength and layer. (The builder reads these lines: no comments on them.)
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

#else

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

#ifdef MODE_DENSITY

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
	return color * (color * (color * 0.305306011 + 0.682171111) + 0.012522878);
}
#endif

// The in-scattered light and emission at a point of the volume (view space), and the density.
vec4 froxel_light(vec3 view_pos) {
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
		// The froxel's place at this sample, as their density pass places it (a Halton offset within the froxel).
		vec3 unit = (vec3(froxel) + (samples == 1 ? vec3(0.5) : halton_map[s * (16 / samples)])) / volume.xyz;
		unit.z = pow(unit.z, fog.y);
		vec3 view_pos;
		view_pos.xy = (unit.xy * 2.0 - 1.0) * mix(frustum.xy, frustum.zw, vec2(unit.z));
		view_pos.z = -fog.x * unit.z;
		view_pos.y = -view_pos.y;
		sum += froxel_light(view_pos);
	}
	frag_color = clamp(sum / float(samples), vec4(0.0), vec4(65504.0));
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
