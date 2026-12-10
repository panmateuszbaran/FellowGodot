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

// FellowEngine (milestone 402, decision 0559): the Compatibility renderer's opaque pass resolved where lights after a
// draw's first added their light (drivers/gles3/effects/fellow_light_accum.h): the accumulated light in linear light
// (exposed: the base pass's and every light's) tone mapped and encoded once, as the scene shader does a single pass's.
// Elsewhere (alpha 0) the pass's own picture is kept.

uniform highp sampler2D accum; // texunit:0
uniform highp float luminance_multiplier;

layout(location = 0) out vec4 frag_color;

void main() {
	vec4 light = texelFetch(accum, ivec2(gl_FragCoord.xy), 0);
	if (light.a < 0.5) {
		discard;
	}
	vec3 color = light.rgb;
#ifdef APPLY_TONEMAPPING
	color = apply_tonemapping(color);
#endif
	frag_color = vec4(linear_to_srgb(color) * luminance_multiplier, 1.0);
}
