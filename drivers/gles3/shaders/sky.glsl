/* clang-format off */
#[modes]

mode_background =
mode_cubemap = #define USE_CUBEMAP_PASS

#[specializations]

USE_MULTIVIEW = false
USE_INVERTED_Y = true
APPLY_TONEMAPPING = true
USE_QUARTER_RES_PASS = false
USE_HALF_RES_PASS = false
FELLOW_LINEAR_OUTPUT = false
FELLOW_VOLUMETRIC_FOG = false
FELLOW_RAINBOW = false

#[vertex]

layout(location = 0) in vec2 vertex_attrib;

out vec2 uv_interp;
/* clang-format on */

void main() {
#ifdef USE_INVERTED_Y
	uv_interp = vertex_attrib;
#else
	// We're doing clockwise culling so flip the order
	uv_interp = vec2(vertex_attrib.x, vertex_attrib.y * -1.0);
#endif
	gl_Position = vec4(uv_interp, -1.0, 1.0);
}

/* clang-format off */
#[fragment]

#define M_PI 3.14159265359

#include "tonemap_inc.glsl"

in vec2 uv_interp;

/* clang-format on */

uniform samplerCube radiance; //texunit:-2
#ifdef USE_CUBEMAP_PASS
uniform samplerCube half_res; //texunit:-2
uniform samplerCube quarter_res; //texunit:-3
#elif defined(USE_MULTIVIEW)
uniform sampler2DArray half_res; //texunit:-2
uniform sampler2DArray quarter_res; //texunit:-3
#else
uniform sampler2D half_res; //texunit:-2
uniform sampler2D quarter_res; //texunit:-3
#endif

layout(std140) uniform GlobalShaderUniformData { //ubo:1
	vec4 global_shader_uniforms[MAX_GLOBAL_SHADER_UNIFORMS];
};

struct DirectionalLightData {
	vec4 direction_energy;
	vec4 color_size;
	uint enabled_bake_mode;
	float shadow_opacity;
	float specular;
	uint mask;
};

layout(std140) uniform DirectionalLights { //ubo:4
	DirectionalLightData data[MAX_DIRECTIONAL_LIGHT_DATA_STRUCTS];
}
directional_lights;

#define DIRECTIONAL_LIGHT_ENABLED uint(1 << 0)

// mat4 is a waste of space, but we don't have an easy way to set a mat3 uniform for now
uniform mat4 orientation;
uniform vec4 projection;
uniform vec3 position;
uniform float time;
uniform float sky_energy_multiplier;
uniform float luminance_multiplier;

uniform float fog_aerial_perspective;
uniform vec4 fog_light_color;
uniform float fog_sun_scatter;
uniform bool fog_enabled;
uniform float fog_density;
uniform float fog_sky_affect;
uniform uint directional_light_count;

#ifdef FELLOW_VOLUMETRIC_FOG
// FellowEngine (milestone 411, decision 0568): the volumetric fog's volume over the sky, as Forward+'s sky reads its own
// (its far end, at the pixel's place): an atlas of its slices (drivers/gles3/effects/fellow_volumetric_fog.h), on the
// eleventh unit from the top (the scene's). The block's three vectors (FellowCompatibilityWind::Block's volumetric_fog).
uniform highp vec4 fellow_vfog0;
uniform highp vec4 fellow_vfog1;
uniform highp vec4 fellow_vfog2;
uniform highp sampler2D fellow_vfog; // texunit:-1035
#endif

#ifdef FELLOW_RAINBOW
// FellowEngine (milestone 418, decision 0575): the rainbow over the sky (FellowRain3D's, decision 0134), as the scene
// shader adds it (rain all the way): the point opposite the sun (world space) with ln 2 / the distance, the light, and the
// bows' table on the fourteenth unit from the top.
uniform highp vec4 fellow_rainbow0;
uniform highp vec4 fellow_rainbow1;
uniform highp sampler2D fellow_rainbow_table; // texunit:-1038
#endif

/* clang-format off */

#ifdef MATERIAL_UNIFORMS_USED
layout(std140) uniform MaterialUniforms{ //ubo:3

#MATERIAL_UNIFORMS

};
#endif
/* clang-format on */
#ifdef FELLOW_LINEAR_SKY
// FellowEngine (milestone 417, decision 0574): a source_color texture's texel decoded from sRGB to linear light, exactly,
// as the other renderers' sRGB views return it (the material's code calls it round each sampling of such a texture).
vec4 fellow_srgb_texel(vec4 p_texel) {
	vec3 c = p_texel.rgb;
	return vec4(mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c)), p_texel.a);
}
#endif

#GLOBALS

#ifdef USE_CUBEMAP_PASS
#define AT_CUBEMAP_PASS true
#else
#define AT_CUBEMAP_PASS false
#endif

#ifdef USE_HALF_RES_PASS
#define AT_HALF_RES_PASS true
#else
#define AT_HALF_RES_PASS false
#endif

#ifdef USE_QUARTER_RES_PASS
#define AT_QUARTER_RES_PASS true
#else
#define AT_QUARTER_RES_PASS false
#endif

#ifdef USE_MULTIVIEW
layout(std140) uniform MultiviewData { // ubo:12
	highp mat4 projection_matrix_view[MAX_VIEWS];
	highp mat4 inv_projection_matrix_view[MAX_VIEWS];
	highp vec4 eye_offset[MAX_VIEWS];
}
multiview_data;
#endif

layout(location = 0) out vec4 frag_color;

#ifdef USE_DEBANDING
// https://www.iryoku.com/next-generation-post-processing-in-call-of-duty-advanced-warfare
vec3 interleaved_gradient_noise(vec2 pos) {
	const vec3 magic = vec3(0.06711056f, 0.00583715f, 52.9829189f);
	float res = fract(magic.z * fract(dot(pos, magic.xy))) * 2.0 - 1.0;
	return vec3(res, -res, res) / 255.0;
}
#endif

#if !defined(DISABLE_FOG)
vec4 fog_process(vec3 view, vec3 sky_color) {
	vec3 fog_color = mix(fog_light_color.rgb, sky_color, fog_aerial_perspective);

	if (fog_sun_scatter > 0.001) {
		vec4 sun_scatter = vec4(0.0);
		float sun_total = 0.0;
		for (uint i = 0u; i < directional_light_count; i++) {
			vec3 light_color = srgb_to_linear(directional_lights.data[i].color_size.xyz) * directional_lights.data[i].direction_energy.w;
			float light_amount = pow(max(dot(view, directional_lights.data[i].direction_energy.xyz), 0.0), 8.0) * M_PI;
			fog_color += light_color * light_amount * fog_sun_scatter;
		}
	}

	return vec4(fog_color, 1.0);
}
#endif // !DISABLE_FOG

// Eberly approximations from https://seblagarde.wordpress.com/2014/12/01/inverse-trigonometric-functions-gpu-optimization-for-amd-gcn-architecture/.
// input [-1, 1] and output [0, PI]
float acos_approx(float p_x) {
	float x = abs(p_x);
	float res = -0.156583f * x + (M_PI / 2.0);
	res *= sqrt(1.0f - x);
	return (p_x >= 0.0) ? res : M_PI - res;
}

// Based on https://math.stackexchange.com/questions/1098487/atan2-faster-approximation
// but using the Eberly coefficients from https://seblagarde.wordpress.com/2014/12/01/inverse-trigonometric-functions-gpu-optimization-for-amd-gcn-architecture/.
float atan2_approx(float y, float x) {
	float a = min(abs(x), abs(y)) / max(abs(x), abs(y));
	float s = a * a;
	float poly = 0.0872929f;
	poly = -0.301895f + poly * s;
	poly = 1.0f + poly * s;
	poly = poly * a;

	float r = abs(y) > abs(x) ? (M_PI / 2.0) - poly : poly;
	r = x < 0.0 ? M_PI - r : r;
	r = y < 0.0 ? -r : r;

	return r;
}

void main() {
	vec3 cube_normal;
#ifdef USE_MULTIVIEW
	// In multiview our projection matrices will contain positional and rotational offsets that we need to properly unproject.
	vec4 unproject = vec4(uv_interp.xy, -1.0, 1.0); // unproject at the far plane
	vec4 unprojected = multiview_data.inv_projection_matrix_view[ViewIndex] * unproject;
	cube_normal = unprojected.xyz / unprojected.w;

	// Unproject will give us the position between the eyes, need to re-offset.
	cube_normal += multiview_data.eye_offset[ViewIndex].xyz;
#else
	cube_normal.z = -1.0;
	cube_normal.x = (uv_interp.x + projection.x) / projection.y;
	cube_normal.y = (uv_interp.y + projection.z) / projection.w;
#endif
	cube_normal = mat3(orientation) * cube_normal;
	cube_normal = normalize(cube_normal);

	vec2 uv = gl_FragCoord.xy; // uv_interp * 0.5 + 0.5;

	vec2 panorama_coords = vec2(atan2_approx(cube_normal.x, -cube_normal.z), acos_approx(cube_normal.y));

	if (panorama_coords.x < 0.0) {
		panorama_coords.x += M_PI * 2.0;
	}

	panorama_coords /= vec2(M_PI * 2.0, M_PI);

	vec3 color = vec3(0.0, 0.0, 0.0);
	float alpha = 1.0; // Only available to subpasses
	vec4 half_res_color = vec4(1.0);
	vec4 quarter_res_color = vec4(1.0);
	vec4 custom_fog = vec4(0.0);

#ifdef USE_CUBEMAP_PASS
#ifdef USES_HALF_RES_COLOR
	half_res_color = texture(half_res, cube_normal);
#endif
#ifdef USES_QUARTER_RES_COLOR
	quarter_res_color = texture(quarter_res, cube_normal);
#endif
#else
#ifdef USES_HALF_RES_COLOR
#ifdef USE_MULTIVIEW
	half_res_color = textureLod(half_res, vec3(uv, ViewIndex), 0.0);
#else
	half_res_color = textureLod(half_res, uv, 0.0);
#endif
#endif
#ifdef USES_QUARTER_RES_COLOR
#ifdef USE_MULTIVIEW
	quarter_res_color = textureLod(quarter_res, vec3(uv, ViewIndex), 0.0);
#else
	quarter_res_color = textureLod(quarter_res, uv, 0.0);
#endif
#endif
#endif

	{
#CODE : SKY
	}

	color *= sky_energy_multiplier;

#ifndef FELLOW_LINEAR_SKY // (FellowEngine, milestone 417: the sky's code works in linear light already)
	// Convert to Linear for tonemapping so color matches scene shader better
	color = srgb_to_linear(color);
#endif

#if !defined(DISABLE_FOG) && !defined(USE_CUBEMAP_PASS)

	// Draw "fixed" fog before volumetric fog to ensure volumetric fog can appear in front of the sky.
	if (fog_enabled) {
		vec4 fog = fog_process(cube_normal, color.rgb);
		color.rgb = mix(color.rgb, fog.rgb, fog.a * fog_sky_affect);
	}

#ifdef FELLOW_VOLUMETRIC_FOG
	{
		// The last slice, at the pixel's place on the screen (0 at the top: the frame is drawn upside down unless
		// fellow_vfog0.z says otherwise), blended as Forward+'s sky blends it.
		highp vec2 screen = vec2(uv_interp.x, fellow_vfog0.z > 0.5 ? -uv_interp.y : uv_interp.y) * 0.5 + 0.5;
		highp vec2 texel = clamp(screen * fellow_vfog1.xy, vec2(0.5), fellow_vfog1.xy - 0.5);
		highp float last = fellow_vfog1.z - 1.0;
		highp vec2 tile = vec2(mod(last, fellow_vfog1.w), floor(last / fellow_vfog1.w));
		vec4 vfog = textureLod(fellow_vfog, (tile * fellow_vfog1.xy + texel) * fellow_vfog2.xy, 0.0);
		color.rgb = mix(color.rgb, color.rgb * vfog.a + vfog.rgb, fellow_vfog0.w);
	}
#endif

	if (custom_fog.a > 0.0) {
		color.rgb = mix(color.rgb, custom_fog.rgb, custom_fog.a);
	}

#endif // DISABLE_FOG

#ifdef FELLOW_RAINBOW
	// FellowEngine (milestone 418): the bows, also over a sky without fog, as the other renderers add them after the sky.
	{
		float theta = degrees(acos(clamp(dot(cube_normal, fellow_rainbow0.xyz), -1.0, 1.0)));
		if (theta > 30.0 && theta < 60.0) {
			vec3 bow = textureLod(fellow_rainbow_table, vec2((theta - 30.0) / 30.0, 0.5), 0.0).rgb;
			bow *= smoothstep(30.0, 34.0, theta) * smoothstep(60.0, 56.0, theta);
			color.rgb += bow * fellow_rainbow1.rgb;
		}
	}
#endif

#if defined(USE_DEBANDING) && defined(FELLOW_SKY_DEBANDING)
	// FellowEngine (milestone 427, decision 0585): the debanding noise added to the sky's light, before the exposure and
	// the tone mapping, as the other renderers add it (into their linear colour buffer and radiance): the same noise at
	// the same pixels. Stock adds it after the encoding, a third as strong in the dark.
	color += interleaved_gradient_noise(gl_FragCoord.xy);
#endif
	color *= exposure;
#ifdef APPLY_TONEMAPPING
	color = apply_tonemapping(color);
#endif
#if (defined(FELLOW_LINEAR_RADIANCE) && defined(USE_CUBEMAP_PASS)) || defined(FELLOW_LINEAR_OUTPUT)
	// FellowEngine (milestone 405, decision 0562): the radiance cubemap in linear light (half float), as the other
	// renderers keep it; the scene shader reads it as it is. (Milestone 406, decision 0563: a reflection probe's face
	// too.)
#else
	color = linear_to_srgb(color);
#endif

	frag_color.rgb = color * luminance_multiplier;
	frag_color.a = alpha;

#if defined(USE_DEBANDING) && !(defined(FELLOW_LINEAR_RADIANCE) && defined(USE_CUBEMAP_PASS)) && !defined(FELLOW_LINEAR_OUTPUT) && !defined(FELLOW_SKY_DEBANDING)
	frag_color.rgb += interleaved_gradient_noise(gl_FragCoord.xy) * sky_energy_multiplier * luminance_multiplier;
#endif
}
