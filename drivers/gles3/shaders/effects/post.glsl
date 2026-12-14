/* clang-format off */
#[modes]
mode_default =

#[specializations]

USE_MULTIVIEW = false
USE_GLOW = false
USE_LUMINANCE_MULTIPLIER = false
USE_BCS = false
USE_COLOR_CORRECTION = false
USE_1D_LUT = false
USE_SSAO_ABYSS = false
USE_SSAO_LOW = false
USE_SSAO_MED = false
USE_SSAO_HIGH = false
USE_SSAO_MEGA = false
FELLOW_GLOW = false
FELLOW_GLOW_BICUBIC = false
FELLOW_GLOW_MAP = false

#[vertex]
layout(location = 0) in vec2 vertex_attrib;

/* clang-format on */

out vec2 uv_interp;

void main() {
	uv_interp = vertex_attrib * 0.5 + 0.5;
	gl_Position = vec4(vertex_attrib, 1.0, 1.0);
}

/* clang-format off */
#[fragment]
/* clang-format on */

// If we reach this code, we always tonemap.
#define APPLY_TONEMAPPING

#include "../tonemap_inc.glsl"

#ifdef USE_MULTIVIEW
uniform sampler2DArray source_color; // texunit:0
#else
uniform sampler2D source_color; // texunit:0
#endif // USE_MULTIVIEW

uniform float view;
uniform float luminance_multiplier;

#ifdef FELLOW_GLOW
// FellowEngine (milestone 426, decision 0584): the glow as the other renderers apply it (tonemap.glsl): the levels the
// environment weighs (drivers/gles3/effects/fellow_glow.h: the mip levels of one texture, level 0 at half the scene's
// size), summed, then blended with the environment's blend mode in linear light, before the tone mapping (soft light
// after it).
uniform highp sampler2D fellow_glow; // texunit:1
// (levels 0-3)
uniform highp vec4 fellow_glow_weights_a;
// (levels 4-6, -)
uniform highp vec4 fellow_glow_weights_b;
// (intensity (the mix's amount with the mix mode), blend mode, white, glow map strength)
uniform highp vec4 fellow_glow_params;
// (level 0's size)
uniform highp vec2 fellow_glow_size;
#ifdef FELLOW_GLOW_MAP
uniform sampler2D fellow_glow_map; // texunit:4
#endif

#ifdef FELLOW_GLOW_BICUBIC
// The B-spline's basis, amplitudes and offsets (tonemap.glsl's).
float fellow_w0(float a) {
	return (1.0 / 6.0) * (a * (a * (-a + 3.0) - 3.0) + 1.0);
}
float fellow_w1(float a) {
	return (1.0 / 6.0) * (a * a * (3.0 * a - 6.0) + 4.0);
}
float fellow_w2(float a) {
	return (1.0 / 6.0) * (a * (a * (-3.0 * a + 3.0) + 3.0) + 1.0);
}
float fellow_w3(float a) {
	return (1.0 / 6.0) * (a * a * a);
}
float fellow_g0(float a) {
	return fellow_w0(a) + fellow_w1(a);
}
float fellow_g1(float a) {
	return fellow_w2(a) + fellow_w3(a);
}
float fellow_h0(float a) {
	return -1.0 + fellow_w1(a) / (fellow_w0(a) + fellow_w1(a));
}
float fellow_h1(float a) {
	return 1.0 + fellow_w3(a) / (fellow_w2(a) + fellow_w3(a));
}

vec3 fellow_glow_level(vec2 uv, int p_lod) {
	float lod = float(p_lod);
	vec2 tex_size = max(floor(fellow_glow_size / exp2(lod)), vec2(1.0));
	vec2 pixel_size = vec2(1.0) / tex_size;
	uv = uv * tex_size + vec2(0.5);
	vec2 iuv = floor(uv);
	vec2 fuv = fract(uv);
	float g0x = fellow_g0(fuv.x);
	float g1x = fellow_g1(fuv.x);
	float h0x = fellow_h0(fuv.x);
	float h1x = fellow_h1(fuv.x);
	float h0y = fellow_h0(fuv.y);
	float h1y = fellow_h1(fuv.y);
	vec2 p0 = (vec2(iuv.x + h0x, iuv.y + h0y) - vec2(0.5)) * pixel_size;
	vec2 p1 = (vec2(iuv.x + h1x, iuv.y + h0y) - vec2(0.5)) * pixel_size;
	vec2 p2 = (vec2(iuv.x + h0x, iuv.y + h1y) - vec2(0.5)) * pixel_size;
	vec2 p3 = (vec2(iuv.x + h1x, iuv.y + h1y) - vec2(0.5)) * pixel_size;
	return ((fellow_g0(fuv.y) * (g0x * textureLod(fellow_glow, p0, lod) + g1x * textureLod(fellow_glow, p1, lod))) +
			(fellow_g1(fuv.y) * (g0x * textureLod(fellow_glow, p2, lod) + g1x * textureLod(fellow_glow, p3, lod))))
			.rgb;
}
#else
vec3 fellow_glow_level(vec2 uv, int p_lod) {
	return textureLod(fellow_glow, uv, float(p_lod)).rgb;
}
#endif

vec3 fellow_gather_glow(vec2 uv) {
	vec3 glow = vec3(0.0);
	if (fellow_glow_weights_a.x > 0.0001) {
		glow += fellow_glow_level(uv, 0) * fellow_glow_weights_a.x;
	}
	if (fellow_glow_weights_a.y > 0.0001) {
		glow += fellow_glow_level(uv, 1) * fellow_glow_weights_a.y;
	}
	if (fellow_glow_weights_a.z > 0.0001) {
		glow += fellow_glow_level(uv, 2) * fellow_glow_weights_a.z;
	}
	if (fellow_glow_weights_a.w > 0.0001) {
		glow += fellow_glow_level(uv, 3) * fellow_glow_weights_a.w;
	}
	if (fellow_glow_weights_b.x > 0.0001) {
		glow += fellow_glow_level(uv, 4) * fellow_glow_weights_b.x;
	}
	if (fellow_glow_weights_b.y > 0.0001) {
		glow += fellow_glow_level(uv, 5) * fellow_glow_weights_b.y;
	}
	if (fellow_glow_weights_b.z > 0.0001) {
		glow += fellow_glow_level(uv, 6) * fellow_glow_weights_b.z;
	}
	glow *= fellow_glow_params.x;
#ifdef FELLOW_GLOW_MAP
	glow = mix(glow, texture(fellow_glow_map, uv).rgb * glow, fellow_glow_params.w);
#endif
	return glow;
}

// tonemap.glsl's apply_glow(): add (0), screen (1), soft light (2), replace (3); the mix (4) is the caller's.
vec3 fellow_apply_glow(vec3 color, vec3 glow, float white) {
	int mode = int(fellow_glow_params.y + 0.5);
	if (mode == 0) {
		return color + glow;
	} else if (mode == 1) {
		glow = clamp(glow, 0.0, white);
		return color + glow - (color * glow / white);
	} else if (mode == 2) {
		glow = clamp(glow, 0.0, 1.0);
		color.r = color.r > 1.0 ? color.r : color.r + glow.r * ((color.r <= 0.25 ? ((16.0 * color.r - 12.0) * color.r + 4.0) * color.r : sqrt(color.r)) - color.r);
		color.g = color.g > 1.0 ? color.g : color.g + glow.g * ((color.g <= 0.25 ? ((16.0 * color.g - 12.0) * color.g + 4.0) * color.g : sqrt(color.g)) - color.g);
		color.b = color.b > 1.0 ? color.b : color.b + glow.b * ((color.b <= 0.25 ? ((16.0 * color.b - 12.0) * color.b + 4.0) * color.b : sqrt(color.b)) - color.b);
		return color;
	}
	return glow;
}
#endif // FELLOW_GLOW

#ifdef USE_GLOW
uniform sampler2D glow_color; // texunit:1
uniform vec2 pixel_size;
uniform float glow_intensity;
uniform float srgb_white;

vec4 get_glow_color(vec2 uv) {
	vec2 half_pixel = pixel_size * 0.5;

	vec4 color = textureLod(glow_color, uv + vec2(-half_pixel.x * 2.0, 0.0), 0.0);
	color += textureLod(glow_color, uv + vec2(-half_pixel.x, half_pixel.y), 0.0) * 2.0;
	color += textureLod(glow_color, uv + vec2(0.0, half_pixel.y * 2.0), 0.0);
	color += textureLod(glow_color, uv + vec2(half_pixel.x, half_pixel.y), 0.0) * 2.0;
	color += textureLod(glow_color, uv + vec2(half_pixel.x * 2.0, 0.0), 0.0);
	color += textureLod(glow_color, uv + vec2(half_pixel.x, -half_pixel.y), 0.0) * 2.0;
	color += textureLod(glow_color, uv + vec2(0.0, -half_pixel.y * 2.0), 0.0);
	color += textureLod(glow_color, uv + vec2(-half_pixel.x, -half_pixel.y), 0.0) * 2.0;

#ifdef USE_LUMINANCE_MULTIPLIER
	color = color / luminance_multiplier;
#endif

	return color / 12.0;
}
#endif // USE_GLOW

#ifdef USE_COLOR_CORRECTION
#ifdef USE_1D_LUT
uniform sampler2D source_color_correction; //texunit:2

vec3 apply_color_correction(vec3 color) {
	color.r = texture(source_color_correction, vec2(color.r, 0.0f)).r;
	color.g = texture(source_color_correction, vec2(color.g, 0.0f)).g;
	color.b = texture(source_color_correction, vec2(color.b, 0.0f)).b;
	return color;
}
#else
uniform sampler3D source_color_correction; //texunit:2

vec3 apply_color_correction(vec3 color) {
	return textureLod(source_color_correction, color, 0.0).rgb;
}
#endif // USE_1D_LUT
#endif // USE_COLOR_CORRECTION

#if defined(USE_SSAO_ABYSS) || defined(USE_SSAO_LOW) || defined(USE_SSAO_MED) || defined(USE_SSAO_HIGH) || defined(USE_SSAO_MEGA)
#define USE_SOME_SSAO
uniform float ssao_intensity;
uniform float ssao_radius_frac;
uniform vec2 ssao_prn_UV;
#ifdef USE_MULTIVIEW
// VR will have 2 depth buffers.
uniform sampler2DArray depth_buffer_array; // texunit:3
#else
uniform sampler2D depth_buffer; // texunit:3
#endif
#if defined(USE_SSAO_ABYSS)
// Use the tiny 2-sample version.
#include "../s4ao_micro_inc.glsl"
#elif defined(USE_SSAO_HIGH) || defined(USE_SSAO_MEGA)
// Use the rings version for the higher qualities.
#include "../s4ao_mega_inc.glsl"
#else
// Use the more generic NxN grid version.
#include "../s4ao_inc.glsl"
#endif
#endif

in vec2 uv_interp;

layout(location = 0) out vec4 frag_color;

void main() {
#ifdef USE_MULTIVIEW
	vec4 color = texture(source_color, vec3(uv_interp, view));
#else
	vec4 color = texture(source_color, uv_interp);
#endif

#ifdef USE_LUMINANCE_MULTIPLIER
	color = color / luminance_multiplier;
#endif

#ifdef USE_GLOW
	// Glow blending is performed before srgb_to_linear because
	// the glow texture was created from a nonlinear sRGB-encoded
	// scene, so it only makes sense to add this glow to an equally
	// nonlinear sRGB-encoded scene.

	vec4 glow = get_glow_color(uv_interp) * glow_intensity;

	// Glow always uses the screen blend mode in the Compatibility renderer:

	// Glow cannot be above 1.0 after normalizing and should be non-negative
	// to produce expected results. It is possible that glow can be negative
	// if negative lights were used in the scene.
	// We clamp to srgb_white because glow will be normalized to this range.
	// Note: srgb_white cannot be smaller than the maximum output value (1.0).
	glow.rgb = clamp(glow.rgb, 0.0, srgb_white);

	// Normalize to srgb_white range.
	//glow.rgb /= srgb_white;
	//color.rgb /= srgb_white;
	//color.rgb = (color.rgb + glow.rgb) - (color.rgb * glow.rgb);
	// Expand back to original range.
	//color.rgb *= srgb_white;

	// The following is a mathematically simplified version of the above.
	color.rgb = color.rgb + glow.rgb - (color.rgb * glow.rgb / srgb_white);
#endif // USE_GLOW

	color.rgb = srgb_to_linear(color.rgb);

#if defined(USE_SOME_SSAO)
	// Putting SSAO after the conversion to linear color, though it might be better before the glow.
	color.rgb *= s4ao(uv_interp); // The USE_SSAO_X controls the number of samples.
#endif

#ifdef FELLOW_GLOW
	// (Milestone 426: in linear light, as on the other renderers; the scene's exposure is in it already.)
	vec3 fellow_glow_value = fellow_gather_glow(uv_interp);
	if (int(fellow_glow_params.y + 0.5) == 4) {
		color.rgb = color.rgb * (1.0 - fellow_glow_params.x) + fellow_glow_value;
	} else if (int(fellow_glow_params.y + 0.5) != 2) {
		color.rgb = fellow_apply_glow(color.rgb, fellow_glow_value, fellow_glow_params.z);
	}
#endif

	color.rgb = apply_tonemapping(color.rgb);

#ifdef FELLOW_GLOW
	if (int(fellow_glow_params.y + 0.5) == 2) {
		// Soft light after the tone mapping, the glow tone mapped too.
		color.rgb = fellow_apply_glow(color.rgb, apply_tonemapping(fellow_glow_value), fellow_glow_params.z);
	}
#endif

#ifdef USE_BCS
	// Apply brightness:
	// Apply to relative luminance. This ensures that the hue and saturation of
	// colors is not affected by the adjustment, but requires the multiplication
	// to be performed on linear-encoded values.
	color.rgb = color.rgb * brightness;

	color.rgb = linear_to_srgb(color.rgb);

	// Apply contrast:
	// By applying contrast to RGB values that are perceptually uniform (nonlinear),
	// the darkest values are not hard-clipped as badly, which produces a
	// higher quality contrast adjustment and maintains compatibility with
	// existing projects.
	color.rgb = mix(vec3(0.5), color.rgb, contrast);

	// Apply saturation:
	// By applying saturation adjustment to nonlinear sRGB-encoded values with
	// even weights the preceived brightness of blues are affected, but this
	// maintains compatibility with existing projects.
	color.rgb = mix(vec3(dot(vec3(1.0), color.rgb) * (1.0 / 3.0)), color.rgb, saturation);
#else
	color.rgb = linear_to_srgb(color.rgb);
#endif // USE_BCS

#ifdef USE_COLOR_CORRECTION
	color.rgb = apply_color_correction(color.rgb);
#endif

	frag_color = color;
}
