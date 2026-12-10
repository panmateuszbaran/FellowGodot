/* clang-format off */
#[modes]

mode_default =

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

// FellowEngine's light projectors on the Compatibility renderer (milestone 399, decision 0556): a light's projector texture
// copied into its layer of the renderer's projector array (drivers/gles3/effects/fellow_projectors.h), level 0. The
// texture is copied as it is stored (sRGB-encoded, as the RenderingDevice renderers' decal atlas holds it), over the whole
// layer; one larger than the layer is averaged over its texels (taps x taps, or the mip level of its size when it has
// mipmaps).

// x: 1 / the layer's side; y: the taps a side; z: the source's mip level. (The builder reads these lines: no comments on
// them.)
uniform highp vec4 params;
uniform highp sampler2D source; // texunit:0

layout(location = 0) out highp vec4 frag_color;

void main() {
	highp vec2 uv = gl_FragCoord.xy * params.x;
	int taps = int(params.y);
	if (taps <= 1) {
		frag_color = textureLod(source, uv, params.z);
		return;
	}
	// The layer texel's footprint on the source, sampled at the centres of taps x taps cells.
	highp vec2 corner = uv - vec2(0.5 * params.x);
	highp float step_uv = params.x / params.y;
	vec4 sum = vec4(0.0);
	for (int j = 0; j < taps; j++) {
		for (int i = 0; i < taps; i++) {
			sum += textureLod(source, corner + (vec2(float(i), float(j)) + 0.5) * step_uv, 0.0);
		}
	}
	frag_color = sum / float(taps * taps);
}
