// FellowEngine (decision 0607; decision 0614: its own file, shared by the scene shaders and the strand rasterizer).
#ifndef FELLOW_HAIR_FIBRE_INC
#define FELLOW_HAIR_FIBRE_INC

// FellowEngine (decision 0607): a hair fibre's reflection of a light — Marschner's three lobes (R off its surface, TT
// through it, TRT off its far side), as pbrt-v3's far field (d'Eon et al. 2011, Chiang et al. 2016) averaged over the
// fibre's width: the longitudinal terms pbrt's, R's azimuthal term a smooth fibre's (closed form), TT's at the offset that
// sends the light to the eye (Marschner's cubic, Cardano's root), TRT's attenuation at one offset (0.7) times a box
// blurred by a logistic fitted to its spread over the width, the rest (TRRT and beyond) at that offset round the fibre.
// Within 4 % of the reference averaged over directions and hair colours. Radiance per unit of the light's irradiance.
#define FELLOW_HAIR_ETA 1.55

float fellow_hair_I0(float x) {
	float v = 1.0;
	float t = 1.0;
	float x2 = x * x * 0.25;
	for (int i = 1; i < 10; i++) {
		t *= x2 / float(i * i);
		v += t;
	}
	return v;
}

// d'Eon's longitudinal scattering (a von Mises-Fisher lobe of variance v).
float fellow_hair_mp(float cos_i, float cos_o, float sin_i, float sin_o, float v) {
	float a = cos_i * cos_o / v;
	float b = sin_i * sin_o / v;
	if (v <= 0.1) {
		float log_i0 = a > 12.0 ? a + 0.5 * (-log(2.0 * M_PI) + log(1.0 / a) + 1.0 / (8.0 * a)) : log(fellow_hair_I0(a));
		return exp(log_i0 - b - 1.0 / v + 0.6931 + log(1.0 / (2.0 * v)));
	}
	return exp(-b) * fellow_hair_I0(a) / (sinh(1.0 / v) * 2.0 * v);
}

float fellow_hair_fresnel(float cos_i) {
	cos_i = clamp(cos_i, 0.0, 1.0);
	float sin_t = sqrt(max(0.0, 1.0 - cos_i * cos_i)) / FELLOW_HAIR_ETA;
	float cos_t = sqrt(max(0.0, 1.0 - sin_t * sin_t));
	float r_par = (FELLOW_HAIR_ETA * cos_i - cos_t) / (FELLOW_HAIR_ETA * cos_i + cos_t);
	float r_perp = (cos_i - FELLOW_HAIR_ETA * cos_t) / (cos_i + FELLOW_HAIR_ETA * cos_t);
	return 0.5 * (r_par * r_par + r_perp * r_perp);
}

float fellow_hair_cbrt(float x) {
	return sign(x) * pow(abs(x), 1.0 / 3.0);
}

// s the fibre's direction, L towards the light, V towards the eye (unit vectors); colour the hair's (its absorption,
// Chiang's mapping at an azimuthal roughness of 0.3); beta its longitudinal roughness; tilt its cuticle's (radians).
vec3 fellow_hair_scatter(vec3 s, vec3 L, vec3 V, vec3 colour, float beta, float tilt) {
	float sin_i = clamp(dot(L, s), -1.0, 1.0);
	float sin_o = clamp(dot(V, s), -0.999, 0.999);
	float cos_i = sqrt(max(0.0, 1.0 - sin_i * sin_i));
	float cos_o = sqrt(1.0 - sin_o * sin_o);
	vec3 lp = L - s * sin_i;
	vec3 vp = V - s * sin_o;
	float phi = acos(clamp(dot(lp, vp) * inversesqrt(max(dot(lp, lp) * dot(vp, vp), 1e-12)), -1.0, 1.0));
	beta = clamp(beta, 0.05, 1.0);
	float v0 = beta * (0.726 + 0.812 * beta) + 3.7 * pow(beta, 20.0);
	v0 *= v0;
	float s1 = sin(tilt);
	float c1 = cos(tilt);
	float s2 = 2.0 * c1 * s1;
	float c2 = c1 * c1 - s1 * s1;
	float s4 = 2.0 * c2 * s2;
	float c4 = c2 * c2 - s2 * s2;
	float m_r = fellow_hair_mp(cos_i, abs(cos_o * c2 + sin_o * s2), sin_i, sin_o * c2 - cos_o * s2, v0);
	float m_tt = fellow_hair_mp(cos_i, abs(cos_o * c1 - sin_o * s1), sin_i, sin_o * c1 + cos_o * s1, 0.25 * v0);
	float m_trt = fellow_hair_mp(cos_i, abs(cos_o * c4 - sin_o * s4), sin_i, sin_o * c4 + cos_o * s4, 4.0 * v0);
	float m_rest = fellow_hair_mp(cos_i, cos_o, sin_i, sin_o, 4.0 * v0);
	vec3 la = log(clamp(colour, vec3(1e-3), vec3(1.0))) / 5.8884;
	vec3 sigma = la * la;
	float sin_t = sin_o / FELLOW_HAIR_ETA;
	float cos_t = sqrt(1.0 - sin_t * sin_t);
	float eta_p = sqrt(FELLOW_HAIR_ETA * FELLOW_HAIR_ETA - sin_o * sin_o) / cos_o;
	// R: a smooth fibre's.
	float ch = cos(0.5 * phi);
	float n_r = 0.25 * ch * fellow_hair_fresnel(cos_o * ch);
	// TT: at the offset whose refracted light leaves towards phi.
	float c = asin(1.0 / eta_p);
	float a = 6.0 * c / M_PI - 2.0;
	float b = 8.0 * c / (M_PI * M_PI * M_PI);
	float p = -a / b;
	float q = (phi - M_PI) / b;
	float d = sqrt(q * q * 0.25 + p * p * p / 27.0);
	float g = fellow_hair_cbrt(-0.5 * q + d) + fellow_hair_cbrt(-0.5 * q - d);
	vec3 n_tt = vec3(0.0);
	if (abs(g) < 0.5 * M_PI) {
		float h = sin(g);
		float cg = max(cos(g), 1e-4);
		float sg_t = h / eta_p;
		float cg_t = sqrt(1.0 - sg_t * sg_t);
		float f = fellow_hair_fresnel(cos_o * cg);
		float dphi = abs(2.0 / (eta_p * cg_t) - 2.0 / cg);
		n_tt = (1.0 - f) * (1.0 - f) * exp(-sigma * (2.0 * cg_t / cos_t)) / (2.0 * dphi);
	}
	// TRT: its spread over the width a box blurred by a logistic (fitted, by asin(1 / eta')).
	float bw = abs(((9.63378 * c - 16.89165) * c + 11.59704) * c - 2.78145) + 0.01;
	float bs = max(((6.80659 * c - 8.162) * c + 2.19087) * c + 0.26483, 0.02);
	float d_trt = 0.0;
	for (int k = -1; k <= 0; k++) {
		float x = phi + 2.0 * M_PI * float(k);
		d_trt += 1.0 / (1.0 + exp(-(x + bw) / bs)) - 1.0 / (1.0 + exp(-(x - bw) / bs));
	}
	d_trt /= 2.0 * bw;
	float sg_t = 0.7 / eta_p;
	float cg_t = sqrt(1.0 - sg_t * sg_t);
	float f = fellow_hair_fresnel(cos_o * 0.71414);
	vec3 t = exp(-sigma * (2.0 * cg_t / cos_t));
	vec3 a_trt = (1.0 - f) * (1.0 - f) * f * t * t;
	vec3 a_rest = a_trt * f * t / (1.0 - t * f);
	return vec3(m_r * n_r) + m_tt * n_tt + m_trt * a_trt * d_trt + m_rest * a_rest / (2.0 * M_PI);
}

#endif // FELLOW_HAIR_FIBRE_INC
