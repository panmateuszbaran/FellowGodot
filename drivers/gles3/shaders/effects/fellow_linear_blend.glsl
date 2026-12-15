/* clang-format off */
#[modes]

mode_to_linear = #define TO_LINEAR
mode_to_linear_tonemap = #define TO_LINEAR \n#define APPLY_TONEMAPPING
mode_resolve =
mode_resolve_tonemap = #define APPLY_TONEMAPPING

#[specializations]

#[vertex]

layout(location = 0) in vec2 vertex_attrib;

/* clang-format on */

void main() {
	gl_Position = vec4(vertex_attrib, 0.0, 1.0);
}

/* clang-format off */
#[fragment]

/* clang-format on */

#include "../tonemap_inc.glsl"
#ifdef APPLY_TONEMAPPING
#include "../fellow_untonemap_inc.glsl"
#endif

// FellowEngine (milestone 430, decision 0588): the Compatibility renderer's transparent pass blended in linear light
// (drivers/gles3/effects/fellow_linear_blend.h).
// * TO_LINEAR: the picture before the pass (as shown: tone mapped, mode_to_linear_tonemap, and encoded) decoded and its
//   tone mapping undone, into the half-float target the pass then draws into in linear light, exposed, as the scene
//   shader's light is before its tone mapping; and into a second target, kept as it is.
// * Resolve: where the pass changed the target, it is tone mapped and encoded into the picture as the scene shader would
//   have; elsewhere the picture keeps its own pixel.

// The picture as shown (TO_LINEAR); the pass's target (the resolve).
uniform highp sampler2D source; // texunit:0
// The target as TO_LINEAR wrote it, before the pass (the resolve).
uniform highp sampler2D before; // texunit:1
uniform highp float luminance_multiplier;
uniform highp float inv_luminance_multiplier;

layout(location = 0) out vec4 frag_color;
#ifdef TO_LINEAR
layout(location = 1) out vec4 frag_before;
#endif

#ifdef TO_LINEAR
// The inverse of linear_to_srgb()'s curve.
vec3 fellow_srgb_decode(vec3 c) {
#ifdef FELLOW_EXACT_SRGB
	return srgb_to_linear(c);
#else
	return pow((max(c, vec3(0.0)) + vec3(0.055)) / 1.055, vec3(2.4));
#endif
}
#endif

void main() {
	ivec2 p = ivec2(gl_FragCoord.xy);
#ifdef TO_LINEAR
	vec4 shown = texelFetch(source, p, 0);
	vec3 color = fellow_srgb_decode(shown.rgb * inv_luminance_multiplier);
#ifdef APPLY_TONEMAPPING
	color = fellow_untonemap(color);
#endif
	// (the luminance multiplier kept, as the scene shader's output has it)
	frag_color = vec4(color * luminance_multiplier, shown.a);
	frag_before = frag_color;
#else
	vec4 light = texelFetch(source, p, 0);
	if (light == texelFetch(before, p, 0)) {
		discard; // (no transparent draw changed it)
	}
	vec3 color = light.rgb * inv_luminance_multiplier;
#ifdef APPLY_TONEMAPPING
	color = apply_tonemapping(color);
#endif
	frag_color = vec4(linear_to_srgb(color) * luminance_multiplier, light.a);
#endif
}
