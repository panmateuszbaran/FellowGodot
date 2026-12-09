#[compute]

#version 450

#VERSION_DEFINES

// FellowEngine's trampled plants (FellowFoliagePusher3D.trample, decision 0520): where pushers went, the plants lie
// down the way they went and stand up again over a while. A texture anchored to the world and wrapping around: texel
// i holds the world cell c with c mod 256 == i, its key — which c it is, (c >> 8) & 255 on each axis packed — in b.
// Texel: rg the direction the plants lie times how far (0..1), b the key, a the time it was trampled (s, modulo 4096;
// the plants stand up again over the recovery after it). Each dispatch covers the stamps' bounds; a cell keeps the
// stronger of what it has left and a stamp.

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

layout(rgba32f, set = 0, binding = 0) uniform restrict image2D trample;

struct Stamp {
	vec4 segment; // x0, z0, x1, z1 (m): from where the pusher was to where it is
	vec4 shape; // radius (m), strength (0..1), -, -
};

layout(set = 0, binding = 1, std430) restrict readonly buffer Stamps {
	Stamp data[];
}
stamps;

layout(push_constant, std430) uniform Params {
	ivec2 region_lo; // the first cell of this dispatch
	ivec2 region_size; // cells
	int stamp_count;
	float cell; // m
	float now; // s, modulo 4096
	float recovery; // s
}
params;

void main() {
	ivec2 g = ivec2(gl_GlobalInvocationID.xy);
	if (any(greaterThanEqual(g, params.region_size))) {
		return;
	}
	ivec2 cell = params.region_lo + g;
	ivec2 t = cell & ivec2(255);
	float key = float(((cell.x >> 8) & 255) * 256 + ((cell.y >> 8) & 255));
	vec4 old = imageLoad(trample, t);
	float best = 0.0;
	vec2 dir = vec2(0.0);
	if (old.b == key && dot(old.rg, old.rg) > 0.0) {
		float age = mod(params.now - old.a + 4096.0, 4096.0);
		best = length(old.rg) * (1.0 - smoothstep(0.0, params.recovery, age));
		dir = normalize(old.rg);
	}
	bool changed = false;
	vec2 p = (vec2(cell) + 0.5) * params.cell;
	for (int i = 0; i < params.stamp_count; i++) {
		Stamp s = stamps.data[i];
		vec2 a = s.segment.xy;
		vec2 ab = s.segment.zw - a;
		float len2 = dot(ab, ab);
		if (len2 < 1e-8) {
			continue;
		}
		float u = clamp(dot(p - a, ab) / len2, 0.0, 1.0);
		vec2 off = p - (a + ab * u);
		float d = length(off) / s.shape.x;
		if (d >= 1.0) {
			continue;
		}
		float amount = s.shape.y * (1.0 - smoothstep(0.6, 1.0, d));
		if (amount > best) {
			// Laid the way it went, and out from its path towards its edges.
			best = amount;
			dir = normalize(ab * inversesqrt(len2) + off / s.shape.x * 0.8);
			changed = true;
		}
	}
	if (changed) {
		imageStore(trample, t, vec4(dir * best, key, params.now));
	}
}
