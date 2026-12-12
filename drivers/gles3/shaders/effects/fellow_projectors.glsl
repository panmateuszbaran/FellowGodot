/* clang-format off */
#[modes]

mode_default =
mode_blur = #define MODE_BLUR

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

// FellowEngine's light textures on the Compatibility renderer (drivers/gles3/effects/fellow_projectors.h).
// mode_default (milestone 399, decision 0556): a light's projector or (milestone 400, decision 0557) an area light's
// texture copied into its layer of the renderer's array, level 0, over the whole layer. A projector is copied as stored
// (sRGB-encoded, as the RenderingDevice renderers' decal atlas holds it); one larger than the layer is averaged over its
// texels. An area texture's level 0 is decoded to linear, texel by texel before the filtering, as their copy through the
// texture's sRGB view; its first blur's source is copied as stored.
// mode_blur (milestone 400): an area texture's next mip level as stored, the level above (bound alone) through a 7 x 7
// Gaussian at the new level's texels, with the weights of their blur (SIGMA2: 0.214607, 0.189879, 0.131514, 0.071303);
// or (w: 1) a level decoded texel by texel into the array, as their copy into the atlas decodes it.

// Default: x, y: 1 / the layer's size; z: the taps a side; w: 1 decodes. Blur: x, y: 1 / the level's size; z: the layer;
// w: 1 decodes. params2 (milestone 411, decision 0568), x: above 0, a light function's mip level copied texel for texel
// from the source's own level of that size (its mip levels as the other renderers read them: averaged as stored, then
// decoded), decoded where w says so. (The builder reads these lines: no comments on them.)
uniform highp vec4 params;
uniform highp vec4 params2;
#ifdef MODE_BLUR
uniform highp sampler2DArray source_array; // texunit:1
#else
uniform highp sampler2D source; // texunit:0
#endif

layout(location = 0) out highp vec4 frag_color;

#ifndef MODE_BLUR
vec4 decode_texel(ivec2 p_texel, ivec2 p_size) {
	vec4 c = texelFetch(source, clamp(p_texel, ivec2(0), p_size - 1), int(params2.x));
	c.rgb = mix(c.rgb / 12.92, pow((c.rgb + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c.rgb));
	return c;
}
#endif

void main() {
	highp vec2 uv = gl_FragCoord.xy * params.xy;
#ifdef MODE_BLUR
	if (params.w > 0.5) {
		vec4 c = texelFetch(source_array, ivec3(ivec2(gl_FragCoord.xy), int(params.z)), 0);
		c.rgb = mix(c.rgb / 12.92, pow((c.rgb + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c.rgb));
		frag_color = c;
		return;
	}
	const float k[4] = float[4](0.214607, 0.189879, 0.131514, 0.071303);
	vec4 sum = vec4(0.0);
	for (int j = -3; j <= 3; j++) {
		for (int i = -3; i <= 3; i++) {
			highp vec2 p = clamp(uv + vec2(float(i), float(j)) * params.xy, 0.5 * params.xy, 1.0 - 0.5 * params.xy);
			sum += (k[abs(i)] * k[abs(j)]) * textureLod(source_array, vec3(p, params.z), 0.0);
		}
	}
	frag_color = sum;
#else
	if (params2.x > 0.5) {
		// A mip level, texel for texel (milestone 411).
		ivec2 size = textureSize(source, int(params2.x));
		frag_color = params.w > 0.5 ? decode_texel(ivec2(gl_FragCoord.xy), size) : texelFetch(source, clamp(ivec2(gl_FragCoord.xy), ivec2(0), size - 1), int(params2.x));
		return;
	}
	if (params.w > 0.5) {
		// Bilinear over decoded texels.
		ivec2 size = textureSize(source, 0);
		highp vec2 p = uv * vec2(size) - 0.5;
		highp vec2 fl = floor(p);
		vec2 f = p - fl;
		ivec2 i = ivec2(fl);
		vec4 a = mix(decode_texel(i, size), decode_texel(i + ivec2(1, 0), size), f.x);
		vec4 b = mix(decode_texel(i + ivec2(0, 1), size), decode_texel(i + ivec2(1, 1), size), f.x);
		frag_color = mix(a, b, f.y);
		return;
	}
	int taps = int(params.z);
	if (taps <= 1) {
		frag_color = textureLod(source, uv, 0.0);
		return;
	}
	// The layer texel's footprint on the source, sampled at the centres of taps x taps cells.
	highp vec2 corner = uv - 0.5 * params.xy;
	highp vec2 step_uv = params.xy / params.z;
	vec4 sum = vec4(0.0);
	for (int j = 0; j < taps; j++) {
		for (int i = 0; i < taps; i++) {
			sum += textureLod(source, corner + (vec2(float(i), float(j)) + 0.5) * step_uv, 0.0);
		}
	}
	frag_color = sum / float(taps * taps);
#endif
}
