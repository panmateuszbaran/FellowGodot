/* clang-format off */
#[modes]

mode_evolve = #define MODE_EVOLVE
mode_fft = #define MODE_FFT
mode_assemble = #define MODE_ASSEMBLE
mode_caustics = #define MODE_CAUSTICS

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

// FellowEngine's water waves on the Compatibility renderer (milestone 404, decision 0561): FellowWater3D's compute kernels
// (modules/fellow_fluid/fellow_water_waves.glsl) as fragment passes over one cascade's N x N layer at a time
// (drivers/gles3/effects/fellow_water.h). The same expressions; the FFT's Stockham stages one pass each, each texel
// gathering the two inputs its stage combines.

#define PI 3.14159265358979

// iparams: N, the layer, the FFT stage's span (1 << stage), 1 along the columns. fparams0: the cascade's length (m),
// fract(t / repeat period), the repeat period (s), gravity. fparams1: choppiness, the foam's decay, threshold and gain.
// fparams2: the caustics' first depth (m). sun: the sunlight's direction in air, w: the caustics' second depth. (The
// builder reads these lines: no comments on them.)
uniform highp ivec4 iparams;
uniform highp vec4 fparams0;
uniform highp vec4 fparams1;
uniform highp vec4 fparams2;
uniform highp vec4 sun;

#ifdef MODE_EVOLVE
uniform highp sampler2DArray h0; // texunit:0
#endif
#if defined(MODE_FFT) || defined(MODE_ASSEMBLE)
uniform highp sampler2DArray spectrum0; // texunit:0
uniform highp sampler2DArray spectrum1; // texunit:1
#endif
#ifdef MODE_ASSEMBLE
uniform highp sampler2DArray foam_prev; // texunit:2
#endif
#ifdef MODE_CAUSTICS
uniform highp sampler2DArray slopes; // texunit:0
#endif

#if defined(MODE_EVOLVE) || defined(MODE_FFT)
layout(location = 0) out highp vec4 out0;
layout(location = 1) out highp vec4 out1;
#endif
#ifdef MODE_ASSEMBLE
layout(location = 0) out highp vec4 out_displacement;
layout(location = 1) out highp vec4 out_slopes;
layout(location = 2) out highp vec4 out_foam;
#endif
#ifdef MODE_CAUSTICS
layout(location = 0) out highp vec4 out_caustics;
#endif

highp vec2 cmul(highp vec2 a, highp vec2 b) {
	return vec2(a.x * b.x - a.y * b.y, a.x * b.y + a.y * b.x);
}

#ifdef MODE_CAUSTICS
highp vec2 ray_offset(ivec2 c, float depth) {
	int n = iparams.x;
	ivec2 p = (c + n) % n;
	highp vec2 s = texelFetch(slopes, ivec3(p, iparams.y), 0).xy;
	highp vec3 nrm = normalize(vec3(-s.x, 1.0, -s.y));
	highp vec3 t = refract(sun.xyz, nrm, 1.0 / 1.333);
	return t.xz * (depth / max(-t.y, 0.05));
}

float intensity(ivec2 c, float depth, float texel) {
	highp vec2 ox0 = ray_offset(c + ivec2(-1, 0), depth);
	highp vec2 ox1 = ray_offset(c + ivec2(1, 0), depth);
	highp vec2 oz0 = ray_offset(c + ivec2(0, -1), depth);
	highp vec2 oz1 = ray_offset(c + ivec2(0, 1), depth);
	highp vec2 ddx = vec2(1.0, 0.0) + (ox1 - ox0) / (2.0 * texel);
	highp vec2 ddz = vec2(0.0, 1.0) + (oz1 - oz0) / (2.0 * texel);
	float det = abs(ddx.x * ddz.y - ddx.y * ddz.x);
	return min(1.0 / max(det, 0.1), 5.0);
}
#endif

void main() {
	ivec2 c = ivec2(gl_FragCoord.xy);
	int n = iparams.x;
	int layer = iparams.y;
#ifdef MODE_EVOLVE
	// h(k, t) = h0(k) e^{i w t} + conj(h0(-k)) e^{-i w t}; the eight fields packed into four complex spectra.
	float L = fparams0.x;
	highp vec2 k = (vec2(c) - float(n / 2)) * (2.0 * PI / L);
	float kl = length(k);
	highp vec4 s0 = vec4(0.0);
	highp vec4 s1 = vec4(0.0);
	if (kl > 1e-6) {
		highp vec4 h0v = texelFetch(h0, ivec3(c, layer), 0);
		float w0 = 2.0 * PI / fparams0.z;
		float w = floor(sqrt(fparams0.w * kl) / w0); // (quantized: an integer multiple of w0)
		float phase = 2.0 * PI * fract(w * fparams0.y);
		highp vec2 e = vec2(cos(phase), sin(phase));
		highp vec2 h = cmul(h0v.xy, e) + cmul(h0v.zw, vec2(e.x, -e.y));
		highp vec2 ih = vec2(-h.y, h.x);
		highp vec2 dx = ih * (k.x / kl);
		highp vec2 dz = ih * (k.y / kl);
		highp vec2 dydx = ih * k.x;
		highp vec2 dydz = ih * k.y;
		highp vec2 dxdx = h * (-k.x * k.x / kl);
		highp vec2 dzdz = h * (-k.y * k.y / kl);
		highp vec2 dxdz = h * (-k.x * k.y / kl);
		s0 = vec4(dx.x - dz.y, dx.y + dz.x, h.x - dxdz.y, h.y + dxdz.x);
		s1 = vec4(dydx.x - dydz.y, dydx.y + dydz.x, dxdx.x - dzdz.y, dxdx.y + dzdz.x);
	}
	out0 = s0;
	out1 = s1;
#endif
#ifdef MODE_FFT
	// One Stockham radix-2 stage of the inverse FFT (unnormalized, e^{+i}) along the rows or the columns: output i of a
	// line takes inputs j and j + N/2, j = (i / 2 ns) ns + (i mod ns), the second turned by e^{i pi (i mod ns) / ns},
	// added in the first half of its block of 2 ns, subtracted in the second.
	bool vertical = iparams.w != 0;
	int ns = iparams.z;
	int i = vertical ? c.y : c.x;
	int line = vertical ? c.x : c.y;
	int r = i % (2 * ns);
	int jm = r % ns;
	int j = (i / (2 * ns)) * ns + jm;
	ivec3 p0 = vertical ? ivec3(line, j, layer) : ivec3(j, line, layer);
	ivec3 p1 = vertical ? ivec3(line, j + n / 2, layer) : ivec3(j + n / 2, line, layer);
	float a = PI * float(jm) / float(ns);
	highp vec2 tw = vec2(cos(a), sin(a));
	highp vec4 a0 = texelFetch(spectrum0, p0, 0);
	highp vec4 a1 = texelFetch(spectrum0, p1, 0);
	highp vec4 b0 = texelFetch(spectrum1, p0, 0);
	highp vec4 b1 = texelFetch(spectrum1, p1, 0);
	a1 = vec4(cmul(a1.xy, tw), cmul(a1.zw, tw));
	b1 = vec4(cmul(b1.xy, tw), cmul(b1.zw, tw));
	float sgn = r < ns ? 1.0 : -1.0;
	out0 = a0 + sgn * a1;
	out1 = b0 + sgn * b1;
#endif
#ifdef MODE_ASSEMBLE
	// The spectrum is centred (k index - N/2): the result carries a (-1)^(x + y) factor.
	float sgn = ((c.x + c.y) & 1) != 0 ? -1.0 : 1.0;
	highp vec4 a = texelFetch(spectrum0, ivec3(c, layer), 0) * sgn;
	highp vec4 b = texelFetch(spectrum1, ivec3(c, layer), 0) * sgn;
	float lambda = fparams1.x;
	float dx = a.x;
	float dz = a.y;
	float dy = a.z;
	float dxdz = a.w;
	float dydx = b.x;
	float dydz = b.y;
	float dxdx = b.z;
	float dzdz = b.w;
	float jxx = 1.0 + lambda * dxdx;
	float jzz = 1.0 + lambda * dzdz;
	float jac = jxx * jzz - lambda * lambda * dxdz * dxdz;
	float foam = texelFetch(foam_prev, ivec3(c, layer), 0).x * fparams1.y;
	foam = clamp(foam + max(fparams1.z - jac, 0.0) * fparams1.w, 0.0, 1.0);
	// Slopes of the displaced surface (the horizontal displacement compresses crests).
	highp vec2 slope = vec2(dydx / max(jxx, 0.5), dydz / max(jzz, 0.5));
	out_displacement = vec4(lambda * dx, dy, lambda * dz, foam);
	out_slopes = vec4(slope, slope * slope);
	out_foam = vec4(foam);
#endif
#ifdef MODE_CAUSTICS
	// The sunlight's convergence at two depths below the cascade's surface (the refracted rays' area ratio).
	float texel = fparams0.x / float(n);
	float i0 = intensity(c, fparams2.x, texel);
	float i1 = intensity(c, sun.w, texel);
	out_caustics = vec4(i0, i1, 0.0, 1.0);
#endif
}
