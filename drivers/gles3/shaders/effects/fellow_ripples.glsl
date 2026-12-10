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

// FellowEngine's rain ripples on the Compatibility renderer (milestone 393, decision 0550):
// modules/fellow_fluid/fellow_rain.glsl's `ripples` kernel as a full-screen pass over the 256 x 256 texture (rg: the
// standing water's slopes, b: its height, a: the puddles' value noise; level 0, the renderer makes the mip levels). The
// kernel's per-group values — each of the 3 x 5 x 5 cells' drop this frame and each layer's shift — come from the CPU
// (drivers/gles3/effects/fellow_ripples.cpp), worked out by its expressions.

// The drops' rate (0..1) and the tile's side (m). Per cell (layer * 25 + y * 5 + x): its drop's age (s), 1 if one fell,
// its position's two hashes. Each layer's shift (xy, in cells). (The builder reads these lines: no comments on them.)
uniform highp float rain;
uniform highp float tile;
uniform highp vec4 drops[75];
uniform highp vec4 shifts[3];

layout(location = 0) out highp vec4 frag_color;

float hash(vec3 p) {
	p = fract(p * vec3(0.1031, 0.1030, 0.0973));
	p += dot(p, p.yxz + 33.33);
	return fract((p.x + p.y) * p.z);
}

// Value noise on a lattice of 16 x 16 cells over the texture (wrapping: it tiles).
float lattice(ivec2 c) {
	c = c & 15;
	return hash(vec3(vec2(c), 91.7));
}

float value_noise(vec2 uv) {
	vec2 p = uv * 16.0;
	ivec2 i = ivec2(floor(p));
	vec2 f = fract(p);
	vec2 u = f * f * (3.0 - 2.0 * f);
	return mix(mix(lattice(i), lattice(i + ivec2(1, 0)), u.x), mix(lattice(i + ivec2(0, 1)), lattice(i + ivec2(1, 1)), u.x), u.y);
}

const int CELLS = 5;
const float SPEED = 0.25; // m/s
const float LIFE = 0.55; // s
const float WIDTH = 0.012; // m
const float AMPLITUDE = 0.0015; // m (FellowRain3D's)

void main() {
	ivec2 c = ivec2(gl_FragCoord.xy);
	vec2 uv = (vec2(c) + 0.5) / 256.0;
	vec2 p = uv * tile;
	vec2 slope = vec2(0.0);
	float height = 0.0;
	float cell = tile / float(CELLS);
	if (rain > 0.0) {
		for (int layer = 0; layer < 3; layer++) {
			vec2 shift = shifts[layer].xy * cell;
			vec2 q = p - shift;
			ivec2 base = ivec2(floor(q / cell));
			for (int k = 0; k < 9; k++) {
				ivec2 cc = base + ivec2(k % 3 - 1, k / 3 - 1);
				// The tile repeats (cc within -2..6: a wrap by one tile, as the modulo).
				ivec2 wc = cc + CELLS * (ivec2(lessThan(cc, ivec2(0))) - ivec2(greaterThanEqual(cc, ivec2(CELLS))));
				vec4 drop = drops[(layer * CELLS + wc.y) * CELLS + wc.x];
				if (drop.y == 0.0) {
					continue;
				}
				float age = drop.x;
				vec2 centre = (vec2(cc) + 0.15 + 0.7 * drop.zw) * cell;
				vec2 d = q - centre;
				float r = max(length(d), 1e-4);
				float x = (r - age * SPEED) / WIDTH;
				if (abs(x) > 4.0) {
					continue;
				}
				float fade = 1.0 - age / LIFE;
				float amp = AMPLITUDE * fade * fade;
				float e = exp(-x * x);
				float cs = cos(2.5 * x);
				height += amp * e * cs;
				float dhdr = amp / WIDTH * e * (-2.0 * x * cs - 2.5 * sin(2.5 * x));
				slope += dhdr * d / r;
			}
		}
	}
	frag_color = vec4(slope, height, value_noise(uv));
}
