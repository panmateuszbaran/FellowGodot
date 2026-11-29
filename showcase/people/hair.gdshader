// Milestone 261 (docs/decisions/0402-hair-shading.md): the people's hair cards with milestone 244's light (the
// engine's anisotropic highlight along the hairstyle's flow map) and an edge of strands: where the hair turns from the
// view its coverage is broken by a noise across the strands, so that the outline frays into strands instead of a
// smooth shell's curve; each strand a shade of its own where strands are wider than a pixel.
shader_type spatial;
render_mode cull_disabled, depth_prepass_alpha;

uniform sampler2D albedo_texture : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform vec4 albedo : source_color = vec4(1.0);
uniform sampler2D flow_texture : hint_default_white, filter_linear_mipmap, repeat_enable;
uniform bool use_flow = false;
uniform float roughness = 0.55;
uniform float specular = 0.3;
uniform float anisotropy = 0.85;
uniform float strand_frequency = 700.0; // strands across the texture (per UV unit)
uniform float strand_contrast = 0.2; // each strand's own shade
uniform float fray = 0.8; // how much of the outline's coverage the strands take away
uniform float fray_start = 0.45; // the view's grazing (1 - |N.V|) from which the outline frays

float fellow_hash(float p) {
	p = fract(p * 0.1031);
	p *= p + 33.33;
	p *= p + p;
	return fract(p);
}

float fellow_strand_noise(float s) {
	float i = floor(s);
	float f = fract(s);
	return mix(fellow_hash(i), fellow_hash(i + 1.0), f * f * (3.0 - 2.0 * f));
}

void fragment() {
	vec4 tex = texture(albedo_texture, UV);
	ALBEDO = tex.rgb * albedo.rgb;
	float a = tex.a * albedo.a;
	ROUGHNESS = roughness;
	SPECULAR = specular;
	vec2 flow = vec2(0.0, 1.0);
	if (use_flow) {
		vec4 f = texture(flow_texture, UV);
		ANISOTROPY = anisotropy * f.a;
		ANISOTROPY_FLOW = f.rg * 2.0 - 1.0;
		flow = ANISOTROPY_FLOW / max(length(ANISOTROPY_FLOW), 1e-4);
	}
	// The strands across the flow, faded out where a strand is under a pixel.
	float s = dot(UV, vec2(-flow.y, flow.x)) * strand_frequency;
	float detail = clamp(1.5 - fwidth(s), 0.0, 1.0);
	float n = fellow_strand_noise(s);
	ALBEDO *= 1.0 + (n - 0.5) * strand_contrast * detail;
	// The outline frays: towards grazing view a strand keeps its coverage only where its noise is above the fray
	// (coarser strands where the fine ones are under a pixel: the outline's own scale).
	float grazing = 1.0 - abs(dot(NORMAL, VIEW));
	float edge = smoothstep(fray_start, 1.0, grazing) * fray;
	float coarse = fellow_strand_noise(s * 0.125 + 17.0);
	float keep = mix(coarse, n, detail);
	a *= clamp(1.0 - edge * (1.0 - keep) * 2.0, 0.0, 1.0);
	ALPHA = a;
}
