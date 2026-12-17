/* clang-format off */
#[modes]

mode_color =
mode_color_instancing = \n#define USE_INSTANCING
mode_depth = #define MODE_RENDER_DEPTH
mode_depth_instancing = #define MODE_RENDER_DEPTH \n#define USE_INSTANCING

#[specializations]

DISABLE_LIGHTMAP = false
DISABLE_LIGHT_DIRECTIONAL = false
DISABLE_LIGHT_OMNI = false
DISABLE_LIGHT_SPOT = false
DISABLE_LIGHT_AREA = false
DISABLE_REFLECTION_PROBE = true
DISABLE_FOG = false
USE_DEPTH_FOG = false
USE_SUN_SCATTER = false
USE_RADIANCE_MAP = true
USE_LIGHTMAP = false
USE_SH_LIGHTMAP = false
USE_LIGHTMAP_CAPTURE = false
USE_MULTIVIEW = false
RENDER_SHADOWS = false
RENDER_SHADOWS_LINEAR = false
SHADOW_MODE_PCF_5 = false
SHADOW_MODE_PCF_13 = false
LIGHT_USE_PSSM2 = false
LIGHT_USE_PSSM4 = false
LIGHT_USE_PSSM_BLEND = false
BASE_PASS = true
USE_ADDITIVE_LIGHTING = false
APPLY_TONEMAPPING = true
// We can only use one type of light per additive pass. This means that if USE_ADDITIVE_LIGHTING is defined, and
// these are false, we are doing a directional light pass.
ADDITIVE_OMNI = false
ADDITIVE_SPOT = false
RENDER_MATERIAL = false
SECOND_REFLECTION_PROBE = false
LIGHTMAP_BICUBIC_FILTER = false
RENDER_MOTION_VECTORS = false
FELLOW_WETNESS = false
FELLOW_WEATHERING = false
FELLOW_PROJECTORS = false
FELLOW_AREA_TEXTURES = false
FELLOW_LIGHT_FUNCTION = false
FELLOW_LIGHT_ACCUM = false
FELLOW_DECALS = false
FELLOW_LINEAR_OUTPUT = false
FELLOW_VOLUMETRIC_FOG = false
FELLOW_LIGHT_GRID = false
FELLOW_RAINBOW = false


#[vertex]

#define M_PI 3.14159265359

#define SHADER_IS_SRGB true
#define SHADER_SPACE_FAR -1.0

#ifdef USE_MULTIVIEW
#define OUTPUT_IS_MULTIVIEW true
#else
#define OUTPUT_IS_MULTIVIEW false
#endif

#if defined(RENDER_SHADOWS) || defined(RENDER_SHADOWS_LINEAR)
#define IN_SHADOW_PASS true
#else
#define IN_SHADOW_PASS false
#endif

#include "stdlib_inc.glsl"

#if !defined(MODE_RENDER_DEPTH) || defined(TANGENT_USED) || defined(NORMAL_MAP_USED) || defined(BENT_NORMAL_MAP_USED) || defined(LIGHT_ANISOTROPY_USED) || defined(LIGHT_CLEARCOAT_USED)
#ifndef NORMAL_USED
#define NORMAL_USED
#endif
#endif

#ifdef MODE_UNSHADED
#ifdef USE_ADDITIVE_LIGHTING
#undef USE_ADDITIVE_LIGHTING
#endif
#endif // MODE_UNSHADED

/*
from RenderingServer:
ARRAY_VERTEX = 0, // RGB32F or RGBA16
ARRAY_NORMAL = 1, // RG16 octahedral compression or RGBA16 normal + angle
ARRAY_TANGENT = 2, // RG16 octahedral compression, sign stored in sign of G
ARRAY_COLOR = 3, // RGBA8
ARRAY_TEX_UV = 4, // RG32F
ARRAY_TEX_UV2 = 5, // RG32F
ARRAY_CUSTOM0 = 6, // Depends on ArrayCustomFormat.
ARRAY_CUSTOM1 = 7,
ARRAY_CUSTOM2 = 8,
ARRAY_CUSTOM3 = 9,
ARRAY_BONES = 10, // RGBA16UI (x2 if 8 weights)
ARRAY_WEIGHTS = 11, // RGBA16UNORM (x2 if 8 weights)
*/

/* INPUT ATTRIBS */

// Always contains vertex position in XYZ, can contain tangent angle in W.
layout(location = 0) in highp vec4 vertex_angle_attrib;
/* clang-format on */

#ifdef NORMAL_USED
// Contains Normal/Axis in RG, can contain tangent in BA.
layout(location = 1) in vec4 axis_tangent_attrib;
#endif

// location 2 is unused.

#if defined(COLOR_USED)
layout(location = 3) in vec4 color_attrib;
#endif

#ifdef UV_USED
layout(location = 4) in vec2 uv_attrib;
#endif

#if defined(UV2_USED) || defined(USE_LIGHTMAP) || defined(RENDER_MATERIAL)
layout(location = 5) in vec2 uv2_attrib;
#endif

#if defined(CUSTOM0_USED)
layout(location = 6) in vec4 custom0_attrib;
#endif

#if defined(CUSTOM1_USED)
layout(location = 7) in vec4 custom1_attrib;
#endif

#if defined(CUSTOM2_USED)
layout(location = 8) in vec4 custom2_attrib;
#endif

#if defined(CUSTOM3_USED)
layout(location = 9) in vec4 custom3_attrib;
#endif

#if defined(BONES_USED)
layout(location = 10) in uvec4 bone_attrib;
#endif

#if defined(WEIGHTS_USED)
layout(location = 11) in vec4 weight_attrib;
#endif

vec3 oct_to_vec3(vec2 e) {
	vec3 v = vec3(e.xy, 1.0 - abs(e.x) - abs(e.y));
	float t = max(-v.z, 0.0);
	v.xy += t * -sign(v.xy);
	return normalize(v);
}

void axis_angle_to_tbn(vec3 axis, float angle, out vec3 tangent, out vec3 binormal, out vec3 normal) {
	float c = cos(angle);
	float s = sin(angle);
	vec3 omc_axis = (1.0 - c) * axis;
	vec3 s_axis = s * axis;
	tangent = omc_axis.xxx * axis + vec3(c, -s_axis.z, s_axis.y);
	binormal = omc_axis.yyy * axis + vec3(s_axis.z, c, -s_axis.x);
	normal = omc_axis.zzz * axis + vec3(-s_axis.y, s_axis.x, c);
}

#ifdef USE_INSTANCING
layout(location = 12) in highp vec4 instance_xform0;
layout(location = 13) in highp vec4 instance_xform1;
layout(location = 14) in highp vec4 instance_xform2;
layout(location = 15) in highp uvec4 instance_color_custom_data; // Color packed into xy, Custom data into zw.
#endif

#if defined(RENDER_MOTION_VECTORS)
layout(location = 16) in highp vec4 prev_vertex_attrib;
layout(location = 17) in highp vec4 prev_normal_attrib;
#ifdef USE_INSTANCING
layout(location = 18) in highp vec4 prev_instance_xform0;
layout(location = 19) in highp vec4 prev_instance_xform1;
layout(location = 20) in highp vec4 prev_instance_xform2;
layout(location = 21) in highp uvec4 prev_instance_color_custom_data;
#endif // USE_INSTANCING
#endif // RENDER_MOTION_VECTORS

#define FLAGS_NON_UNIFORM_SCALE (1 << 4)

layout(std140) uniform GlobalShaderUniformData { //ubo:1
	vec4 global_shader_uniforms[MAX_GLOBAL_SHADER_UNIFORMS];
};

struct SceneData {
	highp mat4 projection_matrix;
	highp mat4 inv_projection_matrix;
	highp mat4 inv_view_matrix;
	highp mat4 view_matrix;

	// Used for billboards to cast correct shadows.
	highp mat4 main_cam_inv_view_matrix;

	vec2 viewport_size;
	vec2 screen_pixel_size;

	mediump vec4 ambient_light_color_energy;

	mediump float ambient_color_sky_mix;
	uint directional_shadow_count;
	float emissive_exposure_normalization;
	bool use_ambient_light;

	bool use_ambient_cubemap;
	bool use_reflection_cubemap;
	float fog_aerial_perspective;
	float time;

	mat3x4 radiance_inverse_xform;

	uint directional_light_count;
	float z_far;
	float z_near;
	float IBL_exposure_normalization;

	bool fog_enabled;
	uint fog_mode;
	float fog_density;
	float fog_height;

	float fog_height_density;
	float fog_depth_curve;
	float fog_sun_scatter;
	float fog_depth_begin;

	vec3 fog_light_color;
	float fog_depth_end;

	float shadow_bias;
	float luminance_multiplier;
	uint camera_visible_layers;
	bool pancake_shadows;
};

// The containing data block is for historic reasons.
layout(std140) uniform SceneDataBlock { // ubo:2
	SceneData data;
}
scene_data_block;

#ifdef RENDER_MOTION_VECTORS
layout(std140) uniform PrevSceneDataBlock { // ubo:13
	SceneData data;
}
prev_scene_data_block;
#endif

#ifndef RENDER_MOTION_VECTORS
#ifdef USE_ADDITIVE_LIGHTING

#if defined(ADDITIVE_OMNI) || defined(ADDITIVE_SPOT)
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

uniform lowp uint positional_shadow_index;

#else // ADDITIVE_DIRECTIONAL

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
	highp vec4 fellow_filter; // (FellowEngine, milestone 423: Forward+'s filter's width, the splits' blending)
	highp vec4 fellow_bias; // (each split's depth bias, added where the map is read)
};

layout(std140) uniform DirectionalShadows { // ubo:11
	DirectionalShadowData directional_shadows[MAX_DIRECTIONAL_LIGHT_DATA_STRUCTS];
};

uniform lowp uint directional_shadow_index;

#endif // !(defined(ADDITIVE_OMNI) || defined(ADDITIVE_SPOT)
#endif // USE_ADDITIVE_LIGHTING

#ifdef USE_VERTEX_LIGHTING

out vec3 diffuse_light_interp;
out vec3 specular_light_interp;

#ifdef USE_ADDITIVE_LIGHTING
out vec3 additive_diffuse_light_interp;
out vec3 additive_specular_light_interp;
#endif // USE_ADDITIVE_LIGHTING

// Directional light data.
#if !defined(DISABLE_LIGHT_DIRECTIONAL) || (!defined(ADDITIVE_OMNI) && !defined(ADDITIVE_SPOT) && defined(USE_ADDITIVE_LIGHTING))

struct DirectionalLightData {
	mediump vec3 direction;
	mediump float energy;
	mediump vec3 color;
	mediump float size;
	lowp uint enabled_bake_mode;
	mediump float shadow_opacity;
	mediump float specular;
	highp uint mask;
};

layout(std140) uniform DirectionalLights { // ubo:8
	DirectionalLightData directional_lights[MAX_DIRECTIONAL_LIGHT_DATA_STRUCTS];
};

#define DIRECTIONAL_LIGHT_ENABLED uint(1 << 0)
#define DIRECTIONAL_LIGHT_BAKE_STATIC uint(1 << 1)
#define DIRECTIONAL_LIGHT_BAKE_DYNAMIC uint(1 << 2)
#endif // !DISABLE_LIGHT_DIRECTIONAL

// Omni, spot, and area light data.
#if !defined(DISABLE_LIGHT_OMNI) || !defined(DISABLE_LIGHT_SPOT) || !defined(DISABLE_LIGHT_AREA) || (defined(ADDITIVE_OMNI) || defined(ADDITIVE_SPOT) && defined(USE_ADDITIVE_LIGHTING))

struct LightData { // This structure needs to be as packed as possible.
	highp vec3 position;
	highp float inv_radius;

	mediump vec3 direction;
	highp float size;

	mediump vec3 color;
	mediump float attenuation;

	mediump float cone_attenuation;
	mediump float cone_angle;
	mediump float specular_amount;
	mediump float shadow_opacity;

	lowp vec3 pad;
	lowp uint bake_mode;

	mediump vec4 area_width;
	mediump vec4 area_height;
};

#if !defined(DISABLE_LIGHT_OMNI) || defined(ADDITIVE_OMNI)
layout(std140) uniform OmniLightData { // ubo:5
	LightData omni_lights[MAX_LIGHT_DATA_STRUCTS];
};
#ifdef BASE_PASS
uniform uint omni_light_indices[MAX_FORWARD_LIGHTS];
uniform uint omni_light_count;
#endif // BASE_PASS
#endif // DISABLE_LIGHT_OMNI

#if !defined(DISABLE_LIGHT_SPOT) || defined(ADDITIVE_SPOT)
layout(std140) uniform SpotLightData { // ubo:6
	LightData spot_lights[MAX_LIGHT_DATA_STRUCTS];
};
#ifdef BASE_PASS
uniform uint spot_light_indices[MAX_FORWARD_LIGHTS];
uniform uint spot_light_count;
#endif // BASE_PASS
#endif // DISABLE_LIGHT_SPOT

#if !defined(DISABLE_LIGHT_AREA)
layout(std140) uniform AreaLightData { // ubo:7
	LightData area_lights[MAX_LIGHT_DATA_STRUCTS];
};
#if defined(BASE_PASS) && !defined(USE_VERTEX_LIGHTING)
uniform uint area_light_indices[MAX_FORWARD_LIGHTS];
uniform uint area_light_count;
#endif // defined(BASE_PASS) && !defined(USE_VERTEX_LIGHTING)
#endif // !defined(DISABLE_LIGHT_AREA)

#endif // !defined(DISABLE_LIGHT_OMNI) || !defined(DISABLE_LIGHT_SPOT) || (!defined(DISABLE_LIGHT_AREA) || defined(ADDITIVE_OMNI) || defined(ADDITIVE_SPOT) && defined(USE_ADDITIVE_LIGHTING))

#ifdef USE_ADDITIVE_LIGHTING
#ifdef ADDITIVE_OMNI
uniform lowp uint omni_light_index;
#endif
#ifdef ADDITIVE_SPOT
uniform lowp uint spot_light_index;
#endif
#endif // USE_ADDITIVE_LIGHTING

#if !defined(MODE_RENDER_DEPTH) && !defined(MODE_UNSHADED) && defined(USE_VERTEX_LIGHTING)

// Eyeballed approximation of `exp2(15.0 * (1.0 - roughness) + 1.0) * 0.25`.
// Uses slightly more FMA instructions (2x rate) to avoid special instructions (0.25x rate).
// Range is reduced to [0.64,4977] from [068,2,221,528] which makes mediump feasible for the rest of the shader.
mediump float roughness_to_shininess(mediump float roughness) {
	mediump float r = 1.2 - roughness;
	mediump float r2 = r * r;
	return r * r2 * r2 * 2000.0;
}

void light_compute(vec3 N, vec3 L, vec3 V, vec3 light_color, bool is_directional, float roughness,
		inout vec3 diffuse_light, inout vec3 specular_light) {
	float NdotL = min(dot(N, L), 1.0);
	float cNdotL = max(NdotL, 0.0); // clamped NdotL

#if defined(DIFFUSE_LAMBERT_WRAP)
	// Energy conserving lambert wrap shader.
	// https://web.archive.org/web/20210228210901/http://blog.stevemcauley.com/2011/12/03/energy-conserving-wrapped-diffuse/
	float diffuse_brdf_NL = max(0.0, (cNdotL + roughness) / ((1.0 + roughness) * (1.0 + roughness))) * (1.0 / M_PI);
#else
	// lambert
	float diffuse_brdf_NL = cNdotL * (1.0 / M_PI);
#endif

	diffuse_light += light_color * diffuse_brdf_NL;

#if !defined(SPECULAR_DISABLED)
	float specular_brdf_NL = 0.0;
	// Normalized blinn always unless disabled.
	vec3 H = normalize(V + L);
	float cNdotH = clamp(dot(N, H), 0.0, 1.0);
	float shininess = roughness_to_shininess(roughness);
	float blinn = pow(cNdotH, shininess);
	blinn *= (shininess + 2.0) * (1.0 / (8.0 * M_PI)) * cNdotL;
	specular_brdf_NL = blinn;
	specular_light += specular_brdf_NL * light_color;
#endif
}

float get_omni_spot_attenuation(float distance, float inv_range, float decay) {
	float nd = distance * inv_range;
	nd *= nd;
	nd *= nd; // nd^4
	nd = max(1.0 - nd, 0.0);
	nd *= nd; // nd^2
	return nd * pow(max(distance, 0.0001), -decay);
}

#if !defined(DISABLE_LIGHT_OMNI) || (defined(ADDITIVE_OMNI) && defined(USE_ADDITIVE_LIGHTING))
void light_process_omni(uint idx, vec3 vertex, vec3 eye_vec, vec3 normal, float roughness,
		inout vec3 diffuse_light, inout vec3 specular_light) {
	vec3 light_rel_vec = omni_lights[idx].position - vertex;
	float light_length = length(light_rel_vec);
	float omni_attenuation = get_omni_spot_attenuation(light_length, omni_lights[idx].inv_radius, omni_lights[idx].attenuation);
	vec3 color = omni_lights[idx].color * omni_attenuation; // No light shaders here, so combine.

	light_compute(normal, normalize(light_rel_vec), eye_vec, color, false, roughness,
			diffuse_light,
			specular_light);
}
#endif // !defined(DISABLE_LIGHT_OMNI) || (defined(ADDITIVE_OMNI) && defined(USE_ADDITIVE_LIGHTING))

#if !defined(DISABLE_LIGHT_SPOT) || (defined(ADDITIVE_SPOT) && defined(USE_ADDITIVE_LIGHTING))
void light_process_spot(uint idx, vec3 vertex, vec3 eye_vec, vec3 normal, float roughness,
		inout vec3 diffuse_light,
		inout vec3 specular_light) {
	vec3 light_rel_vec = spot_lights[idx].position - vertex;
	float light_length = length(light_rel_vec);
	float spot_attenuation = get_omni_spot_attenuation(light_length, spot_lights[idx].inv_radius, spot_lights[idx].attenuation);
	vec3 spot_dir = spot_lights[idx].direction;
	float scos = max(dot(-normalize(light_rel_vec), spot_dir), spot_lights[idx].cone_angle);
	float spot_rim = max(0.0001, (1.0 - scos) / (1.0 - spot_lights[idx].cone_angle));

	mediump float cone_attenuation = spot_lights[idx].cone_attenuation;
	spot_attenuation *= 1.0 - pow(spot_rim, cone_attenuation);

	vec3 color = spot_lights[idx].color * spot_attenuation;

	light_compute(normal, normalize(light_rel_vec), eye_vec, color, false, roughness,
			diffuse_light, specular_light);
}
#endif // !defined(DISABLE_LIGHT_SPOT) || (defined(ADDITIVE_SPOT) && defined(USE_ADDITIVE_LIGHTING))

#endif // !defined(MODE_RENDER_DEPTH) && !defined(MODE_UNSHADED) && defined(USE_VERTEX_LIGHTING)

#endif // USE_VERTEX_LIGHTING
#endif // RENDER_MOTION_VECTORS

#ifdef USE_MULTIVIEW
struct MultiviewData {
	highp mat4 projection_matrix_view[MAX_VIEWS];
	highp mat4 inv_projection_matrix_view[MAX_VIEWS];
	highp vec4 eye_offset[MAX_VIEWS];
};

layout(std140) uniform MultiviewDataBlock { // ubo:9
	MultiviewData data;
}
multiview_data_block;

#ifdef RENDER_MOTION_VECTORS
layout(std140) uniform PrevMultiviewDataBlock { // ubo:14
	MultiviewData data;
}
prev_multiview_data_block;
#endif // RENDER_MOTION_VECTORS

#endif // USE_MULTIVIEW

uniform highp mat4 world_transform;
uniform highp vec3 compressed_aabb_position;
uniform highp vec3 compressed_aabb_size;
uniform highp vec4 uv_scale;
uniform highp uint instance_offset;
uniform highp uint layer_mask;

#if defined(RENDER_MOTION_VECTORS)
uniform highp mat4 prev_world_transform;
#endif

uniform highp uint model_flags;

#ifdef USE_INSTANCING
// FellowEngine (milestone 386, decision 0543): a MultiMesh's instance range (decision 0122) in the camera's passes: the
// mesh's box's centre and the shrinking's distance (decision 0172), the range's squared start and end (0: none; both
// 0: no range).
uniform highp vec4 fellow_instance_range;
uniform highp vec2 fellow_instance_range_ends;
bool fellow_range_out = false;
#endif

#ifdef RENDER_MATERIAL
uniform mediump vec2 uv_offset;
#endif

/* Varyings */

out highp vec3 vertex_interp;
#ifdef NORMAL_USED
out vec3 normal_interp;
#endif

#if defined(COLOR_USED)
out vec4 color_interp;
#endif

#if defined(UV_USED)
out vec2 uv_interp;
#endif

#if defined(UV2_USED) || defined(USE_LIGHTMAP)
out vec2 uv2_interp;
#endif

#if defined(TANGENT_USED) || defined(NORMAL_MAP_USED) || defined(BENT_NORMAL_MAP_USED) || defined(LIGHT_ANISOTROPY_USED)
out vec3 tangent_interp;
out vec3 binormal_interp;
#endif

#ifndef RENDER_MOTION_VECTORS
#ifdef USE_ADDITIVE_LIGHTING
out highp vec4 shadow_coord;

#if defined(LIGHT_USE_PSSM2) || defined(LIGHT_USE_PSSM4)
out highp vec4 shadow_coord2;
#endif

#ifdef LIGHT_USE_PSSM4
out highp vec4 shadow_coord3;
out highp vec4 shadow_coord4;
#endif // LIGHT_USE_PSSM4
#endif // USE_ADDITIVE_LIGHTING
#endif // RENDER_MOTION_VECTORS

#ifdef MATERIAL_UNIFORMS_USED

/* clang-format off */
layout(std140) uniform MaterialUniforms { // ubo:3

#MATERIAL_UNIFORMS

};
/* clang-format on */

#endif

/* clang-format off */

#if defined(RENDER_MOTION_VECTORS)
out highp vec4 clip_position;
out highp vec4 prev_clip_position;
#endif

#ifdef FELLOW_LINEAR_MATERIALS
// FellowEngine (milestone 421, decision 0579): a source_color texture's texel decoded from sRGB to linear light, exactly,
// as the other renderers' sRGB views return it (the material's code calls it round each sampling of such a texture).
vec4 fellow_srgb_texel(vec4 p_texel) {
	vec3 c = p_texel.rgb;
	return vec4(mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c)), p_texel.a);
}
#endif

#GLOBALS

/* clang-format on */
invariant gl_Position;

#ifdef FELLOW_WIND_USED
// FellowEngine wind (milestone 365, decision 0522): plants bend, sway and are pushed aside as on the RenderingDevice
// renderers, by the same code (servers/rendering/fellow_compatibility_wind.h: the wind's and the pushers' part of their
// block; milestone 368: trampled, its texture pressed by a full-screen pass, drivers/gles3/effects/fellow_trample.h).
// (milestone 391: the fragment stage declares the same block)
#include "fellow_weather_block_inc.glsl"

// Their samplers on the units at the top of both stages' range (milestone 390, decision 0547: -1025 is the top one,
// shader_gles3.h): stock's -12 and -13 were a 16-unit device's 4 and 3, which a material's fourth and fifth textures take.
uniform highp sampler2D fellow_wind_gusts; // texunit:-1025
#define FELLOW_WIND_GUSTS_READ(m_uv) textureLod(fellow_wind_gusts, m_uv, 0.0)
uniform highp sampler2D fellow_trample; // texunit:-1026
#define FELLOW_WIND_TRAMPLE_READ(m_cell) texelFetch(fellow_trample, m_cell, 0)
bool fellow_wind_prev = false; // (RENDER_MOTION_VECTORS: true in the previous frame's call)
// The wind's sheen (decision 0125; milestone 366): how much brighter the bent plant looks (WIND_SHEEN x its bend).
out highp float fellow_wind_sheen_interp;
#include "../../../servers/rendering/renderer_rd/shaders/fellow_wind_inc.glsl"
#endif

void vertex_shader(vec4 vertex_angle_attrib_input,
		vec3 compressed_aabb_size_input,
		vec3 compressed_aabb_position_input,
		mat4 world_transform_input,
		uint model_flags_input,
		SceneData scene_data_input,
#ifdef USE_INSTANCING
		vec4 instance_xform0_input, vec4 instance_xform1_input, vec4 instance_xform2_input,
		uvec4 instance_color_custom_data_input,
#endif
#ifdef NORMAL_USED
		vec4 axis_tangent_attrib_input,
#endif
#if defined(COLOR_USED)
		vec4 color_attrib_input,
#endif
#if defined(UV_USED)
		vec2 uv_attrib_input,
#endif
#if defined(UV2_USED) || defined(USE_LIGHTMAP) || defined(RENDER_MATERIAL)
		vec2 uv2_attrib_input,
#endif
#ifdef USE_MULTIVIEW
		mat4 projection_matrix,
		mat4 inv_projection_matrix,
		vec3 eye_offset,
#endif
		vec4 uv_scale_input,
		out vec4 clip_position_output) {
	highp vec3 vertex = vertex_angle_attrib_input.xyz * compressed_aabb_size_input + compressed_aabb_position_input;

	highp mat4 model_matrix = world_transform_input;
#ifdef USE_INSTANCING
	highp mat4 m = mat4(instance_xform0_input, instance_xform1_input, instance_xform2_input, vec4(0.0, 0.0, 0.0, 1.0));
	highp mat4 fellow_instance = transpose(m);
	fellow_range_out = false; // (the current frame's call decides: main() calls this for the previous one first)
	if (fellow_instance_range_ends != vec2(0.0)) {
		// Decision 0543: the instance's box's centre measured from the main camera, as Forward+'s culling measures it
		// (decision 0541: Mobile's vertex shader): out of the range the instance is moved out of the view (main()),
		// within the last metres before the end it shrinks about its origin.
		highp vec3 fellow_center = (model_matrix * (fellow_instance * vec4(fellow_instance_range.xyz, 1.0))).xyz;
		highp vec3 fellow_to = fellow_center - scene_data_block.data.main_cam_inv_view_matrix[3].xyz;
		highp float fellow_d2 = dot(fellow_to, fellow_to);
		if (fellow_d2 < fellow_instance_range_ends.x || (fellow_instance_range_ends.y > 0.0 && fellow_d2 >= fellow_instance_range_ends.y)) {
			fellow_range_out = true;
		} else if (fellow_instance_range.w > 0.0) {
			highp float fellow_s = clamp((sqrt(fellow_instance_range_ends.y) - sqrt(fellow_d2)) / fellow_instance_range.w, 0.0, 1.0);
			fellow_range_out = fellow_s < 0.01;
			fellow_instance[0].xyz *= fellow_s;
			fellow_instance[1].xyz *= fellow_s;
			fellow_instance[2].xyz *= fellow_s;
		}
	}
	model_matrix = model_matrix * fellow_instance;
#endif

#ifdef NORMAL_USED
	vec3 normal = oct_to_vec3(axis_tangent_attrib_input.xy * 2.0 - 1.0);
#endif

	highp mat3 model_normal_matrix;

	if (bool(model_flags_input & uint(FLAGS_NON_UNIFORM_SCALE))) {
		model_normal_matrix = transpose(inverse(mat3(model_matrix)));
	} else {
		model_normal_matrix = mat3(model_matrix);
	}

#if defined(NORMAL_USED) || defined(TANGENT_USED) || defined(NORMAL_MAP_USED) || defined(BENT_NORMAL_MAP_USED) || defined(LIGHT_ANISOTROPY_USED)

	vec3 binormal;
	float binormal_sign;
	vec3 tangent;
	if (axis_tangent_attrib.z > 0.0 || axis_tangent_attrib.w < 1.0) {
		// Uncompressed format.
		vec2 signed_tangent_attrib = axis_tangent_attrib.zw * 2.0 - 1.0;
		tangent = oct_to_vec3(vec2(signed_tangent_attrib.x, abs(signed_tangent_attrib.y) * 2.0 - 1.0));
		binormal_sign = sign(signed_tangent_attrib.y);
		binormal = normalize(cross(normal, tangent) * binormal_sign);
	} else {
		// Compressed format.
		float angle = vertex_angle_attrib_input.w;
		binormal_sign = angle > 0.5 ? 1.0 : -1.0; // 0.5 does not exist in UNORM16, so values are either greater or smaller.
		angle = abs(angle * 2.0 - 1.0) * M_PI; // 0.5 is basically zero, allowing to encode both signs reliably.
		vec3 axis = normal;
		axis_angle_to_tbn(axis, angle, tangent, binormal, normal);
		binormal *= binormal_sign;
	}
#endif

#if defined(COLOR_USED)
	color_interp = color_attrib_input;
#ifdef USE_INSTANCING
	vec4 instance_color;
	instance_color.xy = unpackHalf2x16(instance_color_custom_data_input.x);
	instance_color.zw = unpackHalf2x16(instance_color_custom_data_input.y);
	color_interp *= instance_color;
#endif
#endif

#if defined(UV_USED)
	uv_interp = uv_attrib_input;
#endif

#if defined(UV2_USED) || defined(USE_LIGHTMAP)
	uv2_interp = uv2_attrib_input;
#endif

	if (uv_scale_input != vec4(0.0)) { // Compression enabled
#ifdef UV_USED
		uv_interp = (uv_interp - 0.5) * uv_scale_input.xy;
#endif
#if defined(UV2_USED) || defined(USE_LIGHTMAP)
		uv2_interp = (uv2_interp - 0.5) * uv_scale_input.zw;
#endif
	}

#if defined(OVERRIDE_POSITION)
	highp vec4 position;
#endif

#ifndef USE_MULTIVIEW
	mat4 projection_matrix = scene_data_input.projection_matrix;
	mat4 inv_projection_matrix = scene_data_input.inv_projection_matrix;
	vec3 eye_offset = vec3(0.0, 0.0, 0.0);
#endif //!USE_MULTIVIEW

#ifdef USE_INSTANCING
	vec4 instance_custom;
	instance_custom.xy = unpackHalf2x16(instance_color_custom_data_input.z);
	instance_custom.zw = unpackHalf2x16(instance_color_custom_data_input.w);
#else
	vec4 instance_custom = vec4(0.0);
#endif

	// Using world coordinates
#if !defined(SKIP_TRANSFORM_USED) && defined(VERTEX_WORLD_COORDS_USED)

	vertex = (model_matrix * vec4(vertex, 1.0)).xyz;

#ifdef NORMAL_USED
	normal = model_normal_matrix * normal;
#endif

#if defined(TANGENT_USED) || defined(NORMAL_MAP_USED) || defined(BENT_NORMAL_MAP_USED) || defined(LIGHT_ANISOTROPY_USED)

	tangent = model_normal_matrix * tangent;
	binormal = model_normal_matrix * binormal;

#endif
#endif

#ifdef Z_CLIP_SCALE_USED
	float z_clip_scale = 1.0;
#endif

	float roughness = 1.0;
	// FellowEngine wind's parameters (decision 0125): set by materials (used here since milestone 365).
	float fellow_wind_height = 1.0;
	float fellow_wind_bend = 0.3;
	float fellow_wind_flutter = 0.0;
	float fellow_wind_sheen = 0.0;

	highp mat4 modelview = scene_data_input.view_matrix * model_matrix;
	highp mat3 modelview_normal = mat3(scene_data_input.view_matrix) * model_normal_matrix;

	float point_size = 1.0;

	{
#CODE : VERTEX
	}

	gl_PointSize = point_size;

#if defined(FELLOW_WIND_USED)
	// FellowEngine wind (milestone 365): the displacement and the stem's tilt in world space, added after the transform
	// below (as the other renderers add them); not computed at all while no wind blows and no pusher pushes (weak GPUs).
	// Milestone 434 (decision 0592): with skip_vertex_transform too (the material placed the vertex in view space), the
	// plant's local point taken back through the model view matrix and the displacement added in view space below.
	vec3 wind_d = vec3(0.0);
	vec3 wind_tilt = vec3(0.0);
	float wind_bend_amount = 0.0;
	if (fellow_weather.data.wind2.w > 0.0 || fellow_weather.data.wind2_prev.w > 0.0 || fellow_weather.pushers_info.x > 0.0 || fellow_weather.pushers_info.y > 0.0 || fellow_weather.trample.x > 0.0) {
#ifdef NORMAL_USED
#if defined(SKIP_TRANSFORM_USED)
		vec3 wind_normal = normalize(mat3(scene_data_input.inv_view_matrix) * normal);
#elif defined(VERTEX_WORLD_COORDS_USED)
		vec3 wind_normal = normalize(normal);
#else
		vec3 wind_normal = normalize(model_normal_matrix * normal);
#endif
#else
		vec3 wind_normal = vec3(0.0, 1.0, 0.0);
#endif
#if defined(SKIP_TRANSFORM_USED)
		vec3 wind_local = (inverse(modelview) * vec4(vertex, 1.0)).xyz;
#elif defined(VERTEX_WORLD_COORDS_USED)
		vec3 wind_local = (inverse(model_matrix) * vec4(vertex, 1.0)).xyz;
#else
		vec3 wind_local = vertex;
#endif
		wind_d = fellow_wind_offset(wind_local, wind_normal, model_matrix, fellow_wind_prev, fellow_wind_height, fellow_wind_bend, fellow_wind_flutter, wind_tilt, wind_bend_amount);
	}
	fellow_wind_sheen_interp = fellow_wind_sheen * wind_bend_amount; // (milestone 366)
#endif

	// Using local coordinates (default)
#if !defined(SKIP_TRANSFORM_USED) && !defined(VERTEX_WORLD_COORDS_USED)

	vertex = (modelview * vec4(vertex, 1.0)).xyz;
#ifdef NORMAL_USED
	normal = modelview_normal * normal;
#endif

#if defined(TANGENT_USED) || defined(NORMAL_MAP_USED) || defined(BENT_NORMAL_MAP_USED) || defined(LIGHT_ANISOTROPY_USED)

	binormal = modelview_normal * binormal;
	tangent = modelview_normal * tangent;
#endif
#ifdef FELLOW_WIND_USED
	// (only where the wind or a pusher moves the plant: the normal is not renormalized for nothing)
	if (wind_d != vec3(0.0) || wind_tilt != vec3(0.0)) {
		mat3 wind_view = mat3(scene_data_input.view_matrix);
		vertex += wind_view * wind_d;
#ifdef NORMAL_USED
		// The normal turned with the stem (a small rotation about up x tilt): n + t (n . up) - up (t . n).
		vec3 wind_t = wind_view * wind_tilt;
		vec3 wind_up = wind_view[1];
		vec3 wind_n = normalize(normal);
		normal = wind_n + wind_t * dot(wind_n, wind_up) - wind_up * dot(wind_t, wind_n);
#endif
	}
#endif
#endif // !defined(SKIP_TRANSFORM_USED) && !defined(VERTEX_WORLD_COORDS_USED)

#if defined(FELLOW_WIND_USED) && defined(SKIP_TRANSFORM_USED)
	// FellowEngine (milestone 434, decision 0592): the material's view-space vertex displaced as above.
	if (wind_d != vec3(0.0) || wind_tilt != vec3(0.0)) {
		mat3 wind_view = mat3(scene_data_input.view_matrix);
		vertex += wind_view * wind_d;
#ifdef NORMAL_USED
		vec3 wind_t = wind_view * wind_tilt;
		vec3 wind_up = wind_view[1];
		vec3 wind_n = normalize(normal);
		normal = wind_n + wind_t * dot(wind_n, wind_up) - wind_up * dot(wind_t, wind_n);
#endif
	}
#endif

	// Using world coordinates
#if !defined(SKIP_TRANSFORM_USED) && defined(VERTEX_WORLD_COORDS_USED)

#ifdef FELLOW_WIND_USED
	if (wind_d != vec3(0.0) || wind_tilt != vec3(0.0)) { // (milestone 365: as above)
		vertex += wind_d;
#ifdef NORMAL_USED
		normal = normalize(normal) + wind_tilt * normalize(normal).y - vec3(0.0, 1.0, 0.0) * dot(wind_tilt, normalize(normal));
#endif
	}
#endif
	vertex = (scene_data_input.view_matrix * vec4(vertex, 1.0)).xyz;
#ifdef NORMAL_USED
	normal = (scene_data_input.view_matrix * vec4(normal, 0.0)).xyz;
#endif

#if defined(TANGENT_USED) || defined(NORMAL_MAP_USED) || defined(BENT_NORMAL_MAP_USED) || defined(LIGHT_ANISOTROPY_USED)
	binormal = (scene_data_input.view_matrix * vec4(binormal, 0.0)).xyz;
	tangent = (scene_data_input.view_matrix * vec4(tangent, 0.0)).xyz;
#endif
#endif

	vertex_interp = vertex;

	// Normalize TBN vectors before interpolation, per MikkTSpace.
	// See: http://www.mikktspace.com/
#ifdef NORMAL_USED
	normal_interp = normalize(normal);
#endif

#if defined(TANGENT_USED) || defined(NORMAL_MAP_USED) || defined(BENT_NORMAL_MAP_USED) || defined(LIGHT_ANISOTROPY_USED)
	tangent_interp = normalize(tangent);
	binormal_interp = normalize(binormal);
#endif

#ifndef RENDER_MOTION_VECTORS
	// Calculate shadows.
#ifdef USE_ADDITIVE_LIGHTING
#if defined(ADDITIVE_OMNI) || defined(ADDITIVE_SPOT)
	// Apply normal bias at draw time to avoid issues with scaling non-fused geometry.
	vec3 light_rel_vec = positional_shadows[positional_shadow_index].light_position - vertex_interp;
	float light_length = length(light_rel_vec);
	float aNdotL = abs(dot(normalize(normal_interp), normalize(light_rel_vec)));
	vec3 normal_offset = (1.0 - aNdotL) * positional_shadows[positional_shadow_index].shadow_normal_bias * light_length * normal_interp;

#ifdef ADDITIVE_SPOT
	// Calculate coord here so we can take advantage of prefetch.
	shadow_coord = positional_shadows[positional_shadow_index].shadow_matrix * vec4(vertex_interp + normal_offset, 1.0);
#ifdef FELLOW_SPOT_SHADOW_BIAS
	// FellowEngine (milestone 415, decision 0572): the light's depth bias as Forward+ adds it, in the map's space (the map
	// drawn without one).
	shadow_coord.z += positional_shadows[positional_shadow_index].pad.x;
#endif
#endif

#ifdef ADDITIVE_OMNI
	// Can't interpolate unit direction nicely, so forget about prefetch.
	shadow_coord = vec4(vertex_interp + normal_offset, 1.0);
#endif
#else // ADDITIVE_DIRECTIONAL
	vec3 base_normal_bias = normalize(normal_interp) * (1.0 - max(0.0, dot(directional_shadows[directional_shadow_index].direction, -normalize(normal_interp))));
#ifdef FELLOW_SHADOW_FILTER
	// FellowEngine (milestone 423, decision 0581): Forward+'s biases: the depth bias along the light, the normal bias
	// without its part along the light.
#define FELLOW_DIR_BIASED(m_c) (vertex_interp + directional_shadows[directional_shadow_index].direction * directional_shadows[directional_shadow_index].fellow_bias.m_c + (normal_offset - directional_shadows[directional_shadow_index].direction * dot(directional_shadows[directional_shadow_index].direction, normal_offset)))
#else
#define FELLOW_DIR_BIASED(m_c) (vertex_interp + normal_offset)
#endif
	vec3 normal_offset = base_normal_bias * directional_shadows[directional_shadow_index].shadow_normal_bias.x;
	shadow_coord = directional_shadows[directional_shadow_index].shadow_matrix1 * vec4(FELLOW_DIR_BIASED(x), 1.0);

#if defined(LIGHT_USE_PSSM2) || defined(LIGHT_USE_PSSM4)
	normal_offset = base_normal_bias * directional_shadows[directional_shadow_index].shadow_normal_bias.y;
	shadow_coord2 = directional_shadows[directional_shadow_index].shadow_matrix2 * vec4(FELLOW_DIR_BIASED(y), 1.0);
#endif

#ifdef LIGHT_USE_PSSM4
	normal_offset = base_normal_bias * directional_shadows[directional_shadow_index].shadow_normal_bias.z;
	shadow_coord3 = directional_shadows[directional_shadow_index].shadow_matrix3 * vec4(FELLOW_DIR_BIASED(z), 1.0);
	normal_offset = base_normal_bias * directional_shadows[directional_shadow_index].shadow_normal_bias.w;
	shadow_coord4 = directional_shadows[directional_shadow_index].shadow_matrix4 * vec4(FELLOW_DIR_BIASED(w), 1.0);
#endif //LIGHT_USE_PSSM4
#undef FELLOW_DIR_BIASED

#endif // !(defined(ADDITIVE_OMNI) || defined(ADDITIVE_SPOT))
#endif // USE_ADDITIVE_LIGHTING

#if defined(RENDER_SHADOWS) && !defined(RENDER_SHADOWS_LINEAR)
	// This is an optimized version of normalize(vertex_interp) * scene_data_input.shadow_bias / length(vertex_interp).
	float light_length_sq = dot(vertex_interp, vertex_interp);
	vertex_interp += vertex_interp * scene_data_input.shadow_bias / light_length_sq;
#endif
#endif // RENDER_MOTION_VECTORS

#if defined(OVERRIDE_POSITION)
	clip_position_output = position;
#else
	clip_position_output = projection_matrix * vec4(vertex_interp, 1.0);
#endif

#if !defined(RENDER_SHADOWS) && !defined(RENDER_SHADOWS_LINEAR)
#ifdef Z_CLIP_SCALE_USED
	clip_position_output.z = mix(clip_position_output.w, clip_position_output.z, z_clip_scale);
#endif
#endif

#ifdef RENDER_MATERIAL
	vec2 uv_dest_attrib;
	if (uv_scale_input != vec4(0.0)) {
		uv_dest_attrib = (uv2_attrib_input.xy - 0.5) * uv_scale_input.zw;
	} else {
		uv_dest_attrib = uv2_attrib_input.xy;
	}

	clip_position_output.xy = (uv_dest_attrib + uv_offset) * 2.0 - 1.0;
	clip_position_output.z = 0.00001;
	clip_position_output.w = 1.0;
#endif

#ifndef RENDER_MOTION_VECTORS
#ifdef USE_VERTEX_LIGHTING
#if !defined(MODE_RENDER_DEPTH) && !defined(MODE_UNSHADED)
#ifdef USE_MULTIVIEW
	vec3 view = -normalize(vertex_interp - eye_offset);
#else
	vec3 view = -normalize(vertex_interp);
#endif
	diffuse_light_interp = vec3(0.0);
	specular_light_interp = vec3(0.0);
#ifdef BASE_PASS
#ifndef DISABLE_LIGHT_DIRECTIONAL
	for (uint i = uint(0); i < scene_data_input.directional_light_count; i++) {
		if (!bool(directional_lights[i].mask & layer_mask)) {
			continue;
		}
#if defined(USE_LIGHTMAP) && !defined(DISABLE_LIGHTMAP)
		if (bool(directional_lights[i].enabled_bake_mode & DIRECTIONAL_LIGHT_BAKE_STATIC)) {
			continue;
		}
#endif
		light_compute(normal_interp, normalize(directional_lights[i].direction), normalize(view), directional_lights[i].color * directional_lights[i].energy, true, roughness,
				diffuse_light_interp.rgb,
				specular_light_interp.rgb);
	}
#endif // !DISABLE_LIGHT_DIRECTIONAL

#ifndef DISABLE_LIGHT_OMNI
	for (uint i = 0u; i < omni_light_count; i++) {
		light_process_omni(omni_light_indices[i], vertex_interp, view, normal_interp, roughness,
				diffuse_light_interp.rgb, specular_light_interp.rgb);
	}
#endif // !DISABLE_LIGHT_OMNI

#ifndef DISABLE_LIGHT_SPOT
	for (uint i = 0u; i < spot_light_count; i++) {
		light_process_spot(spot_light_indices[i], vertex_interp, view, normal_interp, roughness,
				diffuse_light_interp.rgb, specular_light_interp.rgb);
	}
#endif // !DISABLE_LIGHT_SPOT
#endif // BASE_PASS

/* ADDITIVE LIGHTING PASS */
#ifdef USE_ADDITIVE_LIGHTING
	additive_diffuse_light_interp = vec3(0.0);
	additive_specular_light_interp = vec3(0.0);
#if !defined(ADDITIVE_OMNI) && !defined(ADDITIVE_SPOT)

	if (bool(directional_lights[directional_shadow_index].mask & layer_mask)) {
		light_compute(normal_interp, normalize(directional_lights[directional_shadow_index].direction), normalize(view), directional_lights[directional_shadow_index].color * directional_lights[directional_shadow_index].energy, true, roughness,
				additive_diffuse_light_interp.rgb,
				additive_specular_light_interp.rgb);
	}
#endif // !defined(ADDITIVE_OMNI) && !defined(ADDITIVE_SPOT)

#ifdef ADDITIVE_OMNI
	light_process_omni(omni_light_index, vertex_interp, view, normal_interp, roughness,
			additive_diffuse_light_interp.rgb, additive_specular_light_interp.rgb);
#endif // ADDITIVE_OMNI

#ifdef ADDITIVE_SPOT
	light_process_spot(spot_light_index, vertex_interp, view, normal_interp, roughness,
			additive_diffuse_light_interp.rgb, additive_specular_light_interp.rgb);
#endif // ADDITIVE_SPOT

#endif // USE_ADDITIVE_LIGHTING
#endif // !defined(MODE_RENDER_DEPTH) && !defined(MODE_UNSHADED)
#endif // USE_VERTEX_LIGHTING
#endif // RENDER_MOTION_VECTORS
}

void main() {
#if defined(RENDER_MOTION_VECTORS)

#ifdef USE_INSTANCING
	// Check for inactive particle instances.
	highp vec4 input_instance_xform0;
	highp vec4 input_instance_xform1;
	highp vec4 input_instance_xform2;
	highp uvec4 input_instance_color_custom_data;
	if (prev_instance_xform0.xyz == vec3(0.0, 0.0, 0.0)) {
		input_instance_xform0 = instance_xform0;
		input_instance_xform1 = instance_xform1;
		input_instance_xform2 = instance_xform2;
		input_instance_color_custom_data = instance_color_custom_data;
	} else {
		input_instance_xform0 = prev_instance_xform0;
		input_instance_xform1 = prev_instance_xform1;
		input_instance_xform2 = prev_instance_xform2;
		input_instance_color_custom_data = prev_instance_color_custom_data;
	}
#endif

#ifdef FELLOW_WIND_USED
	fellow_wind_prev = true;
#endif
	vertex_shader(prev_vertex_attrib,
			compressed_aabb_size,
			compressed_aabb_position,
			prev_world_transform,
			model_flags,
			prev_scene_data_block.data,
#ifdef USE_INSTANCING
			input_instance_xform0, input_instance_xform1, input_instance_xform2,
			input_instance_color_custom_data,
#endif
#ifdef NORMAL_USED
			prev_normal_attrib,
#endif
#if defined(COLOR_USED)
			color_attrib,
#endif
#if defined(UV_USED)
			uv_attrib,
#endif
#if defined(UV2_USED) || defined(USE_LIGHTMAP) || defined(RENDER_MATERIAL)
			uv2_attrib,
#endif
#ifdef USE_MULTIVIEW
			prev_multiview_data_block.data.projection_matrix_view[ViewIndex],
			prev_multiview_data_block.data.inv_projection_matrix_view[ViewIndex],
			prev_multiview_data_block.data.eye_offset[ViewIndex].xyz,
#endif
			uv_scale,
			prev_clip_position);
#ifdef FELLOW_WIND_USED
	fellow_wind_prev = false;
#endif
#else
	vec4 clip_position;
#endif // defined(RENDER_MOTION_VECTORS)

	vertex_shader(vertex_angle_attrib,
			compressed_aabb_size,
			compressed_aabb_position,
			world_transform,
			model_flags,
			scene_data_block.data,
#ifdef USE_INSTANCING
			instance_xform0, instance_xform1, instance_xform2,
			instance_color_custom_data,
#endif
#ifdef NORMAL_USED
			axis_tangent_attrib,
#endif
#if defined(COLOR_USED)
			color_attrib,
#endif
#if defined(UV_USED)
			uv_attrib,
#endif
#if defined(UV2_USED) || defined(USE_LIGHTMAP) || defined(RENDER_MATERIAL)
			uv2_attrib,
#endif
#ifdef USE_MULTIVIEW
			multiview_data_block.data.projection_matrix_view[ViewIndex],
			multiview_data_block.data.inv_projection_matrix_view[ViewIndex],
			multiview_data_block.data.eye_offset[ViewIndex].xyz,
#endif
			uv_scale,
			clip_position);

	gl_Position = clip_position;
#ifdef USE_INSTANCING
	if (fellow_range_out) {
		gl_Position = vec4(2.0, 2.0, 2.0, 1.0); // decision 0543: outside the view and its depth range, clipped
	}
#endif
}

/* clang-format off */
#[fragment]

// Default to SPECULAR_SCHLICK_GGX.
#if !defined(SPECULAR_DISABLED) && !defined(SPECULAR_SCHLICK_GGX) && !defined(SPECULAR_TOON)
#define SPECULAR_SCHLICK_GGX
#endif

#if !defined(MODE_RENDER_DEPTH) || defined(TANGENT_USED) || defined(NORMAL_MAP_USED) || defined(BENT_NORMAL_MAP_USED) || defined(LIGHT_ANISOTROPY_USED) ||defined(LIGHT_CLEARCOAT_USED)
#ifndef NORMAL_USED
#define NORMAL_USED
#endif
#endif

#ifdef MODE_UNSHADED
#ifdef USE_ADDITIVE_LIGHTING
#undef USE_ADDITIVE_LIGHTING
#endif
#endif // MODE_UNSHADED

#ifndef MODE_RENDER_DEPTH
#include "tonemap_inc.glsl"
#endif

#ifdef FELLOW_MULTISCATTER
// FellowEngine (milestone 407, decision 0564): the environment BRDF of the other renderers (their DFG table: x the
// part f90 scales, y the directional albedo) and their multiscattering compensation 1 + f0 (1 / y - 1), set in the
// fragment's main once f0 is known. Milestone 419 (decision 0577): the table is Forward+'s as it reads it
// (integrate_dfg.glsl's integral, separable Smith-Schlick with k = roughness² / 2 and 1 024 samples, 128 x 128 half
// floats read with bilinear filtering), 16 x 16 values by the square roots of roughness and NdotV, which crowd them
// where the table changes fastest: towards grazing angles and smooth surfaces.
const vec2 FELLOW_DFG[256] = vec2[256](
		vec2(0.9771, 0.9961), vec2(0.9746, 0.9963), vec2(0.9134, 0.9989), vec2(0.8154, 0.9995), vec2(0.6913, 1.0000),
		vec2(0.5551, 1.0000), vec2(0.4181, 1.0000), vec2(0.2929, 1.0000), vec2(0.1876, 1.0000), vec2(0.1074, 1.0000),
		vec2(0.0529, 1.0000), vec2(0.0211, 1.0000), vec2(0.0061, 1.0000), vec2(0.0010, 1.0000), vec2(0.0000, 1.0000),
		vec2(0.0000, 1.0000), vec2(0.9750, 0.9940), vec2(0.9726, 0.9943), vec2(0.9130, 0.9984), vec2(0.8152, 0.9993),
		vec2(0.6913, 0.9999), vec2(0.5551, 0.9999), vec2(0.4181, 1.0000), vec2(0.2929, 1.0000), vec2(0.1876, 1.0000),
		vec2(0.1074, 1.0000), vec2(0.0529, 1.0000), vec2(0.0211, 1.0000), vec2(0.0061, 1.0000), vec2(0.0010, 1.0000),
		vec2(0.0000, 1.0000), vec2(0.0000, 1.0000), vec2(0.9026, 0.9211), vec2(0.9036, 0.9247), vec2(0.8974, 0.9816),
		vec2(0.8090, 0.9922), vec2(0.6887, 0.9957), vec2(0.5534, 0.9974), vec2(0.4175, 0.9984), vec2(0.2925, 0.9988),
		vec2(0.1875, 0.9991), vec2(0.1073, 0.9996), vec2(0.0529, 0.9996), vec2(0.0211, 0.9996), vec2(0.0061, 1.0000),
		vec2(0.0010, 1.0000), vec2(0.0000, 1.0000), vec2(0.0000, 1.0000), vec2(0.6909, 0.7123), vec2(0.6999, 0.7235),
		vec2(0.8311, 0.9119), vec2(0.7836, 0.9622), vec2(0.6767, 0.9791), vec2(0.5477, 0.9874), vec2(0.4145, 0.9918),
		vec2(0.2912, 0.9942), vec2(0.1868, 0.9961), vec2(0.1071, 0.9971), vec2(0.0528, 0.9979), vec2(0.0211, 0.9987),
		vec2(0.0060, 0.9992), vec2(0.0010, 0.9995), vec2(0.0000, 0.9997), vec2(0.0000, 1.0000), vec2(0.5681, 0.6200),
		vec2(0.5733, 0.6258), vec2(0.6859, 0.7693), vec2(0.7138, 0.8857), vec2(0.6432, 0.9359), vec2(0.5311, 0.9608),
		vec2(0.4062, 0.9738), vec2(0.2872, 0.9820), vec2(0.1851, 0.9874), vec2(0.1065, 0.9912), vec2(0.0527, 0.9937),
		vec2(0.0211, 0.9957), vec2(0.0061, 0.9973), vec2(0.0010, 0.9982), vec2(0.0000, 0.9992), vec2(0.0000, 1.0000),
		vec2(0.5452, 0.6696), vec2(0.5432, 0.6664), vec2(0.5361, 0.6496), vec2(0.5887, 0.7626), vec2(0.5713, 0.8530),
		vec2(0.4931, 0.9065), vec2(0.3868, 0.9372), vec2(0.2779, 0.9564), vec2(0.1813, 0.9697), vec2(0.1050, 0.9784),
		vec2(0.0523, 0.9846), vec2(0.0211, 0.9894), vec2(0.0061, 0.9932), vec2(0.0010, 0.9961), vec2(0.0000, 0.9982),
		vec2(0.0000, 1.0000), vec2(0.5031, 0.7318), vec2(0.4998, 0.7260), vec2(0.4462, 0.6325), vec2(0.4555, 0.6621),
		vec2(0.4619, 0.7452), vec2(0.4240, 0.8212), vec2(0.3483, 0.8741), vec2(0.2590, 0.9118), vec2(0.1728, 0.9374),
		vec2(0.1020, 0.9546), vec2(0.0517, 0.9677), vec2(0.0213, 0.9782), vec2(0.0063, 0.9856), vec2(0.0011, 0.9911),
		vec2(0.0001, 0.9956), vec2(0.0000, 1.0000), vec2(0.4268, 0.7766), vec2(0.4243, 0.7714), vec2(0.3769, 0.6715),
		vec2(0.3557, 0.6370), vec2(0.3498, 0.6674), vec2(0.3313, 0.7283), vec2(0.2876, 0.7917), vec2(0.2247, 0.8449),
		vec2(0.1563, 0.8851), vec2(0.0958, 0.9158), vec2(0.0504, 0.9398), vec2(0.0215, 0.9578), vec2(0.0067, 0.9712),
		vec2(0.0013, 0.9820), vec2(0.0001, 0.9913), vec2(0.0000, 0.9971), vec2(0.3349, 0.8069), vec2(0.3335, 0.8030),
		vec2(0.3028, 0.7214), vec2(0.2773, 0.6626), vec2(0.2602, 0.6488), vec2(0.2429, 0.6719), vec2(0.2163, 0.7173),
		vec2(0.1770, 0.7689), vec2(0.1302, 0.8181), vec2(0.0843, 0.8608), vec2(0.0468, 0.8955), vec2(0.0212, 0.9229),
		vec2(0.0073, 0.9444), vec2(0.0016, 0.9616), vec2(0.0002, 0.9777), vec2(0.0000, 0.9898), vec2(0.2465, 0.8256),
		vec2(0.2457, 0.8229), vec2(0.2282, 0.7632), vec2(0.2086, 0.7049), vec2(0.1907, 0.6696), vec2(0.1733, 0.6621),
		vec2(0.1533, 0.6785), vec2(0.1283, 0.7119), vec2(0.0985, 0.7530), vec2(0.0677, 0.7956), vec2(0.0402, 0.8328),
		vec2(0.0200, 0.8706), vec2(0.0077, 0.9033), vec2(0.0020, 0.9307), vec2(0.0003, 0.9533), vec2(0.0000, 0.9730),
		vec2(0.1722, 0.8320), vec2(0.1718, 0.8302), vec2(0.1622, 0.7892), vec2(0.1493, 0.7410), vec2(0.1352, 0.7011),
		vec2(0.1206, 0.6771), vec2(0.1049, 0.6704), vec2(0.0877, 0.6796), vec2(0.0686, 0.6983), vec2(0.0494, 0.7291),
		vec2(0.0314, 0.7661), vec2(0.0170, 0.8032), vec2(0.0074, 0.8406), vec2(0.0023, 0.8754), vec2(0.0004, 0.9071),
		vec2(0.0000, 0.9336), vec2(0.1156, 0.8232), vec2(0.1154, 0.8221), vec2(0.1099, 0.7944), vec2(0.1019, 0.7583),
		vec2(0.0922, 0.7219), vec2(0.0814, 0.6916), vec2(0.0699, 0.6703), vec2(0.0578, 0.6579), vec2(0.0453, 0.6636),
		vec2(0.0333, 0.6783), vec2(0.0221, 0.7021), vec2(0.0129, 0.7317), vec2(0.0063, 0.7639), vec2(0.0023, 0.7960),
		vec2(0.0005, 0.8301), vec2(0.0000, 0.8613), vec2(0.0754, 0.7966), vec2(0.0753, 0.7959), vec2(0.0720, 0.7774),
		vec2(0.0670, 0.7509), vec2(0.0606, 0.7206), vec2(0.0532, 0.6896), vec2(0.0452, 0.6615), vec2(0.0370, 0.6459),
		vec2(0.0290, 0.6389), vec2(0.0213, 0.6386), vec2(0.0145, 0.6447), vec2(0.0089, 0.6561), vec2(0.0047, 0.6742),
		vec2(0.0020, 0.6962), vec2(0.0005, 0.7219), vec2(0.0000, 0.7483), vec2(0.0483, 0.7517), vec2(0.0482, 0.7512),
		vec2(0.0462, 0.7387), vec2(0.0430, 0.7189), vec2(0.0388, 0.6937), vec2(0.0338, 0.6651), vec2(0.0285, 0.6419),
		vec2(0.0232, 0.6220), vec2(0.0180, 0.6049), vec2(0.0132, 0.5918), vec2(0.0091, 0.5818), vec2(0.0057, 0.5785),
		vec2(0.0032, 0.5783), vec2(0.0014, 0.5828), vec2(0.0005, 0.5907), vec2(0.0001, 0.6023), vec2(0.0307, 0.6890),
		vec2(0.0306, 0.6886), vec2(0.0293, 0.6790), vec2(0.0272, 0.6637), vec2(0.0243, 0.6423), vec2(0.0211, 0.6202),
		vec2(0.0177, 0.5977), vec2(0.0142, 0.5746), vec2(0.0110, 0.5515), vec2(0.0080, 0.5301), vec2(0.0055, 0.5097),
		vec2(0.0035, 0.4923), vec2(0.0020, 0.4771), vec2(0.0009, 0.4648), vec2(0.0003, 0.4543), vec2(0.0000, 0.4465),
		vec2(0.0197, 0.6133), vec2(0.0197, 0.6130), vec2(0.0188, 0.6051), vec2(0.0173, 0.5917), vec2(0.0153, 0.5733),
		vec2(0.0132, 0.5537), vec2(0.0109, 0.5313), vec2(0.0087, 0.5062), vec2(0.0066, 0.4805), vec2(0.0048, 0.4534),
		vec2(0.0033, 0.4281), vec2(0.0021, 0.4017), vec2(0.0012, 0.3774), vec2(0.0006, 0.3538), vec2(0.0002, 0.3315),
		vec2(0.0000, 0.3115)
);

vec2 fellow_dfg(float p_roughness, float p_ndotv) {
	vec2 p = sqrt(vec2(clamp(p_roughness, 0.0, 1.0), clamp(p_ndotv, 0.0, 1.0))) * 15.0;
	ivec2 i0 = ivec2(min(floor(p), vec2(14.0)));
	vec2 t = p - vec2(i0);
	int k = i0.x * 16 + i0.y;
	return mix(mix(FELLOW_DFG[k], FELLOW_DFG[k + 1], t.y), mix(FELLOW_DFG[k + 16], FELLOW_DFG[k + 17], t.y), t.x);
}

vec2 fellow_dfg_env = vec2(0.0, 1.0);
vec3 fellow_energy_compensation = vec3(1.0);
#endif

#ifdef LIGHT_DUAL_SPECULAR_USED
// FellowEngine (decision 0604): skin's two specular lobes, written by the material in every pass (DUAL_SPECULAR), read by
// light_compute(). Unreal's defaults.
vec3 fellow_dual_specular = vec3(0.75, 1.3, 0.85);
#endif

#ifdef LIGHT_HAIR_USED
// FellowEngine (decision 0607): hair fibres' reflection, written by the material (HAIR, HAIR_TILT), read by
// light_compute().
float fellow_hair = 1.0;
float fellow_hair_tilt = 0.035;
#endif
#include "stdlib_inc.glsl"

/* texture unit usage, N is max_texture_unit-N

1-color correction // In tonemap_inc.glsl
2-radiance
3-shadow
4-lightmap textures
5-shadowmask textures
6-screen
7-depth
8-reflection probe 1
9-reflection probe 2
10-area light LUT 1
11-area light LUT 2

*/

#define M_PI 3.14159265359
/* clang-format on */

#define SHADER_IS_SRGB true
#define SHADER_SPACE_FAR -1.0

#ifdef USE_MULTIVIEW
#define OUTPUT_IS_MULTIVIEW true
#else
#define OUTPUT_IS_MULTIVIEW false
#endif

#if defined(RENDER_SHADOWS) || defined(RENDER_SHADOWS_LINEAR)
#define IN_SHADOW_PASS true
#else
#define IN_SHADOW_PASS false
#endif

#define FLAGS_NON_UNIFORM_SCALE (1 << 4)

/* Varyings */

#if defined(RENDER_MOTION_VECTORS)
in highp vec4 clip_position;
in highp vec4 prev_clip_position;
#endif

#ifndef RENDER_MOTION_VECTORS
#if defined(COLOR_USED)
in vec4 color_interp;
#endif

#if defined(UV_USED)
in vec2 uv_interp;
#endif

#if defined(UV2_USED)
in vec2 uv2_interp;
#else
#ifdef USE_LIGHTMAP
in vec2 uv2_interp;
#endif
#endif

#if defined(TANGENT_USED) || defined(NORMAL_MAP_USED) || defined(BENT_NORMAL_MAP_USED) || defined(LIGHT_ANISOTROPY_USED)
in vec3 tangent_interp;
in vec3 binormal_interp;
#endif

#ifdef NORMAL_USED
in vec3 normal_interp;
#endif

in highp vec3 vertex_interp;

#ifdef USE_ADDITIVE_LIGHTING
in highp vec4 shadow_coord;

#if defined(LIGHT_USE_PSSM2) || defined(LIGHT_USE_PSSM4)
in highp vec4 shadow_coord2;
#endif

#ifdef LIGHT_USE_PSSM4
in highp vec4 shadow_coord3;
in highp vec4 shadow_coord4;
#endif //LIGHT_USE_PSSM4
#endif

#ifdef USE_RADIANCE_MAP

#define RADIANCE_MAX_LOD 5.0

uniform samplerCube radiance_map; // texunit:-2

#endif // USE_RADIANCE_MAP

#ifndef DISABLE_REFLECTION_PROBE

#define REFLECTION_PROBE_MAX_LOD 8.0

uniform bool refprobe1_use_box_project;
uniform highp vec3 refprobe1_box_extents;
uniform vec3 refprobe1_box_offset;
uniform highp mat4 refprobe1_local_matrix;
uniform bool refprobe1_exterior;
uniform float refprobe1_intensity;
uniform float refprobe1_blend_distance;
uniform int refprobe1_ambient_mode;
uniform vec4 refprobe1_ambient_color;

uniform samplerCube refprobe1_texture; // texunit:-8

#ifdef SECOND_REFLECTION_PROBE

uniform bool refprobe2_use_box_project;
uniform highp vec3 refprobe2_box_extents;
uniform vec3 refprobe2_box_offset;
uniform highp mat4 refprobe2_local_matrix;
uniform bool refprobe2_exterior;
uniform float refprobe2_intensity;
uniform float refprobe2_blend_distance;
uniform int refprobe2_ambient_mode;
uniform vec4 refprobe2_ambient_color;

uniform samplerCube refprobe2_texture; // texunit:-9

#endif // SECOND_REFLECTION_PROBE

#endif // DISABLE_REFLECTION_PROBE

layout(std140) uniform GlobalShaderUniformData { //ubo:1
	vec4 global_shader_uniforms[MAX_GLOBAL_SHADER_UNIFORMS];
};

/* Material Uniforms */
#ifdef MATERIAL_UNIFORMS_USED

/* clang-format off */
layout(std140) uniform MaterialUniforms { // ubo:3

#MATERIAL_UNIFORMS

};
/* clang-format on */

#endif

#if defined(FELLOW_WIND_USED) && !defined(MODE_RENDER_DEPTH)
in highp float fellow_wind_sheen_interp; // FellowEngine wind's sheen (milestone 366)
#endif

struct SceneData {
	highp mat4 projection_matrix;
	highp mat4 inv_projection_matrix;
	highp mat4 inv_view_matrix;
	highp mat4 view_matrix;

	// Used for billboards to cast correct shadows.
	highp mat4 main_cam_inv_view_matrix;

	vec2 viewport_size;
	vec2 screen_pixel_size;

	mediump vec4 ambient_light_color_energy;

	mediump float ambient_color_sky_mix;
	uint directional_shadow_count;
	float emissive_exposure_normalization;
	bool use_ambient_light;

	bool use_ambient_cubemap;
	bool use_reflection_cubemap;
	float fog_aerial_perspective;
	float time;

	mat3x4 radiance_inverse_xform;

	uint directional_light_count;
	float z_far;
	float z_near;
	float IBL_exposure_normalization;

	bool fog_enabled;
	uint fog_mode;
	float fog_density;
	float fog_height;

	float fog_height_density;
	float fog_depth_curve;
	float fog_sun_scatter;
	float fog_depth_begin;

	vec3 fog_light_color;
	float fog_depth_end;

	float shadow_bias;
	float luminance_multiplier;
	uint camera_visible_layers;
	bool pancake_shadows;
};

layout(std140) uniform SceneDataBlock { // ubo:2
	SceneData data;
}
scene_data_block;

#if ((defined(FELLOW_WETNESS) || defined(FELLOW_LIGHT_FUNCTION) || defined(FELLOW_DECALS) || defined(FELLOW_LIGHT_GRID)) && !defined(MODE_RENDER_DEPTH) && !defined(MODE_UNSHADED)) || ((defined(FELLOW_VOLUMETRIC_FOG) || defined(FELLOW_RAINBOW)) && !defined(MODE_RENDER_DEPTH))
// FellowEngine's block (FellowCompatibilityWind's), read by the weather on surfaces, (milestone 401) the light function,
// (milestone 403) the decals, (milestone 411) the volumetric fog, (milestone 414) the light grid and (milestone 418) the
// rainbow.
#include "fellow_weather_block_inc.glsl"
#endif

#if defined(FELLOW_RAINBOW) && !defined(MODE_RENDER_DEPTH) && defined(BASE_PASS)
// FellowEngine (milestone 418, decision 0575): FellowRain3D's rainbow (decision 0134), as the other renderers add it to
// their colour buffer after the opaque pass (fellow_rainbow_inc.glsl): around the point opposite the sun, from the bows'
// table (Fellow::rainbow_table(), 30° to 60°) on the fourteenth unit from the top of both stages' range (decision 0547),
// more of it the further the surface is.
uniform highp sampler2D fellow_rainbow_table; // texunit:-1038

vec3 fellow_rainbow(highp vec3 p_vertex) {
	highp float dist = length(p_vertex);
	highp vec3 d = p_vertex / max(dist, 1e-4);
	highp float theta = degrees(acos(clamp(dot(d, fellow_weather.rainbow[0].xyz), -1.0, 1.0)));
	if (theta <= 30.0 || theta >= 60.0) {
		return vec3(0.0);
	}
	vec3 bow = textureLod(fellow_rainbow_table, vec2((theta - 30.0) / 30.0, 0.5), 0.0).rgb;
	// Faded out at the table's ends (the primary's inner glow, the secondary's outer).
	bow *= smoothstep(30.0, 34.0, theta) * smoothstep(60.0, 56.0, theta);
	float rain = 1.0 - exp(-dist * fellow_weather.rainbow[0].w);
	return bow * fellow_weather.rainbow[1].rgb * rain;
}
#endif

#if defined(FELLOW_VOLUMETRIC_FOG) && !defined(MODE_RENDER_DEPTH)
// FellowEngine (milestone 411, decision 0568): the environment's volumetric fog, which stock draws on Forward+ only: the
// frame's volume (drivers/gles3/effects/fellow_volumetric_fog.h), its slices side by side in an atlas on the eleventh unit
// from the top of both stages' range (decision 0547), read as Forward+ reads its 3D texture (scene_forward_clustered.glsl's
// volumetric_fog_process): at the point's place on the screen and its depth over the fog's length to the power of
// 1 / its detail spread, filtered linearly within a slice and between the two nearest. In-scattered light (rgb) and
// transmittance (a).
uniform highp sampler2D fellow_vfog; // texunit:-1035

vec4 fellow_vfog_slice(float p_slice, highp vec2 p_texel) {
	highp vec4 v = fellow_weather.volumetric_fog[1];
	highp vec2 tile = vec2(mod(p_slice, v.w), floor(p_slice / v.w));
	return textureLod(fellow_vfog, (tile * v.xy + p_texel) * fellow_weather.volumetric_fog[2].xy, 0.0);
}

vec4 fellow_volumetric_fog(highp vec3 p_vertex) {
	highp vec4 p = fellow_weather.volumetric_fog[0];
	highp vec4 v = fellow_weather.volumetric_fog[1];
	highp float z = -p_vertex.z * p.x;
	if (z < 0.0) {
		return vec4(0.0, 0.0, 0.0, 1.0);
	}
	// The screen's place, 0 at the top as Forward+'s (the frame is drawn upside down unless p.z says otherwise).
	highp vec2 uv = gl_FragCoord.xy * scene_data_block.data.screen_pixel_size;
	uv.y = p.z > 0.5 ? 1.0 - uv.y : uv.y;
	highp float w = z < 1.0 ? pow(z, p.y) : 1.0;
	highp vec2 texel = clamp(uv * v.xy, vec2(0.5), v.xy - 0.5);
	highp float f = w * v.z - 0.5;
	highp float s0 = clamp(floor(f), 0.0, v.z - 1.0);
	highp float s1 = min(s0 + 1.0, v.z - 1.0);
	return mix(fellow_vfog_slice(s0, texel), fellow_vfog_slice(s1, texel), clamp(f - s0, 0.0, 1.0));
}
#endif

#if defined(FELLOW_DECALS) && !defined(MODE_RENDER_DEPTH) && !defined(MODE_UNSHADED)
// FellowEngine (milestone 403, decision 0560): decals, which stock's renderer does not draw: the draw's decals (at most 8,
// their indices among the view's), their data in FellowEngine's block (10 vectors each), their textures in the
// renderer's two decal arrays (drivers/gles3/effects/fellow_projectors.h) on the ninth and tenth units from the top of
// both stages' range (decision 0547): albedo and emission in an sRGB array, normal and ORM as stored. Applied as the
// Mobile renderer applies them (scene_forward_mobile.glsl), after the material's code, on its linear albedo.
#define FELLOW_DECALS_APPLIED
uniform mediump sampler2DArray fellow_decal_srgb; // texunit:-1033
uniform mediump sampler2DArray fellow_decal_linear; // texunit:-1034
uniform highp uint fellow_decal_indices[8];
uniform highp uint fellow_decal_count;
#endif

#if defined(FELLOW_LIGHT_FUNCTION) && !defined(MODE_RENDER_DEPTH) && !defined(MODE_UNSHADED) && !defined(USE_VERTEX_LIGHTING)
// FellowEngine (milestone 401, decision 0558): a directional light's light function (FellowLightFunction3D, decision
// 0473), which stock does not draw: its texture repeated over the light's plane, as the RenderingDevice renderers read it
// (scene_forward_clustered.glsl), on the eighth unit from the top of both stages' range (decision 0547). The block holds
// the plane's axes, the light's index and its layer of the renderer's sRGB array of light functions (decoded before
// filtering, as their read through the texture's sRGB view).
#define FELLOW_LIGHT_FUNCTION_APPLIED
uniform mediump sampler2DArray fellow_light_function; // texunit:-1032

vec3 fellow_light_function_at(uint p_index, highp vec3 p_vertex) {
	if (float(p_index) != fellow_weather.light_function[2].x) {
		return vec3(1.0);
	}
	highp vec2 uv = vec2(dot(p_vertex, fellow_weather.light_function[0].xyz) + fellow_weather.light_function[0].w, dot(p_vertex, fellow_weather.light_function[1].xyz) + fellow_weather.light_function[1].w);
	vec3 c = texture(fellow_light_function, vec3(uv, fellow_weather.light_function[2].z)).rgb;
	return mix(vec3(1.0), c, fellow_weather.light_function[2].y);
}
#define FELLOW_LIGHT_FUNCTION_COLOR(m_index) fellow_light_function_at(m_index, vertex)
#else
#define FELLOW_LIGHT_FUNCTION_COLOR(m_index) vec3(1.0)
#endif

#if defined(FELLOW_WETNESS) && !defined(MODE_RENDER_DEPTH) && !defined(MODE_UNSHADED)
// FellowEngine weather on surfaces (milestone 391, decision 0548): the RenderingDevice renderers' code
// (renderer_rd/shaders/fellow_weather_surface_inc.glsl) with this renderer's reads — wet surfaces, puddles and (milestone
// 393) their ripples, ice, hoarfrost, slush and snow with (milestone 394) its tracks, sheltered by the rain's
// heightfield. Without the weathering. Its block is FellowCompatibilityWind's.
#define FELLOW_WETNESS_APPLIED

// The rain's heightfield (a depth texture, which OpenGL ES does not filter: read through a nearest sampler object and
// interpolated here), on the third unit from the top of both stages' range (decision 0547).
uniform highp sampler2D fellow_rain_occlusion; // texunit:-1027
// Milestone 393 (decision 0550): the rain's ripples (FellowRain3D's kernel as the renderer's pass,
// drivers/gles3/effects/fellow_ripples.h), on the fourth unit from the top.
uniform highp sampler2D fellow_rain_ripples; // texunit:-1028
// Milestone 394 (decision 0551): the snow's tracks (FellowRain3D's kernel as the renderer's pass,
// drivers/gles3/effects/fellow_snow_tracks.h), on the fifth unit from the top.
uniform highp sampler2D fellow_snow_tracks; // texunit:-1029

float fellow_wx_occlusion(highp vec2 p_uv) {
	ivec2 size = textureSize(fellow_rain_occlusion, 0);
	highp vec2 p = p_uv * vec2(size) - 0.5;
	highp vec2 fl = floor(p);
	vec2 f = p - fl;
	ivec2 i = ivec2(fl);
	ivec2 hi = size - 1;
	float a = texelFetch(fellow_rain_occlusion, clamp(i, ivec2(0), hi), 0).r;
	float b = texelFetch(fellow_rain_occlusion, clamp(i + ivec2(1, 0), ivec2(0), hi), 0).r;
	float c = texelFetch(fellow_rain_occlusion, clamp(i + ivec2(0, 1), ivec2(0), hi), 0).r;
	float d = texelFetch(fellow_rain_occlusion, clamp(i + ivec2(1, 1), ivec2(0), hi), 0).r;
	return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

// The puddles' noise worked out here: fellow_rain.glsl's value noise (16 x 16 cells over the unit square, tiling), which
// the RenderingDevice renderers read from their ripple texture's alpha. That texture's mip levels (2 x 2 means of its
// 256 x 256 texels) as the noise's contrast falling toward its mean, level by level as measured over the texture.
float fellow_wx_lattice(ivec2 p_cell) {
	vec3 p = fract(vec3(vec2(p_cell & 15), 91.7) * vec3(0.1031, 0.1030, 0.0973));
	p += dot(p, p.yxz + 33.33);
	return fract((p.x + p.y) * p.z);
}

float fellow_wx_value_noise(highp vec2 p_uv, float p_lod) {
	highp vec2 p = p_uv * 16.0;
	highp vec2 fl = floor(p);
	ivec2 i = ivec2(fl);
	vec2 f = p - fl;
	vec2 u = f * f * (3.0 - 2.0 * f);
	float n = mix(mix(fellow_wx_lattice(i), fellow_wx_lattice(i + ivec2(1, 0)), u.x), mix(fellow_wx_lattice(i + ivec2(0, 1)), fellow_wx_lattice(i + ivec2(1, 1)), u.x), u.y);
	const float MEAN = 0.4955;
	const float CONTRAST[9] = float[9](1.0, 0.9964, 0.9821, 0.9271, 0.6193, 0.4437, 0.2432, 0.1160, 0.0);
	float l = clamp(p_lod, 0.0, 8.0);
	int k = min(int(l), 7);
	return MEAN + (n - MEAN) * mix(CONTRAST[k], CONTRAST[k + 1], l - float(k));
}

#ifdef FELLOW_WX_NOISE_TEXTURE
// Milestone 433 (decision 0591): read from the ripple texture's alpha with its mip levels where its pass has been drawn
// (the block's ripples.w), as the other renderers read it.
#define FELLOW_WX_NOISE(m_uv, m_lod) (fellow_weather.data.ripples.w > 0.5 ? textureLod(fellow_rain_ripples, m_uv, m_lod).a : fellow_wx_value_noise(m_uv, m_lod))
#else
#define FELLOW_WX_NOISE(m_uv, m_lod) fellow_wx_value_noise(m_uv, m_lod)
#endif
#define FELLOW_WX_RIPPLES(m_uv, m_lod) textureLod(fellow_rain_ripples, m_uv, m_lod).rg
#define FELLOW_WX_OCCLUSION(m_uv) fellow_wx_occlusion(m_uv)
#define FELLOW_WX_TRACKS(m_uv) textureLod(fellow_snow_tracks, m_uv, 0.0).r
#define FELLOW_WX_TRACKS_SIZE() vec2(textureSize(fellow_snow_tracks, 0))
#define FELLOW_WX_INV_VIEW(m_scene) (m_scene).inv_view_matrix
#define FELLOW_WX_VIEW(m_scene) (m_scene).view_matrix
#ifdef FELLOW_WEATHERING
// Milestone 428 (decision 0586): FellowWeathering3D's layers (FellowCompatibilityWind's array of depth layers, each a
// layer's heightfield), read through the heightfield's nearest sampler object, on the sixteenth unit from the top.
uniform highp sampler2DArray fellow_weathering_layers; // texunit:-1040
#define FELLOW_WX_LAYERS(m_uv, m_layer) textureLod(fellow_weathering_layers, vec3(m_uv, float(m_layer)), 0.0).r
#else
#define FELLOW_WX_NO_WEATHERING
#endif
#include "../../../servers/rendering/renderer_rd/shaders/fellow_weather_surface_inc.glsl"
#endif

#ifdef USE_MULTIVIEW
struct MultiviewData {
	highp mat4 projection_matrix_view[MAX_VIEWS];
	highp mat4 inv_projection_matrix_view[MAX_VIEWS];
	highp vec4 eye_offset[MAX_VIEWS];
};

layout(std140) uniform MultiviewDataBlock { // ubo:9
	MultiviewData data;
}
multiview_data_block;
#endif

uniform highp mat4 world_transform;
uniform highp uint instance_offset;
uniform highp uint layer_mask;
uniform highp uint model_flags;

#define DIRECTIONAL_LIGHT_ENABLED uint(1 << 0)
#define DIRECTIONAL_LIGHT_BAKE_STATIC uint(1 << 1)
#define DIRECTIONAL_LIGHT_BAKE_DYNAMIC uint(1 << 2)

#ifndef MODE_RENDER_DEPTH
#ifdef USE_VERTEX_LIGHTING
in vec3 diffuse_light_interp;
in vec3 specular_light_interp;

#ifdef USE_ADDITIVE_LIGHTING
in vec3 additive_diffuse_light_interp;
in vec3 additive_specular_light_interp;
#endif // USE_ADDITIVE_LIGHTING
#endif // USE_VERTEX_LIGHTING

// Directional light data.
#if !defined(DISABLE_LIGHT_DIRECTIONAL) || (!defined(ADDITIVE_OMNI) && !defined(ADDITIVE_SPOT)) || defined(USE_SUN_SCATTER)

struct DirectionalLightData {
	mediump vec3 direction;
	mediump float energy;
	mediump vec3 color;
	mediump float size;
	lowp uint enabled_bake_mode;
	mediump float shadow_opacity;
	mediump float specular;
	highp uint mask;
};

layout(std140) uniform DirectionalLights { // ubo:8
	DirectionalLightData directional_lights[MAX_DIRECTIONAL_LIGHT_DATA_STRUCTS];
};

#if defined(USE_ADDITIVE_LIGHTING) && (!defined(ADDITIVE_OMNI) && !defined(ADDITIVE_SPOT))
// Directional shadows can be in the base pass or in the additive passes
uniform highp sampler2DShadow directional_shadow_atlas; // texunit:-3
#endif // defined(USE_ADDITIVE_LIGHTING) && (!defined(ADDITIVE_OMNI) && !defined(ADDITIVE_SPOT))

#endif // !DISABLE_LIGHT_DIRECTIONAL || USE_SUN_SCATTER

// Omni, spot, and area light data.
#if !defined(DISABLE_LIGHT_OMNI) || !defined(DISABLE_LIGHT_SPOT) || !defined(DISABLE_LIGHT_AREA) || defined(ADDITIVE_OMNI) || defined(ADDITIVE_SPOT)

struct LightData { // This structure needs to be as packed as possible.
	highp vec3 position;
	highp float inv_radius;

	mediump vec3 direction;
	highp float size;

	mediump vec3 color;
	mediump float attenuation;

	mediump float cone_attenuation;
	mediump float cone_angle;
	mediump float specular_amount;
	mediump float shadow_opacity;

	lowp vec3 pad;
	lowp uint bake_mode;

	mediump vec4 area_width;
	mediump vec4 area_height;
};

#if !defined(DISABLE_LIGHT_OMNI) || defined(ADDITIVE_OMNI)
layout(std140) uniform OmniLightData { // ubo:5
	LightData omni_lights[MAX_LIGHT_DATA_STRUCTS];
};
#if defined(BASE_PASS) && !defined(USE_VERTEX_LIGHTING)
uniform uint omni_light_indices[MAX_FORWARD_LIGHTS];
uniform uint omni_light_count;
#endif // defined(BASE_PASS) && !defined(USE_VERTEX_LIGHTING)
#endif // !defined(DISABLE_LIGHT_OMNI) || defined(ADDITIVE_OMNI)

#if !defined(DISABLE_LIGHT_SPOT) || defined(ADDITIVE_SPOT)
layout(std140) uniform SpotLightData { // ubo:6
	LightData spot_lights[MAX_LIGHT_DATA_STRUCTS];
};
#if defined(BASE_PASS) && !defined(USE_VERTEX_LIGHTING)
uniform uint spot_light_indices[MAX_FORWARD_LIGHTS];
uniform uint spot_light_count;
#endif // defined(BASE_PASS) && !defined(USE_VERTEX_LIGHTING)
#endif // !defined(DISABLE_LIGHT_SPOT) || defined(ADDITIVE_SPOT)

#if !defined(DISABLE_LIGHT_AREA)
layout(std140) uniform AreaLightData { // ubo:7
	LightData area_lights[MAX_LIGHT_DATA_STRUCTS];
};
uniform highp sampler2D ltc_lut1; // texunit:-10
uniform highp sampler2D ltc_lut2; // texunit:-11

#if defined(BASE_PASS) && !defined(USE_VERTEX_LIGHTING)
uniform uint area_light_indices[MAX_FORWARD_LIGHTS];
uniform uint area_light_count;
#endif // defined(BASE_PASS) && !defined(USE_VERTEX_LIGHTING)
#endif // !defined(DISABLE_LIGHT_AREA)

#endif // !defined(DISABLE_LIGHT_OMNI) || !defined(DISABLE_LIGHT_SPOT) || !defined(DISABLE_LIGHT_AREA) || defined(ADDITIVE_OMNI) || defined(ADDITIVE_SPOT)

#if defined(FELLOW_PROJECTORS) && !defined(MODE_RENDER_DEPTH) && !defined(MODE_UNSHADED) && !defined(USE_VERTEX_LIGHTING)
// FellowEngine (milestone 399, decision 0556): omni and spot lights' projectors, which stock does not draw on this
// renderer, from the renderer's projector array (drivers/gles3/effects/fellow_projectors.h) on the sixth unit from the
// top of both stages' range (decision 0547). A light's layer + 1 (0: none) and its +X are in its area_width, a spot light's
// cotangent of its angle in area_height.x. The layers hold the textures as stored (sRGB), decoded after filtering.
#define FELLOW_PROJECTORS_APPLIED
uniform mediump sampler2DArray fellow_projectors; // texunit:-1030

vec3 fellow_projector_decode(vec4 p_texel) {
	vec3 c = p_texel.rgb;
	vec3 lin = mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));
	return lin * p_texel.a;
}

// An omni light's panorama, read by the direction from the light (the RenderingDevice renderers fold it into a dual
// paraboloid in their atlas; the same directions): p_to_light from the fragment to the light, p_dir the light's -Z, all
// in view space. u wraps round the light: its gradients taken across the seam.
vec3 fellow_projector_omni(highp vec3 p_to_light, vec3 p_dir, vec4 p_axes) {
	vec3 z = -p_dir;
	vec3 x = p_axes.xyz;
	vec3 y = cross(z, x);
	highp vec3 n = normalize(vec3(dot(p_to_light, x), dot(p_to_light, y), dot(p_to_light, z)));
	highp vec2 uv = vec2(atan(n.x, n.z) * (0.5 / M_PI), acos(clamp(n.y, -1.0, 1.0)) * (1.0 / M_PI));
	uv.x = fract(uv.x);
	highp vec2 dx = dFdx(uv);
	highp vec2 dy = dFdy(uv);
	dx.x -= round(dx.x);
	dy.x -= round(dy.x);
	return fellow_projector_decode(textureGrad(fellow_projectors, vec3(uv, p_axes.w - 1.0), dx, dy));
}

// A spot light's picture through its frustum (the shadow camera's: u along its +X, v down its +Y), clamped to the picture.
vec3 fellow_projector_spot(highp vec3 p_to_light, vec3 p_dir, vec4 p_axes, float p_cot) {
	highp vec3 d = -p_to_light;
	vec3 x = p_axes.xyz;
	vec3 y = cross(-p_dir, x);
	highp float depth = max(dot(d, p_dir), 1e-4);
	highp vec2 ndc = vec2(dot(d, x), dot(d, y)) * (p_cot / depth);
	highp vec2 uv = vec2(0.5 + 0.5 * ndc.x, 0.5 - 0.5 * ndc.y);
	highp vec2 dx = dFdx(uv);
	highp vec2 dy = dFdy(uv);
	highp float half_texel = 0.5 / float(textureSize(fellow_projectors, 0).x);
	uv = clamp(uv, vec2(half_texel), vec2(1.0 - half_texel));
	return fellow_projector_decode(textureGrad(fellow_projectors, vec3(uv, p_axes.w - 1.0), dx, dy));
}
#endif

#ifdef USE_ADDITIVE_LIGHTING
#ifdef ADDITIVE_OMNI
uniform highp samplerCubeShadow omni_shadow_texture; // texunit:-3
uniform lowp uint omni_light_index;
#endif
#ifdef ADDITIVE_SPOT
uniform highp sampler2DShadow spot_shadow_texture; // texunit:-3
uniform lowp uint spot_light_index;
#endif
#if defined(FELLOW_SOFT_SHADOWS) && !defined(SHADOWS_DISABLED)
// FellowEngine (milestone 422, decision 0580): the light's map read as depths (a sampler object without the comparison)
// for the soft shadows' blocker search, on the fifteenth unit from the top.
#ifdef ADDITIVE_OMNI
uniform highp samplerCube fellow_omni_shadow_depth; // texunit:-1039
#endif
#ifdef ADDITIVE_SPOT
uniform highp sampler2D fellow_spot_shadow_depth; // texunit:-1039
#endif
#endif

#if defined(ADDITIVE_OMNI) || defined(ADDITIVE_SPOT)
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

uniform lowp uint positional_shadow_index;
#else // ADDITIVE_DIRECTIONAL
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
	highp vec4 fellow_filter; // (FellowEngine, milestone 423: Forward+'s filter's width, the splits' blending)
	highp vec4 fellow_bias; // (each split's depth bias, added where the map is read)
};

layout(std140) uniform DirectionalShadows { // ubo:11
	DirectionalShadowData directional_shadows[MAX_DIRECTIONAL_LIGHT_DATA_STRUCTS];
};

uniform lowp uint directional_shadow_index;
#endif // !(defined(ADDITIVE_OMNI) || defined(ADDITIVE_SPOT))

#if !defined(ADDITIVE_OMNI)
float sample_shadow(highp sampler2DShadow shadow, float shadow_pixel_size, vec4 pos) {
	// Use textureProjLod with LOD set to 0.0 over textureProj, as textureProj not working correctly on ANGLE with Metal backend.
	// https://github.com/godotengine/godot/issues/93537
	float avg = textureProjLod(shadow, pos, 0.0);
#ifdef SHADOW_MODE_PCF_13
	pos /= pos.w;
	avg += textureProjLod(shadow, vec4(pos.xy + vec2(shadow_pixel_size * 2.0, 0.0), pos.zw), 0.0);
	avg += textureProjLod(shadow, vec4(pos.xy + vec2(-shadow_pixel_size * 2.0, 0.0), pos.zw), 0.0);
	avg += textureProjLod(shadow, vec4(pos.xy + vec2(0.0, shadow_pixel_size * 2.0), pos.zw), 0.0);
	avg += textureProjLod(shadow, vec4(pos.xy + vec2(0.0, -shadow_pixel_size * 2.0), pos.zw), 0.0);

	// Early bail if distant samples are fully shaded (or none are shaded) to improve performance.
	if (avg <= 0.000001) {
		// None shaded at all.
		return 0.0;
	} else if (avg >= 4.999999) {
		// All fully shaded.
		return 1.0;
	}

	avg += textureProjLod(shadow, vec4(pos.xy + vec2(shadow_pixel_size, 0.0), pos.zw), 0.0);
	avg += textureProjLod(shadow, vec4(pos.xy + vec2(-shadow_pixel_size, 0.0), pos.zw), 0.0);
	avg += textureProjLod(shadow, vec4(pos.xy + vec2(0.0, shadow_pixel_size), pos.zw), 0.0);
	avg += textureProjLod(shadow, vec4(pos.xy + vec2(0.0, -shadow_pixel_size), pos.zw), 0.0);
	avg += textureProjLod(shadow, vec4(pos.xy + vec2(shadow_pixel_size, shadow_pixel_size), pos.zw), 0.0);
	avg += textureProjLod(shadow, vec4(pos.xy + vec2(-shadow_pixel_size, shadow_pixel_size), pos.zw), 0.0);
	avg += textureProjLod(shadow, vec4(pos.xy + vec2(shadow_pixel_size, -shadow_pixel_size), pos.zw), 0.0);
	avg += textureProjLod(shadow, vec4(pos.xy + vec2(-shadow_pixel_size, -shadow_pixel_size), pos.zw), 0.0);
	return avg * (1.0 / 13.0);
#endif

#ifdef SHADOW_MODE_PCF_5
	pos /= pos.w;
	avg += textureProjLod(shadow, vec4(pos.xy + vec2(shadow_pixel_size, 0.0), pos.zw), 0.0);
	avg += textureProjLod(shadow, vec4(pos.xy + vec2(-shadow_pixel_size, 0.0), pos.zw), 0.0);
	avg += textureProjLod(shadow, vec4(pos.xy + vec2(0.0, shadow_pixel_size), pos.zw), 0.0);
	avg += textureProjLod(shadow, vec4(pos.xy + vec2(0.0, -shadow_pixel_size), pos.zw), 0.0);
	return avg * (1.0 / 5.0);

#endif

	return avg;
}
#endif //!defined(ADDITIVE_OMNI)

#if (defined(FELLOW_SOFT_SHADOWS) || defined(FELLOW_SHADOW_FILTER)) && !defined(SHADOWS_DISABLED) && defined(USE_ADDITIVE_LIGHTING)
// FellowEngine (milestone 422, decision 0580): soft shadows from the light's size, as the other renderers draw them
// (scene_forward_lights_inc.glsl): a blocker search over a Vogel disk (FELLOW_PENUMBRA_SAMPLES taps, rotated per pixel),
// the penumbra from the blockers' mean depth, then the same disk as wide as the penumbra through the comparison sampler.
// With FELLOW_RECEIVER_PLANE (Forward+'s decision 0457) a tap is also compared with the receiver's own plane: where no
// tap is nearer the light than both, the blockers found were the receiver itself, and the pixel is lit.
float fellow_quick_hash(vec2 p_pos) {
	const vec3 magic = vec3(0.06711056, 0.00583715, 52.9829189);
	return fract(magic.z * fract(dot(p_pos, magic.xy)));
}

mat2 fellow_disk_rotation() {
	float r = fellow_quick_hash(gl_FragCoord.xy) * 2.0 * M_PI;
	float sr = sin(r);
	float cr = cos(r);
	return mat2(vec2(cr, -sr), vec2(sr, cr));
}

vec2 fellow_vogel_disk_n(int p_i, int p_count) {
	float r = sqrt(float(p_i) + 0.5) / sqrt(float(p_count));
	float theta = float(p_i) * 2.4;
	return vec2(cos(theta), sin(theta)) * r;
}

#ifdef FELLOW_SOFT_SHADOWS
vec2 fellow_vogel_disk(int p_i) {
	return fellow_vogel_disk_n(p_i, FELLOW_PENUMBRA_SAMPLES);
}
#endif

#ifdef FELLOW_SHADOW_FILTER
// FellowEngine (milestone 423, decision 0581): the other renderers' shadow filter (sample_pcf_shadow()): p_samples taps
// of a Vogel disk p_radius wide (in the map's coordinates), rotated per pixel; one tap without samples.
float fellow_pcf_shadow(highp sampler2DShadow p_shadow, highp vec2 p_radius, highp vec4 p_coord, int p_samples) {
	highp vec3 pos = p_coord.xyz / p_coord.w;
	if (p_samples == 0) {
		return textureProjLod(p_shadow, vec4(pos, 1.0), 0.0);
	}
	mat2 disk_rotation = fellow_disk_rotation();
	float avg = 0.0;
	for (int i = 0; i < p_samples; i++) {
		avg += textureProjLod(p_shadow, vec4(pos.xy + p_radius * (disk_rotation * fellow_vogel_disk_n(i, p_samples)), pos.z, 1.0), 0.0);
	}
	return avg / float(p_samples);
}
#endif

#endif

#if defined(FELLOW_SHADOW_FILTER) && !defined(SHADOWS_DISABLED) && !defined(ADDITIVE_OMNI) && !defined(ADDITIVE_SPOT)
// FellowEngine (milestone 423, decision 0581): a directional cascade's sample through the other renderers' filter, as wide
// as the quality's radius times the blur in the atlas's pixels, narrowed for the farther cascades by the splits' ratio
// unless the splits blend (Forward+'s blur_factor).
float fellow_directional_pcf(highp vec4 p_coord, int p_cascade) {
	highp vec4 splits = directional_shadows[directional_shadow_index].shadow_split_offsets;
	float blur_factor = p_cascade == 0 ? 1.0 : splits.x / (p_cascade == 1 ? splits.y : (p_cascade == 2 ? splits.z : splits.w));
	blur_factor = mix(blur_factor, 1.0, directional_shadows[directional_shadow_index].fellow_filter.y);
	highp float radius = directional_shadows[directional_shadow_index].shadow_atlas_pixel_size * directional_shadows[directional_shadow_index].fellow_filter.x * blur_factor;
	return fellow_pcf_shadow(directional_shadow_atlas, vec2(radius), p_coord, FELLOW_DIR_SOFT_SAMPLES);
}
#define FELLOW_DIRECTIONAL_SHADOW(m_coord, m_cascade) fellow_directional_pcf(m_coord, m_cascade)
#else
#define FELLOW_DIRECTIONAL_SHADOW(m_coord, m_cascade) sample_shadow(directional_shadow_atlas, directional_shadows[directional_shadow_index].shadow_atlas_pixel_size, m_coord)
#endif

#if defined(FELLOW_SHADOW_FILTER) && !defined(SHADOWS_DISABLED) && defined(ADDITIVE_OMNI)
// FellowEngine (milestone 423, decision 0581): an omni light's sample through the filter, its disk in the plane across
// the direction to the pixel, as wide as the quality's radius times the blur in the cube map's texels (stock: one tap).
float fellow_omni_pcf(highp vec3 p_local_vert, uint p_light, uint p_shadow) {
	highp float len = length(p_local_vert);
	highp vec3 dir = p_local_vert / max(len, 1e-6);
	highp float depth = 1.0 - len * omni_lights[p_light].inv_radius;
	if (FELLOW_SOFT_SAMPLES == 0) {
		return texture(omni_shadow_texture, vec4(dir, depth));
	}
	highp vec3 v0 = abs(dir.z) < 0.999 ? vec3(0.0, 0.0, 1.0) : vec3(0.0, 1.0, 0.0);
	highp vec3 tangent = normalize(cross(v0, dir));
	highp vec3 bitangent = normalize(cross(tangent, dir));
	// A cube face's texel spans about 2 / its size in the plane at distance 1 from the light (its centre).
	highp float radius = positional_shadows[p_shadow].pad.z * 2.0 * positional_shadows[p_shadow].shadow_atlas_pixel_size;
	mat2 disk_rotation = fellow_disk_rotation();
	float avg = 0.0;
	for (int i = 0; i < FELLOW_SOFT_SAMPLES; i++) {
		vec2 disk = disk_rotation * fellow_vogel_disk_n(i, FELLOW_SOFT_SAMPLES) * radius;
		avg += texture(omni_shadow_texture, vec4(normalize(dir + tangent * disk.x + bitangent * disk.y), depth));
	}
	return avg / float(FELLOW_SOFT_SAMPLES);
}
#endif

#if defined(FELLOW_SOFT_SHADOWS) && !defined(SHADOWS_DISABLED) && defined(ADDITIVE_SPOT)
float fellow_spot_soft_shadow(highp vec4 p_coord, highp vec3 p_vertex, uint p_light, uint p_shadow) {
	highp vec3 splane = p_coord.xyz / p_coord.w;
	highp vec3 light_rel_vec = spot_lights[p_light].position - p_vertex;
	float z_norm = dot(spot_lights[p_light].direction, -light_rel_vec) * spot_lights[p_light].inv_radius;
	highp vec2 shadow_uv = splane.xy;
	mat2 disk_rotation = fellow_disk_rotation();
	float uv_size = positional_shadows[p_shadow].pad.y * z_norm * positional_shadows[p_shadow].pad.z;

	highp vec2 rp_grad = vec2(0.0);
	bool rp_on = false;
#ifdef FELLOW_RECEIVER_PLANE
	{
		highp vec3 vertex_ddx = dFdx(p_vertex);
		highp vec3 vertex_ddy = dFdy(p_vertex);
		highp vec4 sx = positional_shadows[p_shadow].shadow_matrix * vec4(p_vertex + vertex_ddx, 1.0);
		highp vec4 sy = positional_shadows[p_shadow].shadow_matrix * vec4(p_vertex + vertex_ddy, 1.0);
		highp vec4 s0 = positional_shadows[p_shadow].shadow_matrix * vec4(p_vertex, 1.0);
		highp vec3 dx = sx.xyz / sx.w - s0.xyz / s0.w;
		highp vec3 dy = sy.xyz / sy.w - s0.xyz / s0.w;
		highp float det = dx.x * dy.y - dx.y * dy.x;
		if (abs(det) > 1e-14) {
			rp_grad = vec2(dx.z * dy.y - dy.z * dx.y, dy.z * dx.x - dx.z * dy.x) / det;
			rp_on = all(lessThan(abs(rp_grad), vec2(1e6)));
		}
	}
#endif

	float blocker_count = 0.0;
	float blocker_average = 0.0;
	float rp_blockers = 0.0;
	for (int i = 0; i < FELLOW_PENUMBRA_SAMPLES; i++) {
		highp vec2 suv = clamp(shadow_uv + (disk_rotation * fellow_vogel_disk(i)) * uv_size, vec2(0.0), vec2(1.0));
		float d = textureLod(fellow_spot_shadow_depth, suv, 0.0).r;
		float ref = rp_on ? max(splane.z, splane.z + dot(rp_grad, suv - shadow_uv)) : splane.z;
		rp_blockers += d > ref ? 1.0 : 0.0;
		if (d > splane.z) {
			blocker_average += d;
			blocker_count += 1.0;
		}
	}
	if (blocker_count == 0.0 || (rp_on && rp_blockers == 0.0)) {
		return 1.0;
	}
	blocker_average /= blocker_count;
	float penumbra = (-z_norm + blocker_average) / (1.0 - blocker_average);
	uv_size *= penumbra;
	float shadow = 0.0;
	for (int i = 0; i < FELLOW_PENUMBRA_SAMPLES; i++) {
		highp vec2 suv = clamp(shadow_uv + (disk_rotation * fellow_vogel_disk(i)) * uv_size, vec2(0.0), vec2(1.0));
		shadow += textureProjLod(spot_shadow_texture, vec4(suv, splane.z, 1.0), 0.0);
	}
	return shadow / float(FELLOW_PENUMBRA_SAMPLES);
}
#endif

#if defined(FELLOW_SOFT_SHADOWS) && !defined(SHADOWS_DISABLED) && defined(ADDITIVE_OMNI)
float fellow_rp_reference(highp vec3 p_u, highp vec3 p_n, highp float p_nv, highp float p_z, highp float p_eps, highp float p_inv_radius) {
	highp float nu = dot(p_n, p_u);
	if (p_nv == 0.0 || abs(nu) < 1e-5) {
		return p_z;
	}
	highp float t = p_nv / nu;
	return t > 0.0 ? max(p_z, 1.0 - t * p_inv_radius + p_eps) : p_z;
}

float fellow_omni_soft_shadow(highp vec3 p_local_vert, highp vec3 p_vertex, uint p_light, uint p_shadow) {
	highp float inv_radius = omni_lights[p_light].inv_radius;
	highp float shadow_len = length(p_local_vert);
	highp vec3 shadow_dir = p_local_vert / max(shadow_len, 1e-6);
	mat2 disk_rotation = fellow_disk_rotation();
	highp vec3 v0 = abs(shadow_dir.z) < 0.999 ? vec3(0.0, 0.0, 1.0) : vec3(0.0, 1.0, 0.0);
	highp vec3 tangent = normalize(cross(v0, shadow_dir));
	highp vec3 bitangent = normalize(cross(tangent, shadow_dir));
	highp float z_norm = 1.0 - shadow_len * inv_radius;
	tangent *= positional_shadows[p_shadow].pad.y * positional_shadows[p_shadow].pad.z;
	bitangent *= positional_shadows[p_shadow].pad.y * positional_shadows[p_shadow].pad.z;

	highp float rp_nv = 0.0;
	highp vec3 rp_n = vec3(0.0);
	highp float rp_eps = inv_radius * positional_shadows[p_shadow].pad.x;
#ifdef FELLOW_RECEIVER_PLANE
	{
		highp vec3 gn = cross(dFdx(p_vertex), dFdy(p_vertex));
		if (dot(gn, gn) > 1e-24) {
			rp_n = normalize(mat3(positional_shadows[p_shadow].shadow_matrix) * gn);
			rp_nv = dot(rp_n, p_local_vert);
		}
	}
#endif

	float blocker_count = 0.0;
	float blocker_average = 0.0;
	float rp_blockers = 0.0;
	for (int i = 0; i < FELLOW_PENUMBRA_SAMPLES; i++) {
		vec2 disk = disk_rotation * fellow_vogel_disk(i);
		highp vec3 pos = normalize(p_local_vert + tangent * disk.x + bitangent * disk.y);
		float d = textureLod(fellow_omni_shadow_depth, pos, 0.0).r;
		rp_blockers += d > fellow_rp_reference(pos, rp_n, rp_nv, z_norm, rp_eps, inv_radius) ? 1.0 : 0.0;
		if (d > z_norm) {
			blocker_average += d;
			blocker_count += 1.0;
		}
	}
	if (blocker_count == 0.0 || (rp_nv != 0.0 && rp_blockers == 0.0)) {
		return 1.0;
	}
	blocker_average /= blocker_count;
	float penumbra = (-z_norm + blocker_average) / (1.0 - blocker_average);
	tangent *= penumbra;
	bitangent *= penumbra;
	float shadow = 0.0;
	for (int i = 0; i < FELLOW_PENUMBRA_SAMPLES; i++) {
		vec2 disk = disk_rotation * fellow_vogel_disk(i);
		highp vec3 pos = normalize(p_local_vert + tangent * disk.x + bitangent * disk.y);
		shadow += texture(omni_shadow_texture, vec4(pos, z_norm));
	}
	return shadow / float(FELLOW_PENUMBRA_SAMPLES);
}
#endif
#endif // USE_ADDITIVE_LIGHTING

#endif // !MODE_RENDER_DEPTH

#ifndef DISABLE_LIGHTMAP
#ifdef USE_LIGHTMAP
uniform mediump sampler2DArray lightmap_textures; //texunit:-4
uniform lowp sampler2DArray shadowmask_textures; //texunit:-5
uniform lowp uint lightmap_slice;
uniform highp vec4 lightmap_uv_scale;
uniform float lightmap_exposure_normalization;
uniform uint lightmap_shadowmask_mode;

#define SHADOWMASK_MODE_NONE uint(0)
#define SHADOWMASK_MODE_REPLACE uint(1)
#define SHADOWMASK_MODE_OVERLAY uint(2)
#define SHADOWMASK_MODE_ONLY uint(3)

#ifdef LIGHTMAP_BICUBIC_FILTER
uniform highp vec2 lightmap_texture_size;
#endif

#ifdef USE_SH_LIGHTMAP
uniform mediump mat3 lightmap_normal_xform;
#endif // USE_SH_LIGHTMAP
#endif // USE_LIGHTMAP

#ifdef USE_LIGHTMAP_CAPTURE
uniform mediump vec4[9] lightmap_captures;
#endif // USE_LIGHTMAP_CAPTURE
#endif // !DISABLE_LIGHTMAP

#ifdef USE_MULTIVIEW
uniform highp sampler2DArray depth_buffer; // texunit:-7
uniform highp sampler2DArray color_buffer; // texunit:-6
vec3 multiview_uv(vec2 uv) {
	return vec3(uv, ViewIndex);
}
ivec3 multiview_uv(ivec2 uv) {
	return ivec3(uv, int(ViewIndex));
}
#else
uniform highp sampler2D depth_buffer; // texunit:-7
uniform highp sampler2D color_buffer; // texunit:-6
vec2 multiview_uv(vec2 uv) {
	return uv;
}
ivec2 multiview_uv(ivec2 uv) {
	return uv;
}
#endif

uniform mediump float opaque_prepass_threshold;
#endif // !RENDER_MOTION_VECTORS

#if defined(RENDER_MATERIAL)
layout(location = 0) out vec4 albedo_output_buffer;
layout(location = 1) out vec4 normal_output_buffer;
layout(location = 2) out vec4 orm_output_buffer;
layout(location = 3) out vec4 emission_output_buffer;

#else // !RENDER_MATERIAL

#ifndef RENDER_MOTION_VECTORS
// Normal color rendering.
layout(location = 0) out vec4 frag_color;
#ifdef FELLOW_LIGHT_ACCUM
// FellowEngine (milestone 402, decision 0559): the opaque pass's light in linear light, before tone mapping — a base pass's
// whole (alpha 0), each further light's pass its own (alpha 1, added by the blending) — for the renderer to tone map and
// encode once where further lights added theirs (drivers/gles3/effects/fellow_light_accum.h).
layout(location = 1) out vec4 fellow_accum;
#endif
#else
layout(location = 0) out vec4 motion_vectors;
#endif // !RENDER_MOTION_VECTORS

#endif // !RENDER_MATERIAL

#ifdef FELLOW_LINEAR_MATERIALS
// FellowEngine (milestone 421, decision 0579): a source_color texture's texel decoded from sRGB to linear light, exactly,
// as the other renderers' sRGB views return it (the material's code calls it round each sampling of such a texture).
vec4 fellow_srgb_texel(vec4 p_texel) {
	vec3 c = p_texel.rgb;
	return vec4(mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c)), p_texel.a);
}
#endif

/* clang-format off */

#GLOBALS

/* clang-format on */

#ifndef RENDER_MOTION_VECTORS
vec3 F0(float metallic, float specular, vec3 albedo) {
	float dielectric = 0.16 * specular * specular;
	// use albedo * metallic as colored specular reflectance at 0 angle for metallic materials;
	// see https://google.github.io/filament/Filament.md.html
	return mix(vec3(dielectric), albedo, vec3(metallic));
}
#ifndef MODE_RENDER_DEPTH

#ifndef USE_VERTEX_LIGHTING
#if !defined(DISABLE_LIGHT_DIRECTIONAL) || !defined(DISABLE_LIGHT_OMNI) || !defined(DISABLE_LIGHT_SPOT) || !defined(DISABLE_LIGHT_AREA) || defined(USE_ADDITIVE_LIGHTING)

float D_GGX(float cos_theta_m, float alpha) {
	float a = cos_theta_m * alpha;
	float k = alpha / (1.0 - cos_theta_m * cos_theta_m + a * a);
	return k * k * (1.0 / M_PI);
}

// From Earl Hammon, Jr. "PBR Diffuse Lighting for GGX+Smith Microsurfaces" https://www.gdcvault.com/play/1024478/PBR-Diffuse-Lighting-for-GGX
float V_GGX(float NdotL, float NdotV, float alpha) {
	return 0.5 / mix(2.0 * NdotL * NdotV, NdotL + NdotV, alpha);
}

float D_GGX_anisotropic(float cos_theta_m, float alpha_x, float alpha_y, float cos_phi, float sin_phi) {
	float alpha2 = alpha_x * alpha_y;
	highp vec3 v = vec3(alpha_y * cos_phi, alpha_x * sin_phi, alpha2 * cos_theta_m);
	highp float v2 = dot(v, v);
	float w2 = alpha2 / v2;
	float D = alpha2 * w2 * w2 * (1.0 / M_PI);
	return D;
}

float V_GGX_anisotropic(float alpha_x, float alpha_y, float TdotV, float TdotL, float BdotV, float BdotL, float NdotV, float NdotL) {
	float Lambda_V = NdotL * length(vec3(alpha_x * TdotV, alpha_y * BdotV, NdotV));
	float Lambda_L = NdotV * length(vec3(alpha_x * TdotL, alpha_y * BdotL, NdotL));
	return 0.5 / (Lambda_V + Lambda_L);
}

float SchlickFresnel(float u) {
	float m = 1.0 - u;
	float m2 = m * m;
	return m2 * m2 * m; // pow(m,5)
}

float V_Kelemen(float LdotH) {
	// Kelemen 2001, "A Microfacet Based Coupled Specular-Matte BRDF Model with Importance Sampling"
	return 0.25 / (LdotH * LdotH + 1e-4);
}

#ifdef LIGHT_HAIR_USED
// FellowEngine (decision 0607, as the other renderers): a hair fibre's reflection of a light — Marschner's three lobes (R off its surface, TT
// through it, TRT off its far side), as pbrt-v3's far field (d'Eon et al. 2011, Chiang et al. 2016) averaged over the
// fibre's width: the longitudinal terms pbrt's, R's azimuthal term a smooth fibre's (closed form), TT's at the offset that
// sends the light to the eye (Marschner's cubic, Cardano's root), TRT's attenuation at one offset (0.7) times a box
// blurred by a logistic fitted to its spread over the width, the rest (TRRT and beyond) at that offset round the fibre.
// Within 4 % of the reference averaged over directions and hair colours. Radiance per unit of the light's irradiance.
#define FELLOW_HAIR_ETA 1.55

float fellow_hair_I0(float x) {
	float v = 1.0;
	float t = 1.0;
	float x2 = x * x * 0.25;
	for (int i = 1; i < 10; i++) {
		t *= x2 / float(i * i);
		v += t;
	}
	return v;
}

// d'Eon's longitudinal scattering (a von Mises-Fisher lobe of variance v).
float fellow_hair_mp(float cos_i, float cos_o, float sin_i, float sin_o, float v) {
	float a = cos_i * cos_o / v;
	float b = sin_i * sin_o / v;
	if (v <= 0.1) {
		float log_i0 = a > 12.0 ? a + 0.5 * (-log(2.0 * M_PI) + log(1.0 / a) + 1.0 / (8.0 * a)) : log(fellow_hair_I0(a));
		return exp(log_i0 - b - 1.0 / v + 0.6931 + log(1.0 / (2.0 * v)));
	}
	return exp(-b) * fellow_hair_I0(a) / (sinh(1.0 / v) * 2.0 * v);
}

float fellow_hair_fresnel(float cos_i) {
	cos_i = clamp(cos_i, 0.0, 1.0);
	float sin_t = sqrt(max(0.0, 1.0 - cos_i * cos_i)) / FELLOW_HAIR_ETA;
	float cos_t = sqrt(max(0.0, 1.0 - sin_t * sin_t));
	float r_par = (FELLOW_HAIR_ETA * cos_i - cos_t) / (FELLOW_HAIR_ETA * cos_i + cos_t);
	float r_perp = (cos_i - FELLOW_HAIR_ETA * cos_t) / (cos_i + FELLOW_HAIR_ETA * cos_t);
	return 0.5 * (r_par * r_par + r_perp * r_perp);
}

float fellow_hair_cbrt(float x) {
	return sign(x) * pow(abs(x), 1.0 / 3.0);
}

// s the fibre's direction, L towards the light, V towards the eye (unit vectors); colour the hair's (its absorption,
// Chiang's mapping at an azimuthal roughness of 0.3); beta its longitudinal roughness; tilt its cuticle's (radians).
vec3 fellow_hair_scatter(vec3 s, vec3 L, vec3 V, vec3 colour, float beta, float tilt) {
	float sin_i = clamp(dot(L, s), -1.0, 1.0);
	float sin_o = clamp(dot(V, s), -0.999, 0.999);
	float cos_i = sqrt(max(0.0, 1.0 - sin_i * sin_i));
	float cos_o = sqrt(1.0 - sin_o * sin_o);
	vec3 lp = L - s * sin_i;
	vec3 vp = V - s * sin_o;
	float phi = acos(clamp(dot(lp, vp) * inversesqrt(max(dot(lp, lp) * dot(vp, vp), 1e-12)), -1.0, 1.0));
	beta = clamp(beta, 0.05, 1.0);
	float v0 = beta * (0.726 + 0.812 * beta) + 3.7 * pow(beta, 20.0);
	v0 *= v0;
	float s1 = sin(tilt);
	float c1 = cos(tilt);
	float s2 = 2.0 * c1 * s1;
	float c2 = c1 * c1 - s1 * s1;
	float s4 = 2.0 * c2 * s2;
	float c4 = c2 * c2 - s2 * s2;
	float m_r = fellow_hair_mp(cos_i, abs(cos_o * c2 + sin_o * s2), sin_i, sin_o * c2 - cos_o * s2, v0);
	float m_tt = fellow_hair_mp(cos_i, abs(cos_o * c1 - sin_o * s1), sin_i, sin_o * c1 + cos_o * s1, 0.25 * v0);
	float m_trt = fellow_hair_mp(cos_i, abs(cos_o * c4 - sin_o * s4), sin_i, sin_o * c4 + cos_o * s4, 4.0 * v0);
	float m_rest = fellow_hair_mp(cos_i, cos_o, sin_i, sin_o, 4.0 * v0);
	vec3 la = log(clamp(colour, vec3(1e-3), vec3(1.0))) / 5.8884;
	vec3 sigma = la * la;
	float sin_t = sin_o / FELLOW_HAIR_ETA;
	float cos_t = sqrt(1.0 - sin_t * sin_t);
	float eta_p = sqrt(FELLOW_HAIR_ETA * FELLOW_HAIR_ETA - sin_o * sin_o) / cos_o;
	// R: a smooth fibre's.
	float ch = cos(0.5 * phi);
	float n_r = 0.25 * ch * fellow_hair_fresnel(cos_o * ch);
	// TT: at the offset whose refracted light leaves towards phi.
	float c = asin(1.0 / eta_p);
	float a = 6.0 * c / M_PI - 2.0;
	float b = 8.0 * c / (M_PI * M_PI * M_PI);
	float p = -a / b;
	float q = (phi - M_PI) / b;
	float d = sqrt(q * q * 0.25 + p * p * p / 27.0);
	float g = fellow_hair_cbrt(-0.5 * q + d) + fellow_hair_cbrt(-0.5 * q - d);
	vec3 n_tt = vec3(0.0);
	if (abs(g) < 0.5 * M_PI) {
		float h = sin(g);
		float cg = max(cos(g), 1e-4);
		float sg_t = h / eta_p;
		float cg_t = sqrt(1.0 - sg_t * sg_t);
		float f = fellow_hair_fresnel(cos_o * cg);
		float dphi = abs(2.0 / (eta_p * cg_t) - 2.0 / cg);
		n_tt = (1.0 - f) * (1.0 - f) * exp(-sigma * (2.0 * cg_t / cos_t)) / (2.0 * dphi);
	}
	// TRT: its spread over the width a box blurred by a logistic (fitted, by asin(1 / eta')).
	float bw = abs(((9.63378 * c - 16.89165) * c + 11.59704) * c - 2.78145) + 0.01;
	float bs = max(((6.80659 * c - 8.162) * c + 2.19087) * c + 0.26483, 0.02);
	float d_trt = 0.0;
	for (int k = -1; k <= 0; k++) {
		float x = phi + 2.0 * M_PI * float(k);
		d_trt += 1.0 / (1.0 + exp(-(x + bw) / bs)) - 1.0 / (1.0 + exp(-(x - bw) / bs));
	}
	d_trt /= 2.0 * bw;
	float sg_t = 0.7 / eta_p;
	float cg_t = sqrt(1.0 - sg_t * sg_t);
	float f = fellow_hair_fresnel(cos_o * 0.71414);
	vec3 t = exp(-sigma * (2.0 * cg_t / cos_t));
	vec3 a_trt = (1.0 - f) * (1.0 - f) * f * t * t;
	vec3 a_rest = a_trt * f * t / (1.0 - t * f);
	return vec3(m_r * n_r) + m_tt * n_tt + m_trt * a_trt * d_trt + m_rest * a_rest / (2.0 * M_PI);
}
#endif // LIGHT_HAIR_USED

void light_compute(vec3 N, vec3 L, vec3 V, float A, vec3 light_color, bool is_directional, float attenuation, vec3 f0, float roughness, float metallic, float specular_amount, vec3 albedo, inout float alpha, vec2 screen_uv,
#ifdef LIGHT_BACKLIGHT_USED
		vec3 backlight,
#endif
#ifdef LIGHT_RIM_USED
		float rim, float rim_tint,
#endif
#ifdef LIGHT_CLEARCOAT_USED
		float clearcoat, float clearcoat_roughness, vec3 vertex_normal,
#endif
#ifdef LIGHT_ANISOTROPY_USED
		vec3 B, vec3 T, float anisotropy,
#endif
		inout vec3 diffuse_light, inout vec3 specular_light) {

#if defined(LIGHT_CODE_USED)
	// light is written by the light shader

	highp mat4 model_matrix = world_transform;
	mat4 projection_matrix = scene_data_block.data.projection_matrix;
	mat4 inv_projection_matrix = scene_data_block.data.inv_projection_matrix;

	vec3 normal = N;
	vec3 light = L;
	vec3 view = V;
	bool is_area = false;
	float area_diffuse = 1.0;
	float area_specular = 1.0;
	vec3 area_diffuse_tex_color = vec3(1.0);
	vec3 area_specular_tex_color = vec3(1.0);

	/* clang-format off */

#CODE : LIGHT

	/* clang-format on */

#else
	float NdotL = min(A + dot(N, L), 1.0);
	float cNdotL = max(NdotL, 0.0); // clamped NdotL
	float NdotV = dot(N, V);
	float cNdotV = max(NdotV, 1e-4);

	float cc_attenuation = 1.0;

#if defined(DIFFUSE_BURLEY) || defined(SPECULAR_SCHLICK_GGX) || defined(LIGHT_CLEARCOAT_USED)
	vec3 H = normalize(V + L);
#endif

#if defined(SPECULAR_SCHLICK_GGX)
	float cNdotH = clamp(A + dot(N, H), 0.0, 1.0);
#endif

#if defined(DIFFUSE_BURLEY) || defined(SPECULAR_SCHLICK_GGX) || defined(LIGHT_CLEARCOAT_USED)
	float cLdotH = clamp(A + dot(L, H), 0.0, 1.0);
#endif

#if defined(LIGHT_CLEARCOAT_USED)
	// Clearcoat ignores normal_map, use vertex normal instead
	float ccNdotL = clamp(A + dot(vertex_normal, L), 0.0, 1.0);
	float ccNdotH = clamp(A + dot(vertex_normal, H), 0.0, 1.0);
	float cLdotH5 = SchlickFresnel(cLdotH);

	float Dr = D_GGX(ccNdotH, mix(0.001, 0.1, clearcoat_roughness));
	float Gr = V_Kelemen(cLdotH);
	float Fr = mix(0.04, 1.0, cLdotH5) * clearcoat;
	cc_attenuation = 1.0 - Fr;
	float clearcoat_specular_brdf_NL = Dr * Gr * Fr * ccNdotL;

	specular_light += clearcoat_specular_brdf_NL * light_color * attenuation * specular_amount;
#endif // LIGHT_CLEARCOAT_USED

	if (metallic < 1.0) {
		float diffuse_brdf_NL; // BRDF times N.L for calculating diffuse radiance

#if defined(DIFFUSE_LAMBERT_WRAP)
		// Energy conserving lambert wrap shader.
		// https://web.archive.org/web/20210228210901/http://blog.stevemcauley.com/2011/12/03/energy-conserving-wrapped-diffuse/
		diffuse_brdf_NL = max(0.0, (NdotL + roughness) / ((1.0 + roughness) * (1.0 + roughness))) * (1.0 / M_PI);
#elif defined(DIFFUSE_TOON)
		diffuse_brdf_NL = smoothstep(-roughness, max(roughness, 0.01), NdotL) * (1.0 / M_PI);
#elif defined(DIFFUSE_BURLEY)
		{
			float FD90_minus_1 = 2.0 * cLdotH * cLdotH * roughness - 0.5;
			float FdV = 1.0 + FD90_minus_1 * SchlickFresnel(cNdotV);
			float FdL = 1.0 + FD90_minus_1 * SchlickFresnel(cNdotL);
			diffuse_brdf_NL = (1.0 / M_PI) * FdV * FdL * cNdotL;
		}
#else
		// Lambert
		diffuse_brdf_NL = cNdotL * (1.0 / M_PI);
#endif

		diffuse_light += light_color * diffuse_brdf_NL * attenuation * cc_attenuation;

#if defined(LIGHT_BACKLIGHT_USED)
		diffuse_light += light_color * (vec3(1.0 / M_PI) - diffuse_brdf_NL) * backlight * attenuation * cc_attenuation;
#endif

#if defined(LIGHT_RIM_USED)
		// Epsilon min to prevent pow(0, 0) singularity which results in undefined behavior.
		float rim_light = pow(max(1e-4, 1.0 - cNdotV), max(0.0, (1.0 - roughness) * 16.0));
		diffuse_light += rim_light * rim * mix(vec3(1.0), albedo, rim_tint) * light_color;
#endif
	}

#ifdef LIGHT_HAIR_USED
	vec3 fellow_hair_specular0 = specular_light;
#endif
	if (roughness > 0.0) { // FIXME: roughness == 0 should not disable specular light entirely

		// D

#if defined(SPECULAR_TOON)

		vec3 R = normalize(-reflect(L, N));
		float RdotV = dot(R, V);
		float mid = 1.0 - roughness;
		mid *= mid;
		float intensity = smoothstep(mid - roughness * 0.5, mid + roughness * 0.5, RdotV) * mid;
		diffuse_light += light_color * intensity * attenuation * specular_amount; // write to diffuse_light, as in toon shading you generally want no reflection

#elif defined(SPECULAR_DISABLED)
		// none..

#elif defined(SPECULAR_SCHLICK_GGX)
		// shlick+ggx as default
		float alpha_ggx = roughness * roughness;
#if defined(LIGHT_ANISOTROPY_USED)
		float aspect = sqrt(1.0 - anisotropy * 0.9);
		float ax = alpha_ggx / aspect;
		float ay = alpha_ggx * aspect;
		float XdotH = dot(T, H);
		float YdotH = dot(B, H);
		float D = D_GGX_anisotropic(cNdotH, ax, ay, XdotH, YdotH);
		float G = V_GGX_anisotropic(ax, ay, dot(T, V), dot(T, L), dot(B, V), dot(B, L), cNdotV, cNdotL);
#else
		float D = D_GGX(cNdotH, alpha_ggx);
		float G = V_GGX(cNdotL, cNdotV, alpha_ggx);
#ifdef LIGHT_DUAL_SPECULAR_USED
		// FellowEngine (decision 0604): skin's two specular lobes, as on the other renderers.
		float fellow_r0 = min(roughness * fellow_dual_specular.x, 1.0);
		float fellow_r1 = min(roughness * fellow_dual_specular.y, 1.0);
		D = mix(D_GGX(cNdotH, fellow_r1 * fellow_r1), D_GGX(cNdotH, fellow_r0 * fellow_r0), clamp(fellow_dual_specular.z, 0.0, 1.0));
#endif
#endif // LIGHT_ANISOTROPY_USED
	   // F
#if !defined(LIGHT_CLEARCOAT_USED)
		float cLdotH5 = SchlickFresnel(cLdotH);
#endif
		// Calculate Fresnel using cheap approximate specular occlusion term from Filament:
		// https://google.github.io/filament/Filament.html#lighting/occlusion/specularocclusion
		float f90 = clamp(50.0 * f0.g, 0.0, 1.0);
		vec3 F = f0 + (f90 - f0) * cLdotH5;

		vec3 specular_brdf_NL = cNdotL * D * F * G;
#ifdef FELLOW_MULTISCATTER
		specular_brdf_NL *= fellow_energy_compensation; // (milestone 407, as the other renderers)
#endif

		specular_light += specular_brdf_NL * light_color * attenuation * cc_attenuation * specular_amount;
#endif
	}

#if defined(LIGHT_HAIR_USED) && !defined(SPECULAR_DISABLED) && !defined(SPECULAR_TOON)
	{
		// FellowEngine (decision 0607): the light the hair's fibres reflect, in place of the GGX lobe at HAIR 1 (as the
		// other renderers).
		float fellow_h = max(fellow_hair, 0.0);
		vec3 fellow_fibres = fellow_hair_scatter(normalize(B), L, V, albedo, roughness, fellow_hair_tilt) * fellow_h;
		specular_light = fellow_hair_specular0 + (specular_light - fellow_hair_specular0) * (1.0 - min(fellow_h, 1.0)) + fellow_fibres * light_color * attenuation * cc_attenuation * specular_amount;
	}
#endif

#ifdef USE_SHADOW_TO_OPACITY
	alpha = min(alpha, clamp(1.0 - attenuation, 0.0, 1.0));
#endif

#endif // LIGHT_CODE_USED
}

float get_omni_spot_attenuation(float distance, float inv_range, float decay) {
	float nd = distance * inv_range;
	nd *= nd;
	nd *= nd; // nd^4
	nd = max(1.0 - nd, 0.0);
	nd *= nd; // nd^2
	return nd * pow(max(distance, 0.0001), -decay);
}

#if !defined(DISABLE_LIGHT_OMNI) || defined(ADDITIVE_OMNI)
void light_process_omni(uint idx, vec3 vertex, vec3 eye_vec, vec3 normal, vec3 f0, float roughness, float metallic, float shadow, vec3 albedo, inout float alpha, vec2 screen_uv,
#ifdef LIGHT_BACKLIGHT_USED
		vec3 backlight,
#endif
#ifdef LIGHT_RIM_USED
		float rim, float rim_tint,
#endif
#ifdef LIGHT_CLEARCOAT_USED
		float clearcoat, float clearcoat_roughness, vec3 vertex_normal,
#endif
#ifdef LIGHT_ANISOTROPY_USED
		vec3 binormal, vec3 tangent, float anisotropy,
#endif
		inout vec3 diffuse_light, inout vec3 specular_light) {
	vec3 light_rel_vec = omni_lights[idx].position - vertex;
	float light_length = length(light_rel_vec);
	float omni_attenuation = get_omni_spot_attenuation(light_length, omni_lights[idx].inv_radius, omni_lights[idx].attenuation);
	vec3 color = omni_lights[idx].color;
	float size_A = 0.0;

	if (omni_lights[idx].size > 0.0) {
		float t = omni_lights[idx].size / max(0.001, light_length);
		size_A = max(0.0, 1.0 - 1.0 / sqrt(1.0 + t * t));
	}
#ifdef FELLOW_PROJECTORS_APPLIED
	if (omni_lights[idx].area_width.w > 0.5) {
		color *= fellow_projector_omni(light_rel_vec, omni_lights[idx].direction, omni_lights[idx].area_width);
	}
#endif

	omni_attenuation *= shadow;

	light_compute(normal, normalize(light_rel_vec), eye_vec, size_A, color, false, omni_attenuation, f0, roughness, metallic, omni_lights[idx].specular_amount, albedo, alpha, screen_uv,
#ifdef LIGHT_BACKLIGHT_USED
			backlight,
#endif
#ifdef LIGHT_RIM_USED
			rim * omni_attenuation, rim_tint,
#endif
#ifdef LIGHT_CLEARCOAT_USED
			clearcoat, clearcoat_roughness, vertex_normal,
#endif
#ifdef LIGHT_ANISOTROPY_USED
			binormal, tangent, anisotropy,
#endif
			diffuse_light,
			specular_light);
}
#endif // !DISABLE_LIGHT_OMNI

#if !defined(DISABLE_LIGHT_AREA)

#if defined(FELLOW_AREA_TEXTURES) && !defined(MODE_RENDER_DEPTH) && !defined(MODE_UNSHADED) && !defined(USE_VERTEX_LIGHTING)
// FellowEngine (milestone 400, decision 0557): area lights' textures, which stock does not draw on this renderer, from the
// renderer's array of them with blurred mip levels (drivers/gles3/effects/fellow_projectors.h) on the seventh unit from the
// top of both stages' range (decision 0547). A light's layer + 1 (0: none) and its highest mip level, set before each
// evaluation; the evaluation's texture colour (area_lights_inc.glsl, as the RenderingDevice renderers' ltc_evaluate()).
#define FELLOW_AREA_TEXTURES_APPLIED
uniform mediump sampler2DArray fellow_area_textures; // texunit:-1031
vec2 fellow_area_texture = vec2(0.0);
vec3 fellow_area_tex_color = vec3(1.0);
#endif

#include "area_lights_inc.glsl"

// implementation of area lights with Linearly Transformed Cosines (LTC): https://eheitzresearch.wordpress.com/415-2/
void light_process_area(uint idx, vec3 vertex, vec3 eye_vec, vec3 normal, vec3 f0, float roughness, float metallic, float shadow, vec3 albedo, inout float alpha, vec2 screen_uv,
#ifdef LIGHT_BACKLIGHT_USED
		vec3 backlight,
#endif
#ifdef LIGHT_RIM_USED
		float rim, float rim_tint,
#endif
#ifdef LIGHT_CLEARCOAT_USED
		float clearcoat, float clearcoat_roughness, vec3 vertex_normal,
#endif
#ifdef LIGHT_ANISOTROPY_USED
		vec3 binormal, vec3 tangent, float anisotropy,
#endif
		inout vec3 diffuse_light, inout vec3 specular_light) {
	float EPSILON = 1e-7f;
	vec3 area_width = area_lights[idx].area_width.xyz;
	vec3 area_height = area_lights[idx].area_height.xyz;
	vec3 area_direction = area_lights[idx].direction;

	if (dot(area_width, area_width) < EPSILON || dot(area_height, area_height) < EPSILON) { // area is 0
		return;
	}
	if (dot(area_direction, vertex - area_lights[idx].position) <= 0.0) {
		return; // vertex is behind light
	}

	float a_len = length(area_width);
	float b_len = length(area_height);
	float a_half_len = a_len / 2.0;
	float b_half_len = b_len / 2.0;
	vec3 light_center = area_lights[idx].position;
	vec3 light_to_vert = vertex - light_center;
	vec3 pos_local_to_light = vec3(dot(light_to_vert, normalize(area_width)), dot(light_to_vert, normalize(area_height)), dot(light_to_vert, -area_direction));

	vec3 closest_point_local_to_light = vec3(clamp(pos_local_to_light.x, -a_half_len, a_half_len), clamp(pos_local_to_light.y, -b_half_len, b_half_len), 0);
	float dist = length(closest_point_local_to_light - pos_local_to_light);

	vec3 points[4];
	vec3 h_area_width = area_width / 2.0;
	vec3 h_area_height = area_height / 2.0;
	points[0] = area_lights[idx].position - h_area_width - h_area_height - vertex;
	points[1] = area_lights[idx].position + h_area_width - h_area_height - vertex;
	points[2] = area_lights[idx].position + h_area_width + h_area_height - vertex;
	points[3] = area_lights[idx].position - h_area_width + h_area_height - vertex;

	float ltc_diffuse = 0.0;
	float ltc_specular = 0.0;
	vec2 ltc_fresnel = vec2(0.0);
#ifdef FELLOW_AREA_TEXTURES_APPLIED
	fellow_area_texture = vec2(area_lights[idx].area_width.w, area_lights[idx].area_height.w);
#endif
	ltc_evaluate(normal, eye_vec, mat3(1), points, ltc_diffuse);
#ifdef FELLOW_AREA_TEXTURES_APPLIED
	vec3 fellow_diffuse_tex_color = fellow_area_tex_color;
#else
	vec3 fellow_diffuse_tex_color = vec3(1.0);
#endif
	ltc_evaluate_specular(normal, eye_vec, roughness, points, ltc_lut1, ltc_lut2, ltc_specular, ltc_fresnel);
#ifdef FELLOW_AREA_TEXTURES_APPLIED
	vec3 fellow_specular_tex_color = fellow_area_tex_color;
#else
	vec3 fellow_specular_tex_color = vec3(1.0);
#endif

	float f90 = clamp(dot(f0, vec3(50.0 * 0.33)), metallic, 1.0);
	vec3 fresnel_color = f0 * max(ltc_fresnel.x, 0.0) + (f90 - f0) * max(ltc_fresnel.y, 0.0);

	float light_length = max(0.0, dist);
	float light_attenuation_raw = get_omni_spot_attenuation(light_length, area_lights[idx].inv_radius, area_lights[idx].attenuation);
	float light_attenuation_ltc = light_attenuation_raw * light_length * light_length; // solid angle already decreases by inverse square, so attenuation power is 2.0 by default -> subtract 2.0

	vec3 light_color = area_lights[idx].color;
	light_attenuation_ltc = light_attenuation_ltc * shadow;
	float light_attenuation = light_attenuation_raw * shadow;
	float specular_amount = area_lights[idx].specular_amount;

#if defined(LIGHT_CODE_USED) && defined(AREA_LIGHT_CODE_USED)
	// light is written by the light shader

	highp mat4 model_matrix = world_transform;
	mat4 projection_matrix = scene_data_block.data.projection_matrix;
	mat4 inv_projection_matrix = scene_data_block.data.inv_projection_matrix;

	vec3 light = (light_center - vertex) / light_length;
	vec3 view = eye_vec;

	bool is_area = true;
	vec3 area_diffuse = vec3(ltc_diffuse) * fellow_diffuse_tex_color;
	vec3 area_specular = ltc_specular * fresnel_color * fellow_specular_tex_color;
	float attenuation = light_attenuation_ltc;

	/* clang-format off */

#CODE : LIGHT

	/* clang-format on */

#else
	float area = a_len * b_len;
	float cc_attenuation = 1.0;

#if defined(LIGHT_BACKLIGHT_USED) || defined(LIGHT_RIM_USED) || defined(DIFFUSE_TOON) || defined(SPECULAR_TOON)
	float solid_angle = quad_solid_angle(points);
#endif

#if defined(LIGHT_CLEARCOAT_USED)
	float cc_specular_ltc = 0.0;
	vec2 cc_fresnel = vec2(0.0);
	ltc_evaluate_specular(vertex_normal, eye_vec, sqrt(mix(0.001, 0.1, float(clearcoat_roughness))), points, ltc_lut1, ltc_lut2, cc_specular_ltc, cc_fresnel);
#ifdef FELLOW_AREA_TEXTURES_APPLIED
	vec3 fellow_cc_tex_color = fellow_area_tex_color;
#else
	vec3 fellow_cc_tex_color = vec3(1.0);
#endif
	float Fr = (0.04 * max(cc_fresnel.x, 0.0) + (1.0 - 0.04) * max(cc_fresnel.y, 0.0)) * clearcoat;
	cc_attenuation = 1.0 - Fr;
	specular_light += cc_specular_ltc * fellow_cc_tex_color * Fr * light_color * light_attenuation_ltc * specular_amount;
#endif // LIGHT_CLEARCOAT_USED

	if (metallic < 1.0) {
#if defined(DIFFUSE_TOON)
		float backface_ltc_diffuse = 0.0;
		ltc_evaluate(vec3(-normal), vec3(eye_vec), mat3(1), points, backface_ltc_diffuse);
		float NdotL = (ltc_diffuse - backface_ltc_diffuse) / (max(solid_angle, 0.001) / M_PI);
		float diffuse_brdf_NL = smoothstep(-roughness, max(roughness, 0.01), NdotL) * (1.0 / M_PI);
		diffuse_light += diffuse_brdf_NL * light_color * area * light_attenuation * cc_attenuation;
#else
		diffuse_light += ltc_diffuse * fellow_diffuse_tex_color * light_color * light_attenuation_ltc * cc_attenuation;
#endif // DIFFUSE_TOON

#if defined(LIGHT_BACKLIGHT_USED)
		diffuse_light += light_color * max((solid_angle / M_PI) - ltc_diffuse, 0.0) * backlight * light_attenuation_ltc;
#endif
	}

#if defined(LIGHT_RIM_USED) // same as for point lights
	float cNdotV = max(dot(normal, eye_vec), 1e-4);
	float rim_light = pow(max(1e-4, 1.0 - cNdotV), max(0.0, (1.0 - roughness) * 16.0));
	diffuse_light += rim_light * rim * mix(vec3(1.0), albedo, rim_tint) * light_color * solid_angle * light_attenuation_ltc;
#endif

#if defined(SPECULAR_TOON)
	// If ltc_specular turns out to be not similar enough to RdotV, since its based on GGX, toon shading would need its own lookup-table.
	float mid = 1.0 - roughness;
	mid *= mid;

	float RdotV = ltc_specular / (max(solid_angle, 0.001) / (M_PI));
	float intensity = smoothstep(mid - roughness * 0.5, mid + roughness * 0.5, RdotV) * mid; // should we use specular tex color here?? or diffuse? or white?
	diffuse_light += intensity * fellow_specular_tex_color * light_color * area * light_attenuation * specular_amount; // write to diffuse_light, as in toon shading you generally want no reflection
#elif defined(SPECULAR_DISABLED)
	// do nothing
#else
	vec3 spec = ltc_specular * fellow_specular_tex_color * light_color * fresnel_color;
	specular_light += spec * specular_amount * light_attenuation_ltc * cc_attenuation;
#endif // SPECULAR_TOON
#endif // LIGHT_CODE_USED
}
#endif // !DISABLE_LIGHT_AREA

#if !defined(DISABLE_LIGHT_SPOT) || defined(ADDITIVE_SPOT)
void light_process_spot(uint idx, vec3 vertex, vec3 eye_vec, vec3 normal, vec3 f0, float roughness, float metallic, float shadow, vec3 albedo, inout float alpha, vec2 screen_uv,
#ifdef LIGHT_BACKLIGHT_USED
		vec3 backlight,
#endif
#ifdef LIGHT_RIM_USED
		float rim, float rim_tint,
#endif
#ifdef LIGHT_CLEARCOAT_USED
		float clearcoat, float clearcoat_roughness, vec3 vertex_normal,
#endif
#ifdef LIGHT_ANISOTROPY_USED
		vec3 binormal, vec3 tangent, float anisotropy,
#endif
		inout vec3 diffuse_light,
		inout vec3 specular_light) {

	vec3 light_rel_vec = spot_lights[idx].position - vertex;
	float light_length = length(light_rel_vec);
	float spot_attenuation = get_omni_spot_attenuation(light_length, spot_lights[idx].inv_radius, spot_lights[idx].attenuation);
	vec3 spot_dir = spot_lights[idx].direction;
	float scos = max(dot(-normalize(light_rel_vec), spot_dir), spot_lights[idx].cone_angle);
	float spot_rim = max(0.0001, (1.0 - scos) / (1.0 - spot_lights[idx].cone_angle));

	mediump float cone_attenuation = spot_lights[idx].cone_attenuation;
	spot_attenuation *= 1.0 - pow(spot_rim, cone_attenuation);

	vec3 color = spot_lights[idx].color;

	float size_A = 0.0;

	if (spot_lights[idx].size > 0.0) {
		float t = spot_lights[idx].size / max(0.001, light_length);
		size_A = max(0.0, 1.0 - 1.0 / sqrt(1.0 + t * t));
	}
#ifdef FELLOW_PROJECTORS_APPLIED
	if (spot_lights[idx].area_width.w > 0.5) {
		color *= fellow_projector_spot(light_rel_vec, spot_lights[idx].direction, spot_lights[idx].area_width, spot_lights[idx].area_height.x);
	}
#endif

	spot_attenuation *= shadow;

	light_compute(normal, normalize(light_rel_vec), eye_vec, size_A, color, false, spot_attenuation, f0, roughness, metallic, spot_lights[idx].specular_amount, albedo, alpha, screen_uv,
#ifdef LIGHT_BACKLIGHT_USED
			backlight,
#endif
#ifdef LIGHT_RIM_USED
			rim * spot_attenuation, rim_tint,
#endif
#ifdef LIGHT_CLEARCOAT_USED
			clearcoat, clearcoat_roughness, vertex_normal,
#endif
#ifdef LIGHT_ANISOTROPY_USED
			binormal, tangent, anisotropy,
#endif
			diffuse_light, specular_light);
}
#endif // !defined(DISABLE_LIGHT_SPOT) || defined(ADDITIVE_SPOT)

#if defined(FELLOW_LIGHT_GRID) && defined(BASE_PASS) && !defined(DISABLE_LIGHT_OMNI) && !defined(DISABLE_LIGHT_SPOT)
// FellowEngine (milestone 414, decision 0571): the light grid (lights/compatibility_light_grid). The view's omni and spot
// lights without a shadow this frame, every one (stock's blocks hold 32 of each kind, an object's list 8), as LightData in
// a float texture (seven texels a light, a light a row, sorted by depth; area_height.w 1 for a spot light) on the twelfth
// unit from the top of both stages' range (decision 0547); a grid of the screen's tiles in an unsigned texture on the
// thirteenth, each tile a mask of the lights reaching it (their bits by their index), with a last row of depth bins, each
// the first and last light reaching it (16 bits each). Each light evaluated as light_process_omni() and
// light_process_spot() evaluate a light of the blocks.
#define FELLOW_LIGHT_GRID_APPLIED
uniform highp sampler2D fellow_grid_lights; // texunit:-1036
uniform highp usampler2D fellow_grid; // texunit:-1037

LightData fellow_grid_light(highp int p_index) {
	highp vec4 t0 = texelFetch(fellow_grid_lights, ivec2(0, p_index), 0);
	highp vec4 t1 = texelFetch(fellow_grid_lights, ivec2(1, p_index), 0);
	highp vec4 t2 = texelFetch(fellow_grid_lights, ivec2(2, p_index), 0);
	highp vec4 t3 = texelFetch(fellow_grid_lights, ivec2(3, p_index), 0);
	highp vec4 t5 = texelFetch(fellow_grid_lights, ivec2(5, p_index), 0);
	highp vec4 t6 = texelFetch(fellow_grid_lights, ivec2(6, p_index), 0);
	LightData light;
	light.position = t0.xyz;
	light.inv_radius = t0.w;
	light.direction = t1.xyz;
	light.size = t1.w;
	light.color = t2.xyz;
	light.attenuation = t2.w;
	light.cone_attenuation = t3.x;
	light.cone_angle = t3.y;
	light.specular_amount = t3.z;
	light.shadow_opacity = t3.w;
	light.pad = vec3(0.0);
	light.bake_mode = 0u;
	light.area_width = t5;
	light.area_height = t6;
	return light;
}

// light_process_omni() and light_process_spot() with the light's data given (their shadow 1.0, as in the base pass).
void fellow_grid_omni(LightData p_light, vec3 vertex, vec3 eye_vec, vec3 normal, vec3 f0, float roughness, float metallic, vec3 albedo, inout float alpha, vec2 screen_uv,
#ifdef LIGHT_BACKLIGHT_USED
		vec3 backlight,
#endif
#ifdef LIGHT_RIM_USED
		float rim, float rim_tint,
#endif
#ifdef LIGHT_CLEARCOAT_USED
		float clearcoat, float clearcoat_roughness, vec3 vertex_normal,
#endif
#ifdef LIGHT_ANISOTROPY_USED
		vec3 binormal, vec3 tangent, float anisotropy,
#endif
		inout vec3 diffuse_light, inout vec3 specular_light) {
	vec3 light_rel_vec = p_light.position - vertex;
	float light_length = length(light_rel_vec);
	float omni_attenuation = get_omni_spot_attenuation(light_length, p_light.inv_radius, p_light.attenuation);
	vec3 color = p_light.color;
	float size_A = 0.0;

	if (p_light.size > 0.0) {
		float t = p_light.size / max(0.001, light_length);
		size_A = max(0.0, 1.0 - 1.0 / sqrt(1.0 + t * t));
	}
#ifdef FELLOW_PROJECTORS_APPLIED
	if (p_light.area_width.w > 0.5) {
		color *= fellow_projector_omni(light_rel_vec, p_light.direction, p_light.area_width);
	}
#endif

	light_compute(normal, normalize(light_rel_vec), eye_vec, size_A, color, false, omni_attenuation, f0, roughness, metallic, p_light.specular_amount, albedo, alpha, screen_uv,
#ifdef LIGHT_BACKLIGHT_USED
			backlight,
#endif
#ifdef LIGHT_RIM_USED
			rim * omni_attenuation, rim_tint,
#endif
#ifdef LIGHT_CLEARCOAT_USED
			clearcoat, clearcoat_roughness, vertex_normal,
#endif
#ifdef LIGHT_ANISOTROPY_USED
			binormal, tangent, anisotropy,
#endif
			diffuse_light,
			specular_light);
}

void fellow_grid_spot(LightData p_light, vec3 vertex, vec3 eye_vec, vec3 normal, vec3 f0, float roughness, float metallic, vec3 albedo, inout float alpha, vec2 screen_uv,
#ifdef LIGHT_BACKLIGHT_USED
		vec3 backlight,
#endif
#ifdef LIGHT_RIM_USED
		float rim, float rim_tint,
#endif
#ifdef LIGHT_CLEARCOAT_USED
		float clearcoat, float clearcoat_roughness, vec3 vertex_normal,
#endif
#ifdef LIGHT_ANISOTROPY_USED
		vec3 binormal, vec3 tangent, float anisotropy,
#endif
		inout vec3 diffuse_light,
		inout vec3 specular_light) {
	vec3 light_rel_vec = p_light.position - vertex;
	float light_length = length(light_rel_vec);
	float spot_attenuation = get_omni_spot_attenuation(light_length, p_light.inv_radius, p_light.attenuation);
	vec3 spot_dir = p_light.direction;
	float scos = max(dot(-normalize(light_rel_vec), spot_dir), p_light.cone_angle);
	float spot_rim = max(0.0001, (1.0 - scos) / (1.0 - p_light.cone_angle));

	mediump float cone_attenuation = p_light.cone_attenuation;
	spot_attenuation *= 1.0 - pow(spot_rim, cone_attenuation);

	vec3 color = p_light.color;

	float size_A = 0.0;

	if (p_light.size > 0.0) {
		float t = p_light.size / max(0.001, light_length);
		size_A = max(0.0, 1.0 - 1.0 / sqrt(1.0 + t * t));
	}
#ifdef FELLOW_PROJECTORS_APPLIED
	if (p_light.area_width.w > 0.5) {
		color *= fellow_projector_spot(light_rel_vec, p_light.direction, p_light.area_width, p_light.area_height.x);
	}
#endif

	light_compute(normal, normalize(light_rel_vec), eye_vec, size_A, color, false, spot_attenuation, f0, roughness, metallic, p_light.specular_amount, albedo, alpha, screen_uv,
#ifdef LIGHT_BACKLIGHT_USED
			backlight,
#endif
#ifdef LIGHT_RIM_USED
			rim * spot_attenuation, rim_tint,
#endif
#ifdef LIGHT_CLEARCOAT_USED
			clearcoat, clearcoat_roughness, vertex_normal,
#endif
#ifdef LIGHT_ANISOTROPY_USED
			binormal, tangent, anisotropy,
#endif
			diffuse_light, specular_light);
}
#endif // FELLOW_LIGHT_GRID

#endif // !defined(DISABLE_LIGHT_DIRECTIONAL) || !defined(DISABLE_LIGHT_OMNI) || !defined(DISABLE_LIGHT_SPOT)
#endif // !USE_VERTEX_LIGHTING

vec4 fog_process(vec3 vertex) {
	vec3 fog_color = scene_data_block.data.fog_light_color;

#ifdef USE_RADIANCE_MAP
/*
		if (scene_data_block.data.fog_aerial_perspective > 0.0) {
		vec3 sky_fog_color = vec3(0.0);
		vec3 cube_view = scene_data_block.data.radiance_inverse_xform * vertex;
		// mip_level always reads from the second mipmap and higher so the fog is always slightly blurred
		float mip_level = mix(1.0 / MAX_ROUGHNESS_LOD, 1.0, 1.0 - (abs(vertex.z) - scene_data_block.data.z_near) / (scene_data_block.data.z_far - scene_data_block.data.z_near));

		sky_fog_color = textureLod(radiance_map, cube_view, mip_level * RADIANCE_MAX_LOD).rgb;

		fog_color = mix(fog_color, sky_fog_color, scene_data_block.data.fog_aerial_perspective);
	}
	*/
#endif

#ifdef USE_SUN_SCATTER
	vec4 sun_scatter = vec4(0.0);
	float sun_total = 0.0;
	vec3 view = normalize(vertex);
	for (uint i = uint(0); i < scene_data_block.data.directional_light_count; i++) {
		vec3 light_color = directional_lights[i].color * directional_lights[i].energy;
		float light_amount = pow(max(dot(view, directional_lights[i].direction), 0.0), 8.0);
		fog_color += light_color * light_amount * scene_data_block.data.fog_sun_scatter;
	}
	for (uint i = uint(MAX_DIRECTIONAL_LIGHT_DATA_STRUCTS) - uint(scene_data_block.data.directional_shadow_count); i < uint(MAX_DIRECTIONAL_LIGHT_DATA_STRUCTS); i++) {
		vec3 light_color = directional_lights[i].color * directional_lights[i].energy;
		float light_amount = pow(max(dot(view, directional_lights[i].direction), 0.0), 8.0);
		fog_color += light_color * light_amount * scene_data_block.data.fog_sun_scatter;
	}
#endif // USE_SUN_SCATTER

	float fog_amount = 0.0;

#ifdef USE_DEPTH_FOG
	float fog_z = smoothstep(scene_data_block.data.fog_depth_begin, scene_data_block.data.fog_depth_end, length(vertex));
	fog_amount = pow(fog_z, scene_data_block.data.fog_depth_curve) * scene_data_block.data.fog_density;
#else
	fog_amount = 1.0 - exp(min(0.0, -length(vertex) * scene_data_block.data.fog_density));
#endif // USE_DEPTH_FOG

	if (abs(scene_data_block.data.fog_height_density) >= 0.0001) {
		float y = (scene_data_block.data.inv_view_matrix * vec4(vertex, 1.0)).y;

		float y_dist = y - scene_data_block.data.fog_height;

		float vfog_amount = 1.0 - exp(min(0.0, y_dist * scene_data_block.data.fog_height_density));

		fog_amount = max(vfog_amount, fog_amount);
	}

	return vec4(fog_color, fog_amount);
}

#ifndef DISABLE_REFLECTION_PROBE

#define REFLECTION_AMBIENT_DISABLED 0
#define REFLECTION_AMBIENT_ENVIRONMENT 1
#define REFLECTION_AMBIENT_COLOR 2

void reflection_process(samplerCube reflection_map,
		vec3 normal, vec3 vertex,
		mat4 local_matrix,
		bool use_box_project, vec3 box_extents, vec3 box_offset,
		bool exterior, float intensity, float blend_distance, int ref_ambient_mode, vec4 ref_ambient_color,
		float roughness, vec3 ambient, vec3 skybox,
		inout highp vec4 reflection_accum, inout highp vec4 ambient_accum) {
	vec4 reflection;

	vec3 local_pos = (local_matrix * vec4(vertex, 1.0)).xyz;

	if (any(greaterThan(abs(local_pos), box_extents))) { //out of the reflection box
		return;
	}

	float blend = 1.0;
	if (blend_distance != 0.0) {
		vec3 axis_blend_distance = min(vec3(blend_distance), box_extents);
		vec3 blend_axes = abs(local_pos) - box_extents + axis_blend_distance;
		blend_axes /= axis_blend_distance;
		blend_axes = clamp(1.0 - blend_axes, vec3(0.0), vec3(1.0));

		blend = pow(blend_axes.x * blend_axes.y * blend_axes.z, 2.0);
	}

	//reflect and make local
	vec3 ref_normal = normalize(reflect(vertex, normal));
	ref_normal = (local_matrix * vec4(ref_normal, 0.0)).xyz;

	if (use_box_project) { //box project

		vec3 nrdir = normalize(ref_normal);
		vec3 rbmax = (box_extents - local_pos) / nrdir;
		vec3 rbmin = (-box_extents - local_pos) / nrdir;

		vec3 rbminmax = mix(rbmin, rbmax, vec3(greaterThan(nrdir, vec3(0.0, 0.0, 0.0))));

		float fa = min(min(rbminmax.x, rbminmax.y), rbminmax.z);
		vec3 posonbox = local_pos + nrdir * fa;
		ref_normal = posonbox - box_offset.xyz;
	}

#ifdef FELLOW_LINEAR_PROBES // (FellowEngine, milestone 406: in linear light already)
	// (Milestone 445, decision 0603: at the square root of the roughness, as Forward+ reads its probes and its levels are
	// filtered; stock reads at the roughness, a level filtered for a far smoother surface.)
	reflection.rgb = textureLod(reflection_map, ref_normal, sqrt(roughness) * MAX_ROUGHNESS_LOD).rgb;
#else
	reflection.rgb = srgb_to_linear(textureLod(reflection_map, ref_normal, roughness * MAX_ROUGHNESS_LOD).rgb);
#endif

	if (exterior) {
		reflection.rgb = mix(skybox, reflection.rgb, blend);
	}
	reflection.rgb *= intensity;
	reflection.a = blend;
	reflection.rgb *= blend;

	reflection_accum += reflection;

#ifndef USE_LIGHTMAP
	if (ref_ambient_mode == REFLECTION_AMBIENT_ENVIRONMENT) {
		vec4 ambient_out;
		vec3 amb_normal = (local_matrix * vec4(normal, 0.0)).xyz;

#ifdef FELLOW_LINEAR_PROBES // (milestone 406)
		ambient_out.rgb = textureLod(reflection_map, amb_normal, MAX_ROUGHNESS_LOD).rgb;
#else
		ambient_out.rgb = srgb_to_linear(textureLod(reflection_map, amb_normal, MAX_ROUGHNESS_LOD).rgb);
#endif
#ifdef FELLOW_PROBE_AMBIENT
		// FellowEngine (milestone 408, decision 0565): as the other renderers, the probe's share (what earlier probes left
		// of its blend) weighted here, the environment's ambient light filling the rest after both probes. Stock mixes
		// with `ambient`, which is still black when this runs: dark ambient light wherever blend < 1 (near the box's
		// faces, where walls and floors are).
		float fellow_ambient_blend = max(0.0, blend - ambient_accum.a);
		ambient_out.a = fellow_ambient_blend;
		ambient_out.rgb *= fellow_ambient_blend;
		ambient_accum += ambient_out;
#else
		if (exterior) {
			ambient_out.rgb = mix(ambient, ambient_out.rgb, blend);
		}

		ambient_out.a = blend;
		ambient_out.rgb *= blend;
		ambient_accum += ambient_out;
#endif
	} else if (ref_ambient_mode == REFLECTION_AMBIENT_COLOR) {
		vec4 ambient_out;
		ambient_out.rgb = ref_ambient_color.rgb;
#ifdef FELLOW_PROBE_AMBIENT
		// FellowEngine (milestone 408, decision 0565): as the other renderers, the probe's share (what earlier probes left
		// of its blend) weighted here, the environment's ambient light filling the rest after both probes. Stock mixes
		// with `ambient`, which is still black when this runs: dark ambient light wherever blend < 1 (near the box's
		// faces, where walls and floors are).
		float fellow_ambient_blend = max(0.0, blend - ambient_accum.a);
		ambient_out.a = fellow_ambient_blend;
		ambient_out.rgb *= fellow_ambient_blend;
		ambient_accum += ambient_out;
#else
		if (exterior) {
			ambient_out.rgb = mix(ambient, ambient_out.rgb, blend);
		}

		ambient_out.a = blend;
		ambient_out.rgb *= blend;
		ambient_accum += ambient_out;
#endif
	}
#endif // USE_LIGHTMAP
}

#endif // DISABLE_REFLECTION_PROBE

#endif // !MODE_RENDER_DEPTH

#ifdef LIGHTMAP_BICUBIC_FILTER
// w0, w1, w2, and w3 are the four cubic B-spline basis functions
float w0(float a) {
	return (1.0 / 6.0) * (a * (a * (-a + 3.0) - 3.0) + 1.0);
}

float w1(float a) {
	return (1.0 / 6.0) * (a * a * (3.0 * a - 6.0) + 4.0);
}

float w2(float a) {
	return (1.0 / 6.0) * (a * (a * (-3.0 * a + 3.0) + 3.0) + 1.0);
}

float w3(float a) {
	return (1.0 / 6.0) * (a * a * a);
}

// g0 and g1 are the two amplitude functions
float g0(float a) {
	return w0(a) + w1(a);
}

float g1(float a) {
	return w2(a) + w3(a);
}

// h0 and h1 are the two offset functions
float h0(float a) {
	return -1.0 + w1(a) / (w0(a) + w1(a));
}

float h1(float a) {
	return 1.0 + w3(a) / (w2(a) + w3(a));
}

vec4 textureArray_bicubic(sampler2DArray tex, vec3 uv, vec2 texture_size) {
	vec2 texel_size = vec2(1.0) / texture_size;

	uv.xy = uv.xy * texture_size + vec2(0.5);

	vec2 iuv = floor(uv.xy);
	vec2 fuv = fract(uv.xy);

	float g0x = g0(fuv.x);
	float g1x = g1(fuv.x);
	float h0x = h0(fuv.x);
	float h1x = h1(fuv.x);
	float h0y = h0(fuv.y);
	float h1y = h1(fuv.y);

	vec2 p0 = (vec2(iuv.x + h0x, iuv.y + h0y) - vec2(0.5)) * texel_size;
	vec2 p1 = (vec2(iuv.x + h1x, iuv.y + h0y) - vec2(0.5)) * texel_size;
	vec2 p2 = (vec2(iuv.x + h0x, iuv.y + h1y) - vec2(0.5)) * texel_size;
	vec2 p3 = (vec2(iuv.x + h1x, iuv.y + h1y) - vec2(0.5)) * texel_size;

	return (g0(fuv.y) * (g0x * texture(tex, vec3(p0, uv.z)) + g1x * texture(tex, vec3(p1, uv.z)))) +
			(g1(fuv.y) * (g0x * texture(tex, vec3(p2, uv.z)) + g1x * texture(tex, vec3(p3, uv.z))));
}
#endif //LIGHTMAP_BICUBIC_FILTER
#endif // RENDER_MOTION_VECTORS

void main() {
#ifndef RENDER_MOTION_VECTORS
	//lay out everything, whatever is unused is optimized away anyway
	vec3 vertex = vertex_interp;
#ifdef USE_MULTIVIEW
	vec3 eye_offset = multiview_data_block.data.eye_offset[ViewIndex].xyz;
	vec3 view = -normalize(vertex_interp - eye_offset);
	mat4 projection_matrix = multiview_data_block.data.projection_matrix_view[ViewIndex];
	mat4 inv_projection_matrix = multiview_data_block.data.inv_projection_matrix_view[ViewIndex];
#else
	vec3 eye_offset = vec3(0.0, 0.0, 0.0);
	vec3 view = -normalize(vertex_interp);
	mat4 projection_matrix = scene_data_block.data.projection_matrix;
	mat4 inv_projection_matrix = scene_data_block.data.inv_projection_matrix;
#endif
	highp mat4 model_matrix = world_transform;
	vec3 albedo = vec3(1.0);
	vec3 backlight = vec3(0.0);
	vec4 transmittance_color = vec4(0.0, 0.0, 0.0, 1.0);
	float transmittance_depth = 0.0;
	float transmittance_boost = 0.0;
	float metallic = 0.0;
	float specular = 0.5;
	vec3 emission = vec3(0.0);
	float roughness = 1.0;
	float rim = 0.0;
	float rim_tint = 0.0;
	float clearcoat = 0.0;
	float clearcoat_roughness = 0.0;
	vec3 fellow_sheen = vec3(0.0); // (FellowEngine decision 0383: SHEEN, Forward+ only)
	float fellow_sheen_roughness = 0.3;
	float fellow_iridescence = 0.0; // (FellowEngine decision 0392: IRIDESCENCE, Forward+ only)
	float fellow_iridescence_ior = 1.3;
	float fellow_iridescence_thickness = 400.0;
	float anisotropy = 0.0;
	vec2 anisotropy_flow = vec2(1.0, 0.0);
#ifdef PREMUL_ALPHA_USED
	float premul_alpha = 1.0;
#endif // PREMUL_ALPHA_USED
	vec4 fog = vec4(0.0);
#if defined(CUSTOM_RADIANCE_USED)
	vec4 custom_radiance = vec4(0.0);
#endif
#if defined(CUSTOM_IRRADIANCE_USED)
	vec4 custom_irradiance = vec4(0.0);
#endif

	float ao = 1.0;
	float ao_light_affect = 0.0;

	float alpha = 1.0;

#if defined(TANGENT_USED) || defined(NORMAL_MAP_USED) || defined(BENT_NORMAL_MAP_USED) || defined(LIGHT_ANISOTROPY_USED)
	vec3 binormal = binormal_interp;
	vec3 tangent = tangent_interp;
#else
	vec3 binormal = vec3(0.0);
	vec3 tangent = vec3(0.0);
#endif

#ifdef NORMAL_USED
	vec3 normal = normal_interp;
// FellowEngine (decision 0611): hair's back faces keep their front's normal. A hair card stands for a layer of the
// hair's volume, whose outside its normals give; flipped, the back faces at the silhouette faced into the head,
// away from the light, and drew a dark line round the hair.
#if defined(DO_SIDE_CHECK) && !defined(LIGHT_HAIR_USED)
	if (!gl_FrontFacing) {
		normal = -normal;
	}
#endif // DO_SIDE_CHECK
#endif // NORMAL_USED

#ifdef UV_USED
	vec2 uv = uv_interp;
#endif

#if defined(UV2_USED) || defined(USE_LIGHTMAP)
	vec2 uv2 = uv2_interp;
#endif

#if defined(COLOR_USED)
	vec4 color = color_interp;
#endif

#if defined(NORMAL_MAP_USED)

	vec3 normal_map = vec3(0.5);
#endif

#if defined(BENT_NORMAL_MAP_USED)
	vec3 bent_normal_vector;
	vec3 bent_normal_map = vec3(0.5);
#endif

	float normal_map_depth = 1.0;

	vec2 screen_uv = gl_FragCoord.xy * scene_data_block.data.screen_pixel_size;

	float sss_strength = 0.0;

#ifdef ALPHA_SCISSOR_USED
	float alpha_scissor_threshold = 1.0;
#endif // ALPHA_SCISSOR_USED

#ifdef ALPHA_HASH_USED
	float alpha_hash_scale = 1.0;
#endif // ALPHA_HASH_USED

#ifdef ALPHA_ANTIALIASING_EDGE_USED
	float alpha_antialiasing_edge = 0.0;
	vec2 alpha_texture_coordinate = vec2(0.0, 0.0);
#endif // ALPHA_ANTIALIASING_EDGE_USED

#ifdef LIGHT_VERTEX_USED
	vec3 light_vertex = vertex;
#endif //LIGHT_VERTEX_USED

	highp mat3 model_normal_matrix;
	if (bool(model_flags & uint(FLAGS_NON_UNIFORM_SCALE))) {
		model_normal_matrix = transpose(inverse(mat3(model_matrix)));
	} else {
		model_normal_matrix = mat3(model_matrix);
	}

	{
#CODE : FRAGMENT
	}

	// Keep albedo values in positive number range as negative values "wraparound" into positive numbers resulting in wrong colors
	albedo = max(albedo, vec3(0.0));

#ifdef LIGHT_VERTEX_USED
	vertex = light_vertex;
#ifdef USE_MULTIVIEW
	view = -normalize(vertex - eye_offset);
#else
	view = -normalize(vertex);
#endif //USE_MULTIVIEW
#endif //LIGHT_VERTEX_USED

#ifdef NORMAL_USED
	vec3 geo_normal = normalize(normal);
#endif // NORMAL_USED

#ifndef USE_SHADOW_TO_OPACITY

#if defined(ALPHA_SCISSOR_USED)
#ifdef RENDER_MATERIAL
	if (alpha < alpha_scissor_threshold) {
		alpha = 0.0;
	} else {
		alpha = 1.0;
	}
#else
	if (alpha < alpha_scissor_threshold) {
		discard;
	}
	alpha = 1.0;
#endif // RENDER_MATERIAL
#else
#ifdef MODE_RENDER_DEPTH
#ifdef USE_OPAQUE_PREPASS

	if (alpha < opaque_prepass_threshold) {
		discard;
	}
#endif // USE_OPAQUE_PREPASS
#endif // MODE_RENDER_DEPTH
#endif // !ALPHA_SCISSOR_USED

#endif // !USE_SHADOW_TO_OPACITY

#ifdef BENT_NORMAL_MAP_USED
	bent_normal_map.xy = bent_normal_map.xy * 2.0 - 1.0;
	bent_normal_map.z = sqrt(max(0.0, 1.0 - dot(bent_normal_map.xy, bent_normal_map.xy)));

	bent_normal_vector = normalize(tangent * bent_normal_map.x + binormal * bent_normal_map.y + normal * bent_normal_map.z);
#endif

#if defined(NORMAL_MAP_USED)
	normal_map.xy = normal_map.xy * 2.0 - 1.0;
	normal_map.z = sqrt(max(0.0, 1.0 - dot(normal_map.xy, normal_map.xy))); //always ignore Z, as it can be RG packed, Z may be pos/neg, etc.

	// Tangent-space transformation is performed using unnormalized TBN vectors, per MikkTSpace.
	// See: http://www.mikktspace.com/
	normal = normalize(mix(normal, tangent * normal_map.x + binormal * normal_map.y + normal * normal_map.z, normal_map_depth));
#elif defined(NORMAL_USED)
	normal = geo_normal;
#endif // NORMAL_MAP_USED

#ifdef LIGHT_ANISOTROPY_USED

	if (anisotropy > 0.01) {
		mat3 rot = mat3(normalize(tangent), normalize(binormal), normal);
		// Make local to space.
		tangent = normalize(rot * vec3(anisotropy_flow.x, anisotropy_flow.y, 0.0));
		binormal = normalize(rot * vec3(-anisotropy_flow.y, anisotropy_flow.x, 0.0));
	}

#endif

#ifndef MODE_RENDER_DEPTH

#ifndef FOG_DISABLED
#ifndef CUSTOM_FOG_USED
#ifndef DISABLE_FOG
	// fog must be processed as early as possible and then packed.
	// to maximize VGPR usage

	if (scene_data_block.data.fog_enabled) {
		fog = fog_process(vertex);
	}
#endif // !DISABLE_FOG
#endif // !CUSTOM_FOG_USED

	uint fog_rg = packHalf2x16(fog.rg);
	uint fog_ba = packHalf2x16(fog.ba);
#ifdef FELLOW_VOLUMETRIC_FOG
	vec4 fellow_vfog = fellow_volumetric_fog(vertex); // (milestone 411)
#endif
#endif // !FOG_DISABLED

#ifndef FELLOW_LINEAR_MATERIALS // (FellowEngine, milestone 421: the material's code already in linear light)
	// Convert colors to linear
	albedo = srgb_to_linear(albedo);
	emission = srgb_to_linear(emission);
#endif
#ifdef FELLOW_DECALS_APPLIED
	// FellowEngine (milestone 403, decision 0560): the draw's decals, as the Mobile renderer applies them (before the
	// weather, as there).
	{
		vec3 fd_vertex_ddx = dFdx(vertex);
		vec3 fd_vertex_ddy = dFdy(vertex);
		vec3 fd_geo_normal = normalize(normal_interp);
		for (uint i = 0u; i < fellow_decal_count; i++) {
			int d = int(fellow_decal_indices[i]) * 10;
			if (!bool(uint(fellow_weather.decals[d + 3].w) & layer_mask)) {
				continue;
			}
			vec3 uv_local = vec3(dot(fellow_weather.decals[d].xyz, vertex) + fellow_weather.decals[d].w, dot(fellow_weather.decals[d + 1].xyz, vertex) + fellow_weather.decals[d + 1].w, dot(fellow_weather.decals[d + 2].xyz, vertex) + fellow_weather.decals[d + 2].w);
			if (any(lessThan(uv_local, vec3(0.0, -1.0, 0.0))) || any(greaterThan(uv_local, vec3(1.0)))) {
				continue; // (out of the decal)
			}
			vec4 fd_params = fellow_weather.decals[d + 8]; // emission energy, albedo mix, upper and lower fades
			vec4 fd_layers = fellow_weather.decals[d + 9];
			float fade = pow(1.0 - (uv_local.y > 0.0 ? uv_local.y : -uv_local.y), uv_local.y > 0.0 ? fd_params.z : fd_params.w);
			if (fellow_weather.decals[d + 6].w > 0.0) {
				fade *= smoothstep(fellow_weather.decals[d + 6].w, 1.0, dot(fd_geo_normal, fellow_weather.decals[d + 6].xyz) * 0.5 + 0.5);
			}
			// (the derivatives for the mip levels, carried into the decal's space)
			vec2 ddx = vec2(dot(fellow_weather.decals[d].xyz, fd_vertex_ddx), dot(fellow_weather.decals[d + 2].xyz, fd_vertex_ddx));
			vec2 ddy = vec2(dot(fellow_weather.decals[d].xyz, fd_vertex_ddy), dot(fellow_weather.decals[d + 2].xyz, fd_vertex_ddy));
			if (fd_layers.x > 0.5) {
				vec4 decal_albedo = textureGrad(fellow_decal_srgb, vec3(uv_local.xz, fd_layers.x - 1.0), ddx, ddy);
				decal_albedo *= fellow_weather.decals[d + 7];
				decal_albedo.a *= fade;
				albedo = mix(albedo, decal_albedo.rgb, decal_albedo.a * fd_params.y);
				if (fd_layers.y > 0.5) {
					vec3 decal_normal = textureGrad(fellow_decal_linear, vec3(uv_local.xz, fd_layers.y - 1.0), ddx, ddy).xyz;
					decal_normal.xy = decal_normal.xy * vec2(2.0, -2.0) - vec2(1.0, -1.0); // (flipped y, as there)
					decal_normal.z = sqrt(max(0.0, 1.0 - dot(decal_normal.xy, decal_normal.xy)));
					// (into the view's space; xzy, as y is up)
					decal_normal = fellow_weather.decals[d + 3].xyz * decal_normal.x + fellow_weather.decals[d + 4].xyz * decal_normal.z + fellow_weather.decals[d + 5].xyz * decal_normal.y;
					normal = normalize(mix(normal, decal_normal, decal_albedo.a));
				}
				if (fd_layers.z > 0.5) {
					vec3 decal_orm = textureGrad(fellow_decal_linear, vec3(uv_local.xz, fd_layers.z - 1.0), ddx, ddy).xyz;
					ao = mix(ao, decal_orm.r, decal_albedo.a);
					roughness = mix(roughness, decal_orm.g, decal_albedo.a);
					metallic = mix(metallic, decal_orm.b, decal_albedo.a);
				}
			}
			if (fd_layers.w > 0.5) {
				// (emission adds, apart from the albedo)
				emission += textureGrad(fellow_decal_srgb, vec3(uv_local.xz, fd_layers.w - 1.0), ddx, ddy).xyz * fd_params.x * fade;
			}
		}
	}
#endif
#ifdef FELLOW_WETNESS_APPLIED
#ifdef FELLOW_WEATHERING
	// FellowEngine weathering (milestone 428, decision 0586): before the wetting, on the albedo, as on the other renderers
	// (decision 0332), for the instances in its cull mask.
	if (fellow_weather.data.weathering.x > 0.0 && bool(uint(fellow_weather.data.weathering2.z) & layer_mask)) {
		fellow_weathering_apply(scene_data_block.data, albedo, metallic, vertex, normalize(normal_interp));
	}
#endif
	// FellowEngine weather on surfaces (milestone 391): after the material's code, on the linear albedo, as on the other
	// renderers (in every colour pass: each light's pass draws the same wet surface).
	fellow_wetness_apply(scene_data_block.data, albedo, roughness, metallic, normal, vertex, normalize(normal_interp));
#endif
#ifdef FELLOW_WIND_USED
	// The wind's sheen (decision 0125; milestone 366): bent grass shows its lighter, glossier side (on the linear albedo,
	// as on the other renderers).
	albedo *= 1.0 + fellow_wind_sheen_interp;
#endif
	// TODO Backlight and transmittance when used
#ifndef MODE_UNSHADED
	vec3 f0 = F0(metallic, specular, albedo);
#ifdef FELLOW_MULTISCATTER
	// (Milestone 407: the environment BRDF and the compensation of every specular term, as the other renderers.)
	fellow_dfg_env = fellow_dfg(roughness, clamp(dot(normal, view), 0.0001, 1.0));
	fellow_energy_compensation = 1.0 + f0 * (1.0 / max(fellow_dfg_env.y, 1e-4) - 1.0);
#endif
	vec3 specular_light = vec3(0.0, 0.0, 0.0);
	vec3 diffuse_light = vec3(0.0, 0.0, 0.0);
	vec3 ambient_light = vec3(0.0, 0.0, 0.0);

#ifdef BASE_PASS
	/////////////////////// LIGHTING //////////////////////////////

#ifdef LIGHT_DUAL_SPECULAR_USED
	// FellowEngine (decision 0604): the environment's reflections and its BRDF at the two lobes' mean roughness, as on
	// the other renderers; the lights below take the material's and draw both lobes.
	float fellow_roughness_lights = roughness;
	roughness = clamp(roughness * mix(fellow_dual_specular.y, fellow_dual_specular.x, clamp(fellow_dual_specular.z, 0.0, 1.0)), 0.0, 1.0);
#ifdef FELLOW_MULTISCATTER
	vec2 fellow_dfg_env_lights = fellow_dfg_env;
	fellow_dfg_env = fellow_dfg(roughness, clamp(dot(normal, view), 0.0001, 1.0));
#endif
#endif

#ifndef AMBIENT_LIGHT_DISABLED
#ifdef BENT_NORMAL_MAP_USED
	vec3 indirect_normal = bent_normal_vector;
#else
	vec3 indirect_normal = normal;
#endif // BENT_NORMAL_MAP_USED
	// IBL precalculations
	float ndotv = clamp(dot(indirect_normal, view), 0.0, 1.0);
	vec3 F = f0 + (max(vec3(1.0 - roughness), f0) - f0) * pow(1.0 - ndotv, 5.0);

#ifdef USE_RADIANCE_MAP
	if (scene_data_block.data.use_reflection_cubemap) {
#ifdef LIGHT_ANISOTROPY_USED
		// https://google.github.io/filament/Filament.html#lighting/imagebasedlights/anisotropy
		vec3 anisotropic_direction = anisotropy >= 0.0 ? binormal : tangent;
		vec3 anisotropic_tangent = cross(anisotropic_direction, view);
		vec3 anisotropic_normal = cross(anisotropic_tangent, anisotropic_direction);
		vec3 bent_normal = normalize(mix(indirect_normal, anisotropic_normal, abs(anisotropy) * clamp(5.0 * roughness, 0.0, 1.0)));
		vec3 ref_vec = reflect(-view, bent_normal);
#else
		vec3 ref_vec = reflect(-view, indirect_normal);
#endif
		ref_vec = mix(ref_vec, indirect_normal, roughness * roughness);
		float horizon = min(1.0 + dot(ref_vec, indirect_normal), 1.0);
		ref_vec = mat3(scene_data_block.data.radiance_inverse_xform) * ref_vec;
		specular_light = textureLod(radiance_map, ref_vec, sqrt(roughness) * RADIANCE_MAX_LOD).rgb;
#ifndef FELLOW_LINEAR_RADIANCE // (FellowEngine, milestone 405: in linear light already)
		specular_light = srgb_to_linear(specular_light);
#endif
		specular_light *= horizon * horizon;
		specular_light *= scene_data_block.data.ambient_light_color_energy.a;
	}
#endif // USE_RADIANCE_MAP

	// Calculate Reflection probes
#ifndef DISABLE_REFLECTION_PROBE
	vec4 ambient_accum = vec4(0.0);
	{
		vec4 reflection_accum = vec4(0.0);

		reflection_process(refprobe1_texture, indirect_normal, vertex_interp, refprobe1_local_matrix,
				refprobe1_use_box_project, refprobe1_box_extents, refprobe1_box_offset,
				refprobe1_exterior, refprobe1_intensity, refprobe1_blend_distance, refprobe1_ambient_mode, refprobe1_ambient_color,
				roughness, ambient_light, specular_light, reflection_accum, ambient_accum);

#ifdef SECOND_REFLECTION_PROBE

		reflection_process(refprobe2_texture, indirect_normal, vertex_interp, refprobe2_local_matrix,
				refprobe2_use_box_project, refprobe2_box_extents, refprobe2_box_offset,
				refprobe2_exterior, refprobe2_intensity, refprobe2_blend_distance, refprobe2_ambient_mode, refprobe2_ambient_color,
				roughness, ambient_light, specular_light, reflection_accum, ambient_accum);

#endif // SECOND_REFLECTION_PROBE

		if (reflection_accum.a > 0.0) {
			specular_light = reflection_accum.rgb / reflection_accum.a;
		}
	}
#endif // DISABLE_REFLECTION_PROBE

#if defined(CUSTOM_RADIANCE_USED)
	specular_light = mix(specular_light, custom_radiance.rgb, custom_radiance.a);
#endif // CUSTOM_RADIANCE_USED

#if !defined(USE_LIGHTMAP) && !defined(USE_LIGHTMAP_CAPTURE)
	//lightmap overrides everything
	if (scene_data_block.data.use_ambient_light) {
		ambient_light = scene_data_block.data.ambient_light_color_energy.rgb;

#ifdef USE_RADIANCE_MAP
		if (scene_data_block.data.use_ambient_cubemap) {
			vec3 ambient_dir = mat3(scene_data_block.data.radiance_inverse_xform) * indirect_normal;
			vec3 cubemap_ambient = textureLod(radiance_map, ambient_dir, RADIANCE_MAX_LOD).rgb;
#ifndef FELLOW_LINEAR_RADIANCE // (FellowEngine, milestone 405: in linear light already)
			cubemap_ambient = srgb_to_linear(cubemap_ambient);
#endif
			ambient_light = mix(ambient_light, cubemap_ambient * scene_data_block.data.ambient_light_color_energy.a, scene_data_block.data.ambient_color_sky_mix);
		}
#endif // USE_RADIANCE_MAP

#ifndef DISABLE_REFLECTION_PROBE
#ifdef FELLOW_PROBE_AMBIENT
		// (Milestone 408: as the other renderers, the probes' light over the environment's, by their weight.)
		if (ambient_accum.a > 0.0) {
			ambient_light = ambient_light * max(1.0 - ambient_accum.a, 0.0) + ambient_accum.rgb;
		}
#else
		if (ambient_accum.a > 0.0) {
			ambient_light = mix(ambient_light, (ambient_accum.rgb / ambient_accum.a) * scene_data_block.data.ambient_light_color_energy.a, scene_data_block.data.ambient_color_sky_mix);
		}
#endif
#endif // DISABLE_REFLECTION_PROBE
	}
#endif // !USE_LIGHTMAP && !USE_LIGHTMAP_CAPTURE

#if defined(CUSTOM_IRRADIANCE_USED)
	ambient_light = mix(ambient_light, custom_irradiance.rgb, custom_irradiance.a);
#endif // CUSTOM_IRRADIANCE_USED

#ifndef DISABLE_LIGHTMAP
#ifdef USE_LIGHTMAP_CAPTURE
	{
		// The world normal.
		vec3 wnormal = mat3(scene_data_block.data.inv_view_matrix) * indirect_normal;

		// The SH coefficients used for evaluating diffuse data from SH probes.
		const float c0 = 0.886227; // l0				sqrt(1.0/(4.0*PI)) 	* PI
		const float c1 = 1.023327; // l1				sqrt(3.0/(4.0*PI)) 	* PI*2.0/3.0
		const float c2 = 0.858086; // l2n2, l2n1, l2p1	sqrt(15.0/(4.0*PI)) * PI*1.0/4.0
		const float c3 = 0.247708; // l20				sqrt(5.0/(16.0*PI)) * PI*1.0/4.0
		const float c4 = 0.429043; // l2p2				sqrt(15.0/(16.0*PI))* PI*1.0/4.0

		ambient_light += (c0 * lightmap_captures[0].rgb +
								 c1 * lightmap_captures[1].rgb * wnormal.y +
								 c1 * lightmap_captures[2].rgb * wnormal.z +
								 c1 * lightmap_captures[3].rgb * wnormal.x +
								 c2 * lightmap_captures[4].rgb * wnormal.x * wnormal.y +
								 c2 * lightmap_captures[5].rgb * wnormal.y * wnormal.z +
								 c3 * lightmap_captures[6].rgb * (3.0 * wnormal.z * wnormal.z - 1.0) +
								 c2 * lightmap_captures[7].rgb * wnormal.x * wnormal.z +
								 c4 * lightmap_captures[8].rgb * (wnormal.x * wnormal.x - wnormal.y * wnormal.y)) *
				scene_data_block.data.IBL_exposure_normalization;
	}
#else
#ifdef USE_LIGHTMAP
	{
		vec3 uvw;
		uvw.xy = uv2 * lightmap_uv_scale.zw + lightmap_uv_scale.xy;
		uvw.z = float(lightmap_slice);

#ifdef USE_SH_LIGHTMAP
		uvw.z *= 4.0; // SH textures use 4 times more data.

#ifdef LIGHTMAP_BICUBIC_FILTER
		vec3 lm_light_l0 = textureArray_bicubic(lightmap_textures, uvw + vec3(0.0, 0.0, 0.0), lightmap_texture_size).rgb;
		vec3 lm_light_l1n1 = (textureArray_bicubic(lightmap_textures, uvw + vec3(0.0, 0.0, 1.0), lightmap_texture_size).rgb - vec3(0.5)) * 2.0;
		vec3 lm_light_l1_0 = (textureArray_bicubic(lightmap_textures, uvw + vec3(0.0, 0.0, 2.0), lightmap_texture_size).rgb - vec3(0.5)) * 2.0;
		vec3 lm_light_l1p1 = (textureArray_bicubic(lightmap_textures, uvw + vec3(0.0, 0.0, 3.0), lightmap_texture_size).rgb - vec3(0.5)) * 2.0;
#else
		vec3 lm_light_l0 = textureLod(lightmap_textures, uvw + vec3(0.0, 0.0, 0.0), 0.0).rgb;
		vec3 lm_light_l1n1 = (textureLod(lightmap_textures, uvw + vec3(0.0, 0.0, 1.0), 0.0).rgb - vec3(0.5)) * 2.0;
		vec3 lm_light_l1_0 = (textureLod(lightmap_textures, uvw + vec3(0.0, 0.0, 2.0), 0.0).rgb - vec3(0.5)) * 2.0;
		vec3 lm_light_l1p1 = (textureLod(lightmap_textures, uvw + vec3(0.0, 0.0, 3.0), 0.0).rgb - vec3(0.5)) * 2.0;
#endif

		vec3 n = normalize(lightmap_normal_xform * indirect_normal);

		ambient_light += lm_light_l0 * lightmap_exposure_normalization;
		ambient_light += lm_light_l1n1 * n.y * (lm_light_l0 * lightmap_exposure_normalization * 4.0);
		ambient_light += lm_light_l1_0 * n.z * (lm_light_l0 * lightmap_exposure_normalization * 4.0);
		ambient_light += lm_light_l1p1 * n.x * (lm_light_l0 * lightmap_exposure_normalization * 4.0);
#else
#ifdef LIGHTMAP_BICUBIC_FILTER
		ambient_light += textureArray_bicubic(lightmap_textures, uvw, lightmap_texture_size).rgb * lightmap_exposure_normalization;
#else
		ambient_light += textureLod(lightmap_textures, uvw, 0.0).rgb * lightmap_exposure_normalization;
#endif
#endif
	}
#endif // USE_LIGHTMAP
#endif // USE_LIGHTMAP_CAPTURE
#endif // !DISABLE_LIGHTMAP

	ambient_light *= ao;
#ifndef SPECULAR_OCCLUSION_DISABLED
#ifdef BENT_NORMAL_MAP_USED
	float cos_b = max(dot(reflect(-view, normal), bent_normal_vector), 0.0);
	float specular_occlusion = clamp((ao - (1.0 - cos_b)) / roughness, 0.0, 1.0);
	specular_occlusion = mix(specular_occlusion, cos_b * (1.0 - ao), roughness);
	specular_light *= specular_occlusion;
#else // BENT_NORMAL_MAP_USED
	float specular_occlusion = (ambient_light.r * 0.3 + ambient_light.g * 0.59 + ambient_light.b * 0.11) * 2.0; // Luminance of ambient light.
	specular_occlusion = min(specular_occlusion * 4.0, 1.0); // This multiplication preserves speculars on bright areas.

	float reflective_f = (1.0 - roughness) * metallic;
	// 10.0 is a magic number, it gives the intended effect in most scenarios.
	// Low enough for occlusion, high enough for reaction to lights and shadows.
	specular_occlusion = max(min(reflective_f * specular_occlusion * 10.0, 1.0), specular_occlusion);
	specular_light *= specular_occlusion;
#endif // BENT_NORMAL_MAP_USED
#endif // !SPECULAR_OCCLUSION_DISABLED
	ambient_light *= albedo.rgb;

#endif // !AMBIENT_LIGHT_DISABLED

	// convert ao to direct light ao
	ao = mix(1.0, ao, ao_light_affect);
#ifndef AMBIENT_LIGHT_DISABLED
	{
#if defined(DIFFUSE_TOON)
		//simplify for toon, as
		specular_light *= specular * metallic * albedo * 2.0;
#else

		// scales the specular reflections, needs to be be computed before lighting happens,
		// but after environment, GI, and reflection probes are added
		// Environment brdf approximation (Lazarov 2013)
		// see https://www.unrealengine.com/en-US/blog/physically-based-shading-on-mobile
		const vec4 c0 = vec4(-1.0, -0.0275, -0.572, 0.022);
		const vec4 c1 = vec4(1.0, 0.0425, 1.04, -0.04);
		vec4 r = roughness * c0 + c1;
		float ndotv = clamp(dot(indirect_normal, view), 0.0, 1.0);

		float a004 = min(r.x * r.x, exp2(-9.28 * ndotv)) * r.x + r.y;
		vec2 env = vec2(-1.04, 1.04) * a004 + r.zw;
#ifdef FELLOW_MULTISCATTER
		// FellowEngine (milestone 407, decision 0564): as the other renderers, their environment BRDF ((f90 - f0) x + f0 y,
		// Lazarov's fit is up to 10 % darker for smooth surfaces) and their multiscattering compensation (a rough metal
		// reflects all its light, not half).
		specular_light *= fellow_energy_compensation * ((clamp(50.0 * f0.g, metallic, 1.0) - f0) * fellow_dfg_env.x + f0 * fellow_dfg_env.y);
#else
		specular_light *= env.x * f0 + env.y * clamp(50.0 * f0.g, metallic, 1.0);
#endif
#endif
	}
#endif // !AMBIENT_LIGHT_DISABLED
#ifdef LIGHT_DUAL_SPECULAR_USED
	roughness = fellow_roughness_lights; // (decision 0604)
#ifdef FELLOW_MULTISCATTER
	fellow_dfg_env = fellow_dfg_env_lights;
#endif
#endif

#ifdef USE_VERTEX_LIGHTING
	specular_light += specular_light_interp * f0;
	diffuse_light += diffuse_light_interp;
#else

#ifndef DISABLE_LIGHT_DIRECTIONAL
	for (uint i = uint(0); i < scene_data_block.data.directional_light_count; i++) {
		if (!bool(directional_lights[i].mask & layer_mask)) {
			continue;
		}
#if defined(USE_LIGHTMAP) && !defined(DISABLE_LIGHTMAP)
		if (bool(directional_lights[i].enabled_bake_mode & DIRECTIONAL_LIGHT_BAKE_STATIC)) {
			continue;
		}
#endif
		light_compute(normal, normalize(directional_lights[i].direction), normalize(view), directional_lights[i].size, directional_lights[i].color * directional_lights[i].energy * FELLOW_LIGHT_FUNCTION_COLOR(i), true, 1.0, f0, roughness, metallic, directional_lights[i].specular, albedo, alpha, screen_uv,
#ifdef LIGHT_BACKLIGHT_USED
				backlight,
#endif
#ifdef LIGHT_RIM_USED
				rim, rim_tint,
#endif
#ifdef LIGHT_CLEARCOAT_USED
				clearcoat, clearcoat_roughness, geo_normal,
#endif // LIGHT_CLEARCOAT_USED
#ifdef LIGHT_ANISOTROPY_USED
				binormal,
				tangent, anisotropy,
#endif
				diffuse_light,
				specular_light);
	}
#endif // !DISABLE_LIGHT_DIRECTIONAL

#ifndef DISABLE_LIGHT_OMNI
	for (uint i = 0u; i < MAX_FORWARD_LIGHTS; i++) {
		if (i >= omni_light_count) {
			break;
		}

		light_process_omni(omni_light_indices[i], vertex, view, normal, f0, roughness, metallic, 1.0, albedo, alpha, screen_uv,
#ifdef LIGHT_BACKLIGHT_USED
				backlight,
#endif
#ifdef LIGHT_RIM_USED
				rim,
				rim_tint,
#endif
#ifdef LIGHT_CLEARCOAT_USED
				clearcoat, clearcoat_roughness, geo_normal,
#endif // LIGHT_CLEARCOAT_USED
#ifdef LIGHT_ANISOTROPY_USED
				binormal, tangent, anisotropy,
#endif
				diffuse_light, specular_light);
	}
#endif // !DISABLE_LIGHT_OMNI

#ifndef DISABLE_LIGHT_SPOT
	for (uint i = 0u; i < MAX_FORWARD_LIGHTS; i++) {
		if (i >= spot_light_count) {
			break;
		}

		light_process_spot(spot_light_indices[i], vertex, view, normal, f0, roughness, metallic, 1.0, albedo, alpha, screen_uv,
#ifdef LIGHT_BACKLIGHT_USED
				backlight,
#endif
#ifdef LIGHT_RIM_USED
				rim,
				rim_tint,
#endif
#ifdef LIGHT_CLEARCOAT_USED
				clearcoat, clearcoat_roughness, geo_normal,
#endif // LIGHT_CLEARCOAT_USED
#ifdef LIGHT_ANISOTROPY_USED
				tangent,
				binormal, anisotropy,
#endif
				diffuse_light, specular_light);
	}
#endif // !DISABLE_LIGHT_SPOT
#ifdef FELLOW_LIGHT_GRID_APPLIED
	{
		// FellowEngine (milestone 414, decision 0571): the light grid's lights reaching this pixel — its tile's mask,
		// within its depth bin's first and last light.
		highp vec4 grid_p = fellow_weather.light_grid[0]; // tiles across and down, a tile's words, 1 if drawn the right way up
		highp vec4 grid_b = fellow_weather.light_grid[1]; // 1 / the near plane, bins per doubling of the depth, bins, lights
		highp vec2 grid_uv = gl_FragCoord.xy * scene_data_block.data.screen_pixel_size;
		grid_uv.y = grid_p.w > 0.5 ? 1.0 - grid_uv.y : grid_uv.y; // (0 at the top, as the grid is built)
		highp ivec2 grid_tiles = ivec2(grid_p.xy);
		highp ivec2 grid_tile = clamp(ivec2(grid_uv * grid_p.xy), ivec2(0), grid_tiles - 1);
		highp int grid_bin = clamp(int(log2(max(-vertex.z * grid_b.x, 1.0)) * grid_b.y), 0, int(grid_b.z) - 1);
		highp uint grid_range = texelFetch(fellow_grid, ivec2(grid_bin, grid_tiles.y), 0).r;
		highp uint grid_first = grid_range & 0xFFFFu;
		highp uint grid_last = grid_range >> 16u;
		highp int grid_words = int(grid_p.z);
		if (grid_first <= grid_last) {
			for (highp uint w = grid_first >> 5u; w <= (grid_last >> 5u); w++) {
				highp uint mask = texelFetch(fellow_grid, ivec2(grid_tile.x * grid_words + int(w), grid_tile.y), 0).r;
				if (w == (grid_first >> 5u)) {
					mask &= 0xFFFFFFFFu << (grid_first & 31u);
				}
				if (w == (grid_last >> 5u)) {
					mask &= 0xFFFFFFFFu >> (31u - (grid_last & 31u));
				}
				while (mask != 0u) {
					highp uint bit = mask & (~mask + 1u); // (the lowest bit; GLSL ES 3.00 has no findLSB())
					mask ^= bit;
					LightData grid_light = fellow_grid_light(int(w * 32u) + int(log2(float(bit)) + 0.5));
					if (grid_light.area_height.w > 0.5) {
						fellow_grid_spot(grid_light, vertex, view, normal, f0, roughness, metallic, albedo, alpha, screen_uv,
#ifdef LIGHT_BACKLIGHT_USED
								backlight,
#endif
#ifdef LIGHT_RIM_USED
								rim,
								rim_tint,
#endif
#ifdef LIGHT_CLEARCOAT_USED
								clearcoat, clearcoat_roughness, geo_normal,
#endif // LIGHT_CLEARCOAT_USED
#ifdef LIGHT_ANISOTROPY_USED
								tangent,
								binormal, anisotropy,
#endif
								diffuse_light, specular_light);
					} else {
						fellow_grid_omni(grid_light, vertex, view, normal, f0, roughness, metallic, albedo, alpha, screen_uv,
#ifdef LIGHT_BACKLIGHT_USED
								backlight,
#endif
#ifdef LIGHT_RIM_USED
								rim,
								rim_tint,
#endif
#ifdef LIGHT_CLEARCOAT_USED
								clearcoat, clearcoat_roughness, geo_normal,
#endif // LIGHT_CLEARCOAT_USED
#ifdef LIGHT_ANISOTROPY_USED
								binormal, tangent, anisotropy,
#endif
								diffuse_light, specular_light);
					}
				}
			}
		}
	}
#endif // FELLOW_LIGHT_GRID_APPLIED

#ifndef DISABLE_LIGHT_AREA
	for (uint i = 0u; i < MAX_FORWARD_LIGHTS; i++) {
		if (i >= area_light_count) {
			break;
		}

		light_process_area(area_light_indices[i], vertex, view, normal, f0, roughness, metallic, 1.0, albedo, alpha, screen_uv,
#ifdef LIGHT_BACKLIGHT_USED
				backlight,
#endif
#ifdef LIGHT_RIM_USED
				rim,
				rim_tint,
#endif
#ifdef LIGHT_CLEARCOAT_USED
				clearcoat, clearcoat_roughness, geo_normal,
#endif // LIGHT_CLEARCOAT_USED
#ifdef LIGHT_ANISOTROPY_USED
				tangent,
				binormal, anisotropy,
#endif
				diffuse_light, specular_light);
	}
#endif // !DISABLE_LIGHT_AREA

#endif // !USE_VERTEX_LIGHTING
#endif // BASE_PASS
#endif // !MODE_UNSHADED

#endif // !MODE_RENDER_DEPTH

#if defined(USE_SHADOW_TO_OPACITY)
#ifndef MODE_RENDER_DEPTH
#ifndef MODE_UNSHADED
	alpha = min(alpha, clamp(length(ambient_light), 0.0, 1.0));
#else
	alpha = 0.0;
#endif

#if defined(ALPHA_SCISSOR_USED)
#ifdef RENDER_MATERIAL
	if (alpha < alpha_scissor_threshold) {
		alpha = 0.0;
	} else {
		alpha = 1.0;
	}
#else
	if (alpha < alpha_scissor_threshold) {
		discard;
	}
#endif // RENDER_MATERIAL
#endif // !ALPHA_SCISSOR_USED

#endif // !MODE_RENDER_DEPTH
#endif // USE_SHADOW_TO_OPACITY

#ifdef MODE_RENDER_DEPTH
#ifdef RENDER_SHADOWS_LINEAR
	// Linearize the depth buffer if rendering cubemap shadows.
	gl_FragDepth = (scene_data_block.data.z_far - (length(vertex) + scene_data_block.data.shadow_bias)) / scene_data_block.data.z_far;
#endif

// Nothing happens, so a tree-ssa optimizer will result in no fragment shader :)
#else // !MODE_RENDER_DEPTH

#ifdef RENDER_MATERIAL

	albedo_output_buffer.rgb = albedo;
	albedo_output_buffer.a = alpha;

	normal_output_buffer.rgb = normal * 0.5 + 0.5;
	normal_output_buffer.a = 0.0;

	orm_output_buffer.r = ao;
	orm_output_buffer.g = roughness;
	orm_output_buffer.b = metallic;
	orm_output_buffer.a = 1.0;

	emission_output_buffer.rgb = emission;
	emission_output_buffer.a = 0.0;
#else // !RENDER_MATERIAL
#ifdef BASE_PASS
#ifdef MODE_UNSHADED
	frag_color = vec4(albedo, alpha);
#else

	diffuse_light *= albedo;
	diffuse_light *= 1.0 - metallic;
	ambient_light *= 1.0 - metallic;

	frag_color = vec4(diffuse_light + specular_light, alpha);
	frag_color.rgb += emission + ambient_light;
#endif //!MODE_UNSHADED

#ifndef FOG_DISABLED
	fog.xy = unpackHalf2x16(fog_rg);
	fog.zw = unpackHalf2x16(fog_ba);

	frag_color.rgb = mix(frag_color.rgb, fog.rgb, fog.a);
#ifdef FELLOW_VOLUMETRIC_FOG
	// FellowEngine (milestone 411): the volumetric fog over the depth fog, as Forward+ blends them (not the legacy
	// blending): the transmittance, then the in-scattered light.
	frag_color.rgb = frag_color.rgb * fellow_vfog.a + fellow_vfog.rgb;
#endif
#endif // !FOG_DISABLED

#ifdef FELLOW_RAINBOW
	frag_color.rgb += fellow_rainbow(vertex); // (FellowEngine, milestone 418: over the fog, as the other renderers add it)
#endif

#if defined(FELLOW_LINEAR_LIGHT_SUM) && defined(USE_ADDITIVE_LIGHTING)
	// FellowEngine (milestone 395, decision 0552): this pass adds its first light below; the sum is tone mapped and
	// encoded once, in linear light, as the other renderers do.
	vec3 fellow_base_linear = frag_color.rgb;
#else
	// Tonemap before writing as we are writing to an sRGB framebuffer
	frag_color.rgb *= exposure;
#ifdef FELLOW_LIGHT_ACCUM
	fellow_accum = vec4(frag_color.rgb, 0.0); // (milestone 402)
#endif
#ifdef APPLY_TONEMAPPING
	frag_color.rgb = apply_tonemapping(frag_color.rgb);
#endif
#ifndef FELLOW_LINEAR_OUTPUT // (FellowEngine, milestone 406: a reflection probe's face in linear light, half float)
	frag_color.rgb = linear_to_srgb(frag_color.rgb);
#endif
#endif

#else // !BASE_PASS
	frag_color = vec4(0.0, 0.0, 0.0, alpha);
#ifdef FELLOW_LIGHT_ACCUM
	fellow_accum = vec4(0.0); // (milestone 402: set below)
#endif
#endif // !BASE_PASS

/* ADDITIVE LIGHTING PASS */
#ifdef USE_ADDITIVE_LIGHTING
	diffuse_light = vec3(0.0);
	specular_light = vec3(0.0);

#ifdef USE_VERTEX_LIGHTING
	diffuse_light = additive_diffuse_light_interp;
	specular_light = additive_specular_light_interp * f0;
#endif // USE_VERTEX_LIGHTING

#if !defined(ADDITIVE_OMNI) && !defined(ADDITIVE_SPOT)

#ifndef SHADOWS_DISABLED
// Baked shadowmasks
#ifdef USE_LIGHTMAP
	float shadowmask = 1.0f;

	if (lightmap_shadowmask_mode != SHADOWMASK_MODE_NONE) {
		vec3 uvw;
		uvw.xy = uv2 * lightmap_uv_scale.zw + lightmap_uv_scale.xy;
		uvw.z = float(lightmap_slice);

#ifdef LIGHTMAP_BICUBIC_FILTER
		shadowmask = textureArray_bicubic(shadowmask_textures, uvw, lightmap_texture_size).x;
#else
		shadowmask = textureLod(shadowmask_textures, uvw, 0.0).x;
#endif
	}
#endif //USE_LIGHTMAP

	float directional_shadow = 1.0;

#ifdef USE_LIGHTMAP
	if (lightmap_shadowmask_mode != SHADOWMASK_MODE_ONLY) {
#endif

// Orthogonal shadows
#if !defined(LIGHT_USE_PSSM2) && !defined(LIGHT_USE_PSSM4)
		directional_shadow = FELLOW_DIRECTIONAL_SHADOW(shadow_coord, 0);
#endif // !defined(LIGHT_USE_PSSM2) && !defined(LIGHT_USE_PSSM4)

// PSSM2 shadows
#ifdef LIGHT_USE_PSSM2
		float depth_z = -vertex.z;
		vec4 light_split_offsets = directional_shadows[directional_shadow_index].shadow_split_offsets;
		//take advantage of prefetch
		float shadow1 = FELLOW_DIRECTIONAL_SHADOW(shadow_coord, 0);
		float shadow2 = FELLOW_DIRECTIONAL_SHADOW(shadow_coord2, 1);

		if (depth_z < light_split_offsets.y) {

#ifdef LIGHT_USE_PSSM_BLEND
			float directional_shadow2 = 1.0;
			float pssm_blend = 0.0;
			bool use_blend = true;
#endif
			if (depth_z < light_split_offsets.x) {
				directional_shadow = shadow1;

#ifdef LIGHT_USE_PSSM_BLEND
				directional_shadow2 = shadow2;
				pssm_blend = smoothstep(0.0, light_split_offsets.x, depth_z);
#endif
			} else {
				directional_shadow = shadow2;
#ifdef LIGHT_USE_PSSM_BLEND
				use_blend = false;
#endif
			}
#ifdef LIGHT_USE_PSSM_BLEND
			if (use_blend) {
				directional_shadow = mix(directional_shadow, directional_shadow2, pssm_blend);
			}
#endif
		}

#endif //LIGHT_USE_PSSM2
// PSSM4 shadows
#ifdef LIGHT_USE_PSSM4
		float depth_z = -vertex.z;
		vec4 light_split_offsets = directional_shadows[directional_shadow_index].shadow_split_offsets;

		float shadow1 = FELLOW_DIRECTIONAL_SHADOW(shadow_coord, 0);
		float shadow2 = FELLOW_DIRECTIONAL_SHADOW(shadow_coord2, 1);
		float shadow3 = FELLOW_DIRECTIONAL_SHADOW(shadow_coord3, 2);
		float shadow4 = FELLOW_DIRECTIONAL_SHADOW(shadow_coord4, 3);

		if (depth_z < light_split_offsets.w) {
#ifdef LIGHT_USE_PSSM_BLEND
			float directional_shadow2 = 1.0;
			float pssm_blend = 0.0;
			bool use_blend = true;
#endif
			if (depth_z < light_split_offsets.y) {
				if (depth_z < light_split_offsets.x) {
					directional_shadow = shadow1;

#ifdef LIGHT_USE_PSSM_BLEND
					directional_shadow2 = shadow2;

					pssm_blend = smoothstep(0.0, light_split_offsets.x, depth_z);
#endif
				} else {
					directional_shadow = shadow2;

#ifdef LIGHT_USE_PSSM_BLEND
					directional_shadow2 = shadow3;

					pssm_blend = smoothstep(light_split_offsets.x, light_split_offsets.y, depth_z);
#endif
				}
			} else {
				if (depth_z < light_split_offsets.z) {
					directional_shadow = shadow3;

#if defined(LIGHT_USE_PSSM_BLEND)
					directional_shadow2 = shadow4;
					pssm_blend = smoothstep(light_split_offsets.y, light_split_offsets.z, depth_z);
#endif

				} else {
					directional_shadow = shadow4;

#if defined(LIGHT_USE_PSSM_BLEND)
					use_blend = false;
#endif
				}
			}
#if defined(LIGHT_USE_PSSM_BLEND)
			if (use_blend) {
				directional_shadow = mix(directional_shadow, directional_shadow2, pssm_blend);
			}
#endif
		}

#endif //LIGHT_USE_PSSM4

#ifdef USE_LIGHTMAP
		if (lightmap_shadowmask_mode == SHADOWMASK_MODE_REPLACE) {
			directional_shadow = mix(directional_shadow, shadowmask, smoothstep(directional_shadows[directional_shadow_index].fade_from, directional_shadows[directional_shadow_index].fade_to, vertex.z));
		} else if (lightmap_shadowmask_mode == SHADOWMASK_MODE_OVERLAY) {
			directional_shadow = shadowmask * mix(directional_shadow, 1.0, smoothstep(directional_shadows[directional_shadow_index].fade_from, directional_shadows[directional_shadow_index].fade_to, vertex.z));
		} else {
#endif
			directional_shadow = mix(directional_shadow, 1.0, smoothstep(directional_shadows[directional_shadow_index].fade_from, directional_shadows[directional_shadow_index].fade_to, vertex.z));
#ifdef USE_LIGHTMAP
		}

	} else { // lightmap_shadowmask_mode == SHADOWMASK_MODE_ONLY
		directional_shadow = shadowmask;
	}
#endif

	directional_shadow = mix(1.0, directional_shadow, directional_lights[directional_shadow_index].shadow_opacity);

#else
	float directional_shadow = 1.0f;
#endif // SHADOWS_DISABLED

#ifndef USE_VERTEX_LIGHTING
	if (bool(directional_lights[directional_shadow_index].mask & layer_mask)) {
		light_compute(normal, normalize(directional_lights[directional_shadow_index].direction), normalize(view), directional_lights[directional_shadow_index].size, directional_lights[directional_shadow_index].color * directional_lights[directional_shadow_index].energy * FELLOW_LIGHT_FUNCTION_COLOR(directional_shadow_index), true, directional_shadow, f0, roughness, metallic, directional_lights[directional_shadow_index].specular, albedo, alpha, screen_uv,
#ifdef LIGHT_BACKLIGHT_USED
				backlight,
#endif
#ifdef LIGHT_RIM_USED
				rim, rim_tint,
#endif
#ifdef LIGHT_CLEARCOAT_USED
				clearcoat, clearcoat_roughness, geo_normal,
#endif // LIGHT_CLEARCOAT_USED
#ifdef LIGHT_ANISOTROPY_USED
				binormal,
				tangent, anisotropy,
#endif
				diffuse_light,
				specular_light);
	} else {
#endif // !USE_VERTEX_LIGHTING
	   // Just apply shadows to vertex lighting.
		diffuse_light *= directional_shadow;
		specular_light *= directional_shadow;
#ifndef USE_VERTEX_LIGHTING
	}
#endif // !USE_VERTEX_LIGHTING
#endif // !defined(ADDITIVE_OMNI) && !defined(ADDITIVE_SPOT)

#if defined(FELLOW_PIXEL_NORMAL_BIAS) && (defined(ADDITIVE_OMNI) || defined(ADDITIVE_SPOT)) && !defined(SHADOWS_DISABLED)
	// FellowEngine (milestone 432, decision 0590): the light's normal bias applied here, per pixel, as the other renderers
	// apply it (the shading normal, the distance to the light and its angle at this pixel); stock applies it per vertex
	// and interpolates the shadow coordinate, which shifts shadows across a large triangle.
	highp vec4 fellow_shadow_coord;
	{
		highp vec3 fellow_light_rel = positional_shadows[positional_shadow_index].light_position - vertex;
		highp float fellow_light_length = length(fellow_light_rel);
		vec3 fellow_n = normalize(normal);
		highp vec3 fellow_offset = (1.0 - abs(dot(fellow_n, fellow_light_rel / max(fellow_light_length, 1e-6)))) * positional_shadows[positional_shadow_index].shadow_normal_bias * fellow_light_length * fellow_n;
#ifdef ADDITIVE_SPOT
		fellow_shadow_coord = positional_shadows[positional_shadow_index].shadow_matrix * vec4(vertex + fellow_offset, 1.0);
#ifdef FELLOW_SPOT_SHADOW_BIAS
		fellow_shadow_coord.z += positional_shadows[positional_shadow_index].pad.x;
#endif
#else
		fellow_shadow_coord = vec4(vertex + fellow_offset, 1.0);
#endif
	}
#else
#define fellow_shadow_coord shadow_coord
#endif

#ifdef ADDITIVE_OMNI
	float omni_shadow = 1.0f;
#ifndef SHADOWS_DISABLED
	vec3 light_ray = ((positional_shadows[positional_shadow_index].shadow_matrix * vec4(fellow_shadow_coord.xyz, 1.0))).xyz;
#ifdef FELLOW_SOFT_SHADOWS
	if (positional_shadows[positional_shadow_index].pad.y > 0.0) {
		omni_shadow = fellow_omni_soft_shadow(light_ray, vertex, omni_light_index, positional_shadow_index); // (milestone 422)
	} else
#endif
	{
#ifdef FELLOW_SHADOW_FILTER
		omni_shadow = fellow_omni_pcf(light_ray, omni_light_index, positional_shadow_index); // (milestone 423)
#else
		omni_shadow = texture(omni_shadow_texture, vec4(light_ray, 1.0 - length(light_ray) * omni_lights[omni_light_index].inv_radius));
#endif
	}
	omni_shadow = mix(1.0, omni_shadow, omni_lights[omni_light_index].shadow_opacity);
#endif // SHADOWS_DISABLED

#ifndef USE_VERTEX_LIGHTING
	light_process_omni(omni_light_index, vertex, view, normal, f0, roughness, metallic, omni_shadow, albedo, alpha, screen_uv,
#ifdef LIGHT_BACKLIGHT_USED
			backlight,
#endif
#ifdef LIGHT_RIM_USED
			rim,
			rim_tint,
#endif
#ifdef LIGHT_CLEARCOAT_USED
			clearcoat, clearcoat_roughness, geo_normal,
#endif // LIGHT_CLEARCOAT_USED
#ifdef LIGHT_ANISOTROPY_USED
			binormal, tangent, anisotropy,
#endif
			diffuse_light, specular_light);
#else
	// Just apply shadows to vertex lighting.
	diffuse_light *= omni_shadow;
	specular_light *= omni_shadow;
#endif // !USE_VERTEX_LIGHTING
#endif // ADDITIVE_OMNI

#ifdef ADDITIVE_SPOT
	float spot_shadow = 1.0f;
#ifndef SHADOWS_DISABLED
#ifdef FELLOW_SOFT_SHADOWS
	if (positional_shadows[positional_shadow_index].pad.y > 0.0) {
		spot_shadow = fellow_spot_soft_shadow(fellow_shadow_coord, vertex, spot_light_index, positional_shadow_index); // (milestone 422)
	} else
#endif
	{
#ifdef FELLOW_SHADOW_FILTER
		// (Milestone 423: the other renderers' filter, as wide as the quality's radius times the blur in the map's texels.)
		spot_shadow = fellow_pcf_shadow(spot_shadow_texture, vec2(positional_shadows[positional_shadow_index].shadow_atlas_pixel_size * positional_shadows[positional_shadow_index].pad.z), fellow_shadow_coord, FELLOW_SOFT_SAMPLES);
#else
		spot_shadow = sample_shadow(spot_shadow_texture, positional_shadows[positional_shadow_index].shadow_atlas_pixel_size, fellow_shadow_coord);
#endif
	}
	spot_shadow = mix(1.0, spot_shadow, spot_lights[spot_light_index].shadow_opacity);
#endif // SHADOWS_DISABLED

#ifndef USE_VERTEX_LIGHTING
	light_process_spot(spot_light_index, vertex, view, normal, f0, roughness, metallic, spot_shadow, albedo, alpha, screen_uv,
#ifdef LIGHT_BACKLIGHT_USED
			backlight,
#endif
#ifdef LIGHT_RIM_USED
			rim,
			rim_tint,
#endif
#ifdef LIGHT_CLEARCOAT_USED
			clearcoat, clearcoat_roughness, geo_normal,
#endif // LIGHT_RIM_USED
#ifdef LIGHT_ANISOTROPY_USED
			tangent,
			binormal, anisotropy,
#endif
			diffuse_light, specular_light);
#else
	// Just apply shadows to vertex lighting.
	diffuse_light *= spot_shadow;
	specular_light *= spot_shadow;
#endif // !USE_VERTEX_LIGHTING

#endif // ADDITIVE_SPOT
#if !defined(FELLOW_PIXEL_NORMAL_BIAS) || !(defined(ADDITIVE_OMNI) || defined(ADDITIVE_SPOT)) || defined(SHADOWS_DISABLED)
#undef fellow_shadow_coord
#endif

	diffuse_light *= albedo;
	diffuse_light *= 1.0 - metallic;
	vec3 additive_light_color = diffuse_light + specular_light;

#ifndef FOG_DISABLED
	fog.xy = unpackHalf2x16(fog_rg);
	fog.zw = unpackHalf2x16(fog_ba);

	additive_light_color *= (1.0 - fog.a);
#ifdef FELLOW_VOLUMETRIC_FOG
	additive_light_color *= fellow_vfog.a; // (milestone 411: the volumetric fog's transmittance)
#endif
#endif // !FOG_DISABLED

#if defined(FELLOW_LINEAR_LIGHT_SUM) && defined(BASE_PASS)
	// FellowEngine (milestone 395): the base pass's light and this one's summed, then tone mapped and encoded once
	// (stock adds the two after each is encoded: sRGB(a) + sRGB(b) is brighter than sRGB(a + b)).
	additive_light_color = (fellow_base_linear + additive_light_color) * exposure;
#ifdef FELLOW_LIGHT_ACCUM
	fellow_accum = vec4(additive_light_color, 0.0); // (milestone 402)
#endif
#ifdef APPLY_TONEMAPPING
	additive_light_color = apply_tonemapping(additive_light_color);
#endif
#ifdef FELLOW_LINEAR_OUTPUT // (milestone 406)
	frag_color.rgb = additive_light_color;
#else
	frag_color.rgb = linear_to_srgb(additive_light_color);
#endif
#else
	// Tonemap before writing as we are writing to an sRGB framebuffer
	additive_light_color *= exposure;
#ifdef FELLOW_LIGHT_ACCUM
	fellow_accum = vec4(additive_light_color, 1.0); // (milestone 402: a further light, summed by the blending)
#endif
#ifdef APPLY_TONEMAPPING
	additive_light_color = apply_tonemapping(additive_light_color);
#endif
#ifndef FELLOW_LINEAR_OUTPUT // (milestone 406: added by the blending in linear light)
	additive_light_color = linear_to_srgb(additive_light_color);
#endif

	frag_color.rgb += additive_light_color;
#endif
#endif // USE_ADDITIVE_LIGHTING
	frag_color.rgb *= scene_data_block.data.luminance_multiplier;

#endif // !RENDER_MATERIAL
#endif // !MODE_RENDER_DEPTH

#ifdef PREMUL_ALPHA_USED
	frag_color.rgb *= premul_alpha;
#endif // PREMUL_ALPHA_USED
#endif // !RENDER_MOTION_VECTORS

#if defined(RENDER_MOTION_VECTORS)
	// These motion vectors are in NDC space (as opposed to screen space) to fit the OpenXR XR_FB_space_warp specification.
	// https://registry.khronos.org/OpenXR/specs/1.0/html/xrspec.html#XR_FB_space_warp

	vec3 ndc = clip_position.xyz / clip_position.w;
	vec3 prev_ndc = prev_clip_position.xyz / prev_clip_position.w;
	motion_vectors = vec4(ndc - prev_ndc, 0.0);
#endif // RENDER_MOTION_VECTORS
}
