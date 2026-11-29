// Milestone 261 (docs/decisions/0402-hair-shading.md): the people's hair cards shaded as hair — Kajiya and Kay's
// strand lighting with Scheuermann's two shifted highlights: a white one shifted towards the tips and a coloured one,
// broader and sparkling, towards the roots (the light that went through the strand and came back), each strand's
// highlight jittered along its length by a noise across the flow; the diffuse light wrapped (light through the hair's
// outer layers); a glow through the hair against the light. The strands' direction from the hairstyle's flow map
// (make_skin_maps.py --hair); curly hair (no flow) takes the surface's normal instead of a strand's.
shader_type spatial;
render_mode cull_disabled, depth_prepass_alpha;

uniform sampler2D albedo_texture : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform vec4 albedo : source_color = vec4(1.0);
uniform sampler2D flow_texture : hint_default_white, filter_linear_mipmap, repeat_enable;
uniform bool use_flow = false;
uniform float roughness = 0.6; // the reflections' (the sky's)
uniform float specular = 0.25;
uniform float primary_shift = 0.1; // along the normal: the cuticle's tilt
uniform float secondary_shift = -0.1;
uniform float primary_exponent = 160.0;
uniform float secondary_exponent = 28.0;
uniform float primary_strength = 0.22;
uniform float secondary_strength = 0.35;
uniform float strand_frequency = 900.0; // strands across the texture (per UV unit)
uniform float strand_jitter = 0.18; // the highlights' shift per strand
uniform float strand_contrast = 0.25; // each strand's own shade
uniform float wrap = 0.3; // the diffuse light's wrap
uniform float transmission = 0.25; // the glow through the hair against the light

varying vec3 v_strand;
varying float v_jitter;
varying float v_sparkle;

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
	ALPHA = tex.a * albedo.a;
	ROUGHNESS = roughness;
	SPECULAR = specular;
	vec2 flow = vec2(0.0, 1.0);
	if (use_flow) {
		vec2 f = texture(flow_texture, UV).rg * 2.0 - 1.0;
		flow = f / max(length(f), 1e-4);
	}
	vec3 t = normalize(TANGENT * flow.x + BINORMAL * flow.y);
	v_strand = normalize(t - NORMAL * dot(NORMAL, t));
	// The strands across the flow: a noise per strand, faded out where a strand is under a pixel (its average then).
	float s = dot(UV, vec2(-flow.y, flow.x)) * strand_frequency;
	float detail = clamp(1.5 - fwidth(s), 0.0, 1.0);
	float n = fellow_strand_noise(s);
	v_jitter = (n - 0.5) * strand_jitter * detail;
	v_sparkle = mix(0.6, smoothstep(0.35, 0.9, fellow_strand_noise(s * 1.7 + 31.0)), detail);
	ALBEDO *= 1.0 + (n - 0.5) * strand_contrast * detail;
}

// Kajiya and Kay's highlight of a strand along t: the half vector's sine to the strand, raised to an exponent.
float fellow_strand_specular(vec3 p_t, vec3 p_h, float p_exponent) {
	float th = dot(p_t, p_h);
	return pow(sqrt(max(1.0 - th * th, 0.0)), p_exponent);
}

void light() {
	vec3 n = NORMAL;
	vec3 l = LIGHT;
	vec3 v = VIEW;
	vec3 h = normalize(l + v);
	float ndl = dot(n, l);
	// The diffuse light wrapped round the hair (its outer strands light the inner ones).
	float diffuse = clamp((ndl + wrap) / (1.0 + wrap), 0.0, 1.0);
	DIFFUSE_LIGHT += diffuse * ATTENUATION * LIGHT_COLOR / PI;
	float facing = smoothstep(-0.1, 0.25, ndl); // (no highlight on the far side)
	vec3 spec;
	if (use_flow) {
		vec3 t1 = normalize(v_strand + n * (primary_shift + v_jitter));
		vec3 t2 = normalize(v_strand + n * (secondary_shift + v_jitter));
		float s1 = fellow_strand_specular(t1, h, primary_exponent) * primary_strength;
		float s2 = fellow_strand_specular(t2, h, secondary_exponent) * secondary_strength * v_sparkle;
		spec = vec3(s1) + s2 * ALBEDO;
	} else {
		// Curly hair: its strands point every way; a broad highlight about the normal, coloured.
		float nh = max(dot(n, h), 0.0);
		spec = vec3(pow(nh, primary_exponent * 0.25) * primary_strength * 0.5) + pow(nh, secondary_exponent * 0.5) * secondary_strength * 0.5 * v_sparkle * ALBEDO;
	}
	SPECULAR_LIGHT += spec * facing * ATTENUATION * LIGHT_COLOR / PI;
	// Light through the hair against the light (its strands lit from behind), in the hair's colour.
	float back = pow(clamp(dot(-l, v), 0.0, 1.0), 6.0) * transmission;
	SPECULAR_LIGHT += back * ALBEDO * ATTENUATION * LIGHT_COLOR / PI;
}
