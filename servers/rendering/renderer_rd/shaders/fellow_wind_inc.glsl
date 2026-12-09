// FellowEngine wind (decisions 0125, 0515, 0520): a plant's displacement in the wind, pushed aside and trampled — shared by
// the Forward+ and (milestone 364) Mobile scene shaders, and (milestone 365) the Compatibility renderer's, included where
// FELLOW_WIND_USED. It reads the `fellow_weather` block (FellowWeatherData `data`, or the wind's part of it, then the
// pushers' and the trampling's tail) and the gusts' and the trampled plants' textures through the two macros below
// (by default the RenderingDevice renderers' `fellow_wind_gusts` and `fellow_trample` with their samplers).
#ifndef FELLOW_WIND_GUSTS_READ
#define FELLOW_WIND_GUSTS_READ(m_uv) textureLod(sampler2D(fellow_wind_gusts, SAMPLER_LINEAR_REPEAT), m_uv, 0.0)
#endif
#ifndef FELLOW_WIND_TRAMPLE_READ
#define FELLOW_WIND_TRAMPLE_READ(m_cell) texelFetch(sampler2D(fellow_trample, SAMPLER_NEAREST_CLAMP), m_cell, 0)
#endif

// FellowEngine wind (FellowWind3D, decision 0125). A plant bends with the wind's force (the square of its speed), more
// towards its top (the bend grows with the height's square, as a cantilever's), and sways about that at a natural
// frequency of its size; gusts (a noise field laid along the wind and travelling with it) change the force from plant
// to plant and in time, so they roll over a meadow in waves. Vertices away from the stem (branches, a clump's blades)
// sway at their own phases; leaves flutter along their normals at a phase of their own. The material says how tall
// the plant is in its mesh (WIND_HEIGHT: from y = 0 to the top), how much it bends (WIND_BEND) and flutters
// (WIND_FLUTTER). The previous frame's wind and time give the motion vectors.
float fellow_wind_hash(vec2 p_p) {
	vec3 p3 = fract(vec3(p_p.xyx) * 0.1031);
	p3 += dot(p3, p3.yzx + 33.33);
	return fract((p3.x + p3.y) * p3.z);
}

// Decision 0515: a plant pushed aside by FellowFoliagePusher3D spheres — each with its trail, where it was a moment
// ago, along which the plants stand up again: the horizontal displacement of the top of a plant rooted at p_root (world)
// p_height tall out of every sphere it stands in (to the sphere's edge at the plant's heights; its strength, the trail's
// share), at most 0.75 of its height. Its own direction under a sphere's centre (from its place).
vec2 fellow_push_top(vec3 p_root, float p_height, bool p_prev) {
	int count = int(p_prev ? fellow_weather.pushers_info.y : fellow_weather.pushers_info.x);
	int base = p_prev ? 24 : 0;
	vec2 top = vec2(0.0);
	// (beyond what they reach together, at once)
	vec4 bounds = p_prev ? fellow_weather.pushers_bounds_prev : fellow_weather.pushers_bounds;
	if (any(lessThan(p_root.xz, bounds.xy)) || any(greaterThan(p_root.xz, bounds.zw))) {
		return top;
	}
	float jitter = fellow_wind_hash(p_root.xz * 3.1) * 6.2831853;
	vec2 own = vec2(cos(jitter), sin(jitter));
	for (int i = 0; i < count; i++) {
		vec4 reach = fellow_weather.pushers[base + i * 3 + 2];
		vec2 off = p_root.xz - reach.xy;
		if (dot(off, off) > reach.z) {
			continue;
		}
		vec4 a = fellow_weather.pushers[base + i * 3]; // where it is: centre, radius
		vec4 b = fellow_weather.pushers[base + i * 3 + 1]; // where it was: the trail's end, strength
		vec2 seg = a.xz - b.xz;
		float len2 = dot(seg, seg);
		float u = len2 > 1e-8 ? clamp(dot(p_root.xz - b.xz, seg) / len2, 0.0, 1.0) : 1.0;
		vec3 c = mix(b.xyz, a.xyz, u);
		// The sphere's widest across the plant's height.
		float dy = max(max(p_root.y - c.y, c.y - (p_root.y + p_height)), 0.0);
		float r2 = a.w * a.w - dy * dy;
		vec2 away = p_root.xz - c.xz;
		float d2 = dot(away, away);
		if (r2 <= d2) {
			continue;
		}
		vec2 v = away + own * (0.05 * a.w);
		top += v * inversesqrt(max(dot(v, v), 1e-12)) * ((sqrt(r2) - sqrt(d2)) * b.w * u);
	}
	float l = length(top);
	float most = 0.75 * p_height;
	return l > most ? top * (most / l) : top;
}

// Decision 0520: a trampled plant — where pushers with `trample` went it lies down the way they went (the texture's
// cell at its root, if the cell's key is its own), standing up again over the recovery: its top's displacement.
vec2 fellow_trample_top(vec3 p_root, float p_height) {
	ivec2 cell = ivec2(floor(p_root.xz * fellow_weather.trample.w));
	vec4 v = FELLOW_WIND_TRAMPLE_READ(cell & ivec2(255));
	if (v.b != float(((cell.x >> 8) & 255) * 256 + ((cell.y >> 8) & 255))) {
		return vec2(0.0);
	}
	float age = mod(fellow_weather.trample.y - v.a + 4096.0, 4096.0);
	return v.rg * ((1.0 - smoothstep(0.0, fellow_weather.trample.z, age)) * 0.7 * p_height);
}

// The displacement in world space of a vertex at p_local (the mesh's space) of a plant placed by p_model, and the stem's
// tilt there (world, horizontal: how far the stem leans per metre of height), which turns the normal with the bend.
vec3 fellow_wind_offset(vec3 p_local, vec3 p_normal_world, mat4 p_model, bool p_prev, float p_height, float p_bend, float p_flutter, out vec3 r_tilt, out float r_bend) {
	r_tilt = vec3(0.0);
	r_bend = 0.0;
	vec4 w0 = p_prev ? fellow_weather.data.wind_prev : fellow_weather.data.wind;
	vec4 w1 = p_prev ? fellow_weather.data.wind2_prev : fellow_weather.data.wind2;
	// The wind's own clock (FellowWind3D.time): deterministic, and the previous frame's for the motion vectors.
	float p_time = p_prev ? fellow_weather.data.wind_time.y : fellow_weather.data.wind_time.x;
	// Decision 0515: plants are pushed aside without a wind too.
	bool wind_on = !(w1.w <= 0.0 || w0.z <= 0.0);
	bool pushed = (p_prev ? fellow_weather.pushers_info.y : fellow_weather.pushers_info.x) > 0.0;
	bool trampled = fellow_weather.trample.x > 0.0; // decision 0520 (the same this frame and the last)
	if (!wind_on && !pushed && !trampled) {
		return vec3(0.0);
	}
	const float TWO_PI = 6.2831853;
	vec2 dir = w0.xy;
	vec2 side = vec2(-dir.y, dir.x);
	vec3 origin = p_model[3].xyz;
	float height = max(p_height, 1e-3);
	float height_w = height * length(p_model[1].xyz);
	float h = clamp(p_local.y / height, 0.0, 1.0);

	vec2 top = vec2(0.0);
	float force = 0.0;
	float phase = 0.0;
	float freq = 0.0;
	float along = 0.0;
	if (wind_on) {
		// The gust at the plant (cells of the gust size, twice as long along the wind).
		vec2 guv = vec2((dot(origin.xz, dir) - w1.x) * 0.5, dot(origin.xz, side)) * (w1.y * 0.125);
		float g = FELLOW_WIND_GUSTS_READ(guv).r;
		float speed = w0.z * max(0.0, 1.0 + w0.w * clamp((g - 0.5) * 3.0, -1.0, 1.0));
		force = speed * speed * 0.01; // 1 at 10 m/s

		// The bend at the top, a fraction of the height: steady with the force, softly limited.
		float b = p_bend * force;
		b = 0.75 * b / (0.75 + b);
		phase = fellow_wind_hash(origin.xz) * TWO_PI;
		freq = clamp(1.0 / sqrt(height_w), 0.15, 3.0); // Hz: a tall tree slower than a blade of grass
		along = b * (0.75 + 0.25 * sin(TWO_PI * freq * p_time + phase));
		r_bend = along * h / 0.75; // 0..1: how far this part of the plant is bent
		float across = b * 0.15 * sin(TWO_PI * freq * 1.37 * p_time + phase * 1.7);
		top = (dir * along + side * across) * height_w;
	}
	if (pushed || trampled) {
		// Decision 0515: pushed aside as far as the plant bends (WIND_BEND: trees, 0.1 or less, not at all; bushes and
		// grass, 0.3 or more, wholly), with the wind's bend within the wind's own reach (MultiMesh culling's bound).
		// Decision 0520: trampled the same.
		vec2 push = vec2(0.0);
		if (pushed) {
			push = fellow_push_top(origin, height_w, p_prev);
		}
		if (trampled) {
			push += fellow_trample_top(origin, height_w);
		}
		push *= smoothstep(0.1, 0.3, p_bend);
		top += push;
		float l = length(top);
		float most = 0.76 * height_w;
		top = l > most ? top * (most / l) : top;
		r_bend = min(along + length(push) / height_w, 0.75) * h / 0.75;
	}
	vec3 d = vec3(top.x, 0.0, top.y) * (h * h);
	r_tilt = vec3(top.x, 0.0, top.y) * (2.0 * h / height_w);
	d.y = -0.5 * dot(d.xz, d.xz) / max(h * height_w, 0.01); // the stem keeps its length
	if (!wind_on) {
		return d;
	}

	// Branches: away from the stem, swaying at their own phases (coherent over a branch).
	float r = min(length(p_local.xz) / height, 1.0);
	float bp = phase + dot(p_local, vec3(0.7, 0.4, 0.6)) * 2.0;
	float branch = r * h * (0.03 + 0.08 * min(force, 2.0)) * height_w;
	d += vec3(dir.x, 0.0, dir.y) * (branch * sin(TWO_PI * freq * 2.7 * p_time + bp)) + vec3(0.0, branch * 0.4 * cos(TWO_PI * freq * 2.1 * p_time + bp), 0.0);

	// Leaves: a flutter along their normals, a few hertz, a phase per vertex.
	if (p_flutter > 0.0) {
		float lh = fellow_wind_hash(p_local.xz * 17.0 + p_local.y * 5.3);
		float fl = sin(TWO_PI * (4.0 + 3.0 * lh) * p_time + lh * 37.0);
		// At most 0.24 m (MultiMesh culling's bound for wind materials).
		d += p_normal_world * (fl * min(p_flutter * w1.z, 4.0) * 0.03 * sqrt(min(force, 4.0)) * min(height_w, 1.0));
	}
	return d;
}
