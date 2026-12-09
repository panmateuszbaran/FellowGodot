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

// FellowEngine's trampled plants on the Compatibility renderer (milestone 368, decision 0525):
// modules/fellow_fluid/fellow_foliage_trample.glsl's compute kernel as a full-screen pass over the texture (256 texels
// a side, wrapping), from the texture as it was into the other one. Texel t holds the world cell c with c mod 256 == t
// and its key, ((c >> 8) & 255) on each axis packed, in b; rg the direction the plants lie times how far (0..1); a the
// time it was trampled (s, modulo 4096). The cell a texel stands for here: the one of the stamps' 256-cell window from
// region_lo (beyond the stamps' reach a texel keeps what it has).

uniform highp sampler2D source; // texunit:0
uniform highp ivec2 region_lo;
uniform highp int stamp_count;
uniform highp float cell;
uniform highp float now;
uniform highp float recovery;
// Two a stamp: (x0, z0, x1, z1) from where the pusher was to where it is (m); (radius, strength, -, -).
uniform highp vec4 stamps[128];

layout(location = 0) out highp vec4 frag_color;

void main() {
	ivec2 t = ivec2(gl_FragCoord.xy);
	ivec2 c = region_lo + ((t - region_lo) & ivec2(255));
	float key = float(((c.x >> 8) & 255) * 256 + ((c.y >> 8) & 255));
	vec4 old = texelFetch(source, t, 0);
	float best = 0.0;
	vec2 dir = vec2(0.0);
	if (old.b == key && dot(old.rg, old.rg) > 0.0) {
		float age = mod(now - old.a + 4096.0, 4096.0);
		best = length(old.rg) * (1.0 - smoothstep(0.0, recovery, age));
		dir = normalize(old.rg);
	}
	bool changed = false;
	vec2 p = (vec2(c) + 0.5) * cell;
	for (int i = 0; i < stamp_count; i++) {
		vec4 segment = stamps[i * 2];
		vec4 shape = stamps[i * 2 + 1];
		vec2 a = segment.xy;
		vec2 ab = segment.zw - a;
		float len2 = dot(ab, ab);
		if (len2 < 1e-8) {
			continue;
		}
		float u = clamp(dot(p - a, ab) / len2, 0.0, 1.0);
		vec2 off = p - (a + ab * u);
		float d = length(off) / shape.x;
		if (d >= 1.0) {
			continue;
		}
		float amount = shape.y * (1.0 - smoothstep(0.6, 1.0, d));
		if (amount > best) {
			// Laid the way it went, and out from its path towards its edges.
			best = amount;
			dir = normalize(ab * inversesqrt(len2) + off / shape.x * 0.8);
			changed = true;
		}
	}
	frag_color = changed ? vec4(dir * best, key, now) : old;
}
