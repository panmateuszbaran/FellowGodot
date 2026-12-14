/* clang-format off */
#[modes]

mode_horizontal = #define MODE_HORIZONTAL
mode_vertical = #define MODE_VERTICAL

#[specializations]

FIRST_PASS = false

#[vertex]

layout(location = 0) in vec2 vertex_attrib;

/* clang-format on */

void main() {
	gl_Position = vec4(vertex_attrib, 1.0, 1.0);
}

/* clang-format off */
#[fragment]
/* clang-format on */

// FellowEngine (milestone 426, decision 0584): one level of the glow as the other renderers make it (copy.glsl's
// MODE_GAUSSIAN_GLOW on Forward+), in two passes: a 9-tap Gaussian across a row of the source's bilinear samples at this
// level's pixels, then down the column. The first level reads the scene (encoded to sRGB by this renderer, times its
// luminance multiplier, decoded here texel by texel before they are weighed), weighs each sample down by its luminance
// against fireflies, and keeps what passes the HDR threshold.

#include "../tonemap_inc.glsl"

uniform highp sampler2D source; // texunit:0

// (this level's size in pixels)
uniform highp vec2 dest_size;
// (the source's (the scene's, or the level above's), in its level's pixels)
uniform highp vec2 source_size;
// (the source's level (0: the scene))
uniform highp float source_lod;
uniform highp float luminance_multiplier;
uniform highp float luminance_cap;
uniform highp float strength;
uniform highp float hdr_threshold;
uniform highp float hdr_scale;
uniform highp float bloom;

layout(location = 0) out highp vec4 frag_color;

const float kernel[5] = float[5](0.2024, 0.1790, 0.1240, 0.0672, 0.0285);

#ifdef MODE_HORIZONTAL
#ifdef FIRST_PASS
vec3 scene_texel(ivec2 p_texel) {
	ivec2 size = ivec2(source_size);
	vec3 c = texelFetch(source, clamp(p_texel, ivec2(0), size - 1), 0).rgb;
	return srgb_to_linear(max(c / luminance_multiplier, vec3(0.0)));
}
#endif

// The source's bilinear sample at this level's pixel coordinate p (the centre of a pixel at .5), the UV clamped to the
// centres of the edge pixels as Forward+ clamps it.
vec4 source_sample(vec2 p) {
	vec2 uv = clamp(p / dest_size, 0.5 / dest_size, 1.0 - 0.5 / dest_size);
#ifdef FIRST_PASS
	// The scene's texels decoded to linear light, then filtered (Forward+ filters its linear colour buffer).
	vec2 t = uv * source_size - 0.5;
	vec2 f = fract(t);
	ivec2 i = ivec2(floor(t));
	vec3 c = mix(mix(scene_texel(i), scene_texel(i + ivec2(1, 0)), f.x), mix(scene_texel(i + ivec2(0, 1)), scene_texel(i + ivec2(1, 1)), f.x), f.y);
	// Tone mapped to weigh down fireflies: https://graphicrants.blogspot.com/2013/12/tone-mapping.html
	c /= 1.0 + dot(c, vec3(0.299, 0.587, 0.114) / max(luminance_cap, 6.0));
	return vec4(c, 1.0);
#else
	return textureLod(source, uv, source_lod);
#endif
}
#endif

void main() {
	highp vec2 p = gl_FragCoord.xy;
#ifdef MODE_HORIZONTAL
	vec4 color = source_sample(p) * kernel[0];
	for (int i = 1; i < 5; i++) {
		color += source_sample(p + vec2(float(i), 0.0)) * kernel[i];
		color += source_sample(p - vec2(float(i), 0.0)) * kernel[i];
	}
	frag_color = color;
#else
	// Down the column of the horizontal pass's results at this level (source_lod: its level in that texture).
	int lod = int(source_lod);
	ivec2 size = ivec2(dest_size);
	ivec2 q = ivec2(p);
	vec4 color = texelFetch(source, q, lod) * kernel[0];
	for (int j = 1; j < 5; j++) {
		color += texelFetch(source, ivec2(q.x, min(q.y + j, size.y - 1)), lod) * kernel[j];
		color += texelFetch(source, ivec2(q.x, max(q.y - j, 0)), lod) * kernel[j];
	}
#ifdef FIRST_PASS
	// The firefly weighing undone.
	color /= 1.0 - dot(color.rgb, vec3(0.299, 0.587, 0.114) / max(luminance_cap, 6.0));
#endif
	color *= strength;
#ifdef FIRST_PASS
	// (The exposure is in the scene already: this renderer applies it in its draws.)
	float luminance = max(color.r, max(color.g, color.b));
	float feedback = max(smoothstep(hdr_threshold, hdr_threshold + hdr_scale, luminance), bloom);
	color = min(color * feedback, vec4(luminance_cap));
#endif
	frag_color = vec4(color.rgb, 1.0);
#endif
}
