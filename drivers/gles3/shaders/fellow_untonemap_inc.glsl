// FellowEngine (milestone 420, decision 0578; shared from milestone 430): the inverses of tonemap_inc.glsl's tone mappers,
// for a picture as shown read back into light before tone mapping (fellow_hdr_screen.glsl, fellow_linear_blend.glsl).
// What the picture clipped at white stays at the tone mapper's brightest invertible value. Include after
// tonemap_inc.glsl.

// The positive root of a x² + b x - c = 0 (a >= 0, c >= 0), stable as a goes to 0.
vec3 fellow_positive_root(vec3 a, vec3 b, vec3 c) {
	return 2.0 * c / max(b + sqrt(max(b * b + 4.0 * a * c, vec3(0.0))), vec3(1e-8));
}

vec3 fellow_untonemap_reinhard(vec3 y) {
	float w = tonemapper_params.x; // white squared
	y = min(y, vec3(0.9999));
	// w x + x² = y (w x + w): x² + w (1 - y) x - w y = 0.
	return fellow_positive_root(vec3(1.0), w * (1.0 - y), w * y);
}

vec3 fellow_untonemap_filmic(vec3 y) {
	const float exposure_bias = 2.0f;
	const float A = 0.22f * exposure_bias * exposure_bias;
	const float B = 0.30f * exposure_bias;
	const float C = 0.10f;
	const float D = 0.20f;
	const float E = 0.01f;
	const float F = 0.30f;
	// t = (x (A x + C B) + D E) / (x (A x + B) + D F): A (1 - t) x² + B (C - t) x - D (t F - E) = 0.
	vec3 t = min(y * tonemapper_params.x + E / F, vec3(0.9999));
	return fellow_positive_root(A * (1.0 - t), B * (C - t), max(D * (t * F - E), vec3(0.0)));
}

vec3 fellow_untonemap_aces(vec3 y) {
	const float A = 0.0245786f;
	const float B = 0.000090537f;
	const float C = 0.983729f;
	const float D = 0.432951f;
	const float E = 0.238081f;
	// The inverses of tonemap_aces()'s matrices (its exposure bias, 1.8, in the first).
	const mat3 inv_rgb_to_rrt = mat3(
			vec3(0.980411651, -0.375432043, -0.0494240521),
			vec3(-0.08168214, 0.644584173, -0.0073464776),
			vec3(-0.0201871278, -0.090242465, 0.665985148));
	const mat3 inv_odt_to_rgb = mat3(
			vec3(0.643038249, 0.311186752, 0.0457754574),
			vec3(0.0592686904, 0.931436487, 0.00929491568),
			vec3(0.00596190125, 0.0639290157, 0.930118384));
	vec3 z = (y * tonemapper_params.x) * inv_odt_to_rgb;
	z = clamp(z, vec3(0.0), vec3(1.0));
	// z = (c (c + A) - B) / (c (C c + D) + E): (1 - z C) c² + (A - z D) c - (B + z E) = 0.
	vec3 c = fellow_positive_root(1.0 - z * C, A - z * D, B + z * E);
	return max(c * inv_rgb_to_rrt, vec3(0.0));
}

vec3 fellow_untonemap_agx(vec3 y) {
	// The inverses of tonemap_agx()'s outset and inset matrices.
	const mat3 inv_outset = mat3(
			vec3(0.570774518, 0.130619007, 0.0890669812),
			vec3(0.377615922, 0.842960637, 0.187404665),
			vec3(0.0516095599, 0.0264203563, 0.723528354));
	const mat3 inv_inset = mat3(
			vec3(2.11447339, -0.370504268, -0.165931398),
			vec3(-1.02737847, 1.55292618, -0.254715528),
			vec3(-0.0870949247, -0.182421916, 1.42064693));
	const float crossover = 0.18;
	const float shoulder_max = 1.0 - crossover;
	float contrast = tonemapper_params.x;
	float toe_a = tonemapper_params.y;
	float slope = tonemapper_params.z;
	float w = tonemapper_params.w;
	vec3 v = clamp(inv_outset * y, vec3(0.0), vec3(0.9999));
	// The toe, t / (t + a) with t = x^contrast, below the crossover.
	vec3 toe = pow(toe_a * v / (1.0 - v), vec3(1.0 / contrast));
	// The shoulder: q = slope s (1 + s / w) / (1 + slope s / shoulder_max) with q = v - crossover, s = x - crossover:
	// (slope / w) s² + slope (1 - q / shoulder_max) s - q = 0.
	vec3 q = max(v - crossover, vec3(0.0));
	vec3 shoulder = crossover + fellow_positive_root(vec3(slope / w), slope * (1.0 - q / shoulder_max), q);
	vec3 x = mix(shoulder, toe, lessThan(v, vec3(crossover)));
	return max(inv_inset * x, vec3(0.0));
}

vec3 fellow_untonemap(vec3 y) {
	if (tonemapper == TONEMAPPER_LINEAR) {
		return y;
	} else if (tonemapper == TONEMAPPER_REINHARD) {
		return fellow_untonemap_reinhard(y);
	} else if (tonemapper == TONEMAPPER_FILMIC) {
		return fellow_untonemap_filmic(y);
	} else if (tonemapper == TONEMAPPER_ACES) {
		return fellow_untonemap_aces(y);
	}
	return fellow_untonemap_agx(y);
}
