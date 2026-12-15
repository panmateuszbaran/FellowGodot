/* clang-format off */
#[modes]

mode_default =
mode_tonemap = #define APPLY_TONEMAPPING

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

// FellowEngine (milestone 420, decision 0578): the Compatibility renderer's screen texture with the scene's light
// before tone mapping (drivers/gles3/effects/fellow_hdr_screen.h), as the other renderers' holds it. The copy of the
// picture as shown is decoded, its tone mapping undone (the scene shader's, mode_tonemap: the environment's effects
// applied in the draws) and the exposure divided out, and the result encoded again as sRGB, the colour space in which
// this renderer takes a material's ALBEDO and EMISSION (with its linear materials, milestone 421, left linear). The
// inverse tone mappers are fellow_untonemap_inc.glsl's (milestone 430); what the picture clipped at white stays at the
// tone mapper's brightest invertible value.

uniform highp sampler2D source; // texunit:0
uniform highp float luminance_multiplier;
uniform highp float inv_luminance_multiplier;

layout(location = 0) out vec4 frag_color;

// The inverse of linear_to_srgb()'s curve.
vec3 fellow_srgb_decode(vec3 c) {
#ifdef FELLOW_EXACT_SRGB
	return srgb_to_linear(c); // (milestone 425: the exact curve both ways)
#else
	return pow((max(c, vec3(0.0)) + vec3(0.055)) / 1.055, vec3(2.4));
#endif
}

#ifdef APPLY_TONEMAPPING
#include "../fellow_untonemap_inc.glsl"
#endif

void main() {
	vec4 shown = texelFetch(source, ivec2(gl_FragCoord.xy), 0);
	vec3 color = fellow_srgb_decode(shown.rgb * inv_luminance_multiplier);
#ifdef APPLY_TONEMAPPING
	color = fellow_untonemap(color);
#endif
	color /= max(exposure, 1e-6);
#ifndef FELLOW_LINEAR_MATERIALS
	color = linear_to_srgb(color);
#endif
	// The luminance multiplier put back: the scene shader's reads of the screen texture divide it out (the shader
	// compiler's apply_luminance_multiplier).
	frag_color = vec4(color * luminance_multiplier, shown.a);
}
