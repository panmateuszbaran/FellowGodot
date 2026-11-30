// FellowEngine: thin covers in SDFGI (docs/decisions/0437-gi-thin-covers.md; RendererRD::FellowGICover). Before
// including, define FELLOW_GI_COVER_BINDING: the covers' uniform buffer at that binding of set 0, their masks at the next.
// A cover is a box around thin cloth whose mid-plane (z = 0 in its unit box) carries the share of each texel the cloth
// covers. The cloth stays in SDFGI's cells (their light is the cloth's); a ray of the field that ends on a cell of it
// keeps going past it for the share the mask leaves open where the ray crosses the plane, and takes the cloth's light for
// the rest.

#define FELLOW_GI_COVER_MAX 64

struct FellowGICover {
	vec4 to_local0; // rows of the affine map from world space to the cover's unit box [-0.5, 0.5]^3 (z: its thin axis)
	vec4 to_local1;
	vec4 to_local2;
	vec4 params; // x the strength, y the mask's layer
};

layout(set = 0, binding = FELLOW_GI_COVER_BINDING, std140) uniform FellowGICovers {
	uvec4 count; // x: the covers
	FellowGICover data[FELLOW_GI_COVER_MAX];
}
fellow_gi_covers;

layout(set = 0, binding = FELLOW_GI_COVER_BINDING + 1) uniform texture2DArray fellow_gi_cover_masks;

bool fellow_gi_cover_passed(uvec2 p_passed, uint p_i) {
	return ((p_i < 32u ? p_passed.x : p_passed.y) & (1u << (p_i & 31u))) != 0u;
}

uvec2 fellow_gi_cover_pass(uvec2 p_passed, uint p_i) {
	return p_i < 32u ? uvec2(p_passed.x | (1u << p_i), p_passed.y) : uvec2(p_passed.x, p_passed.y | (1u << (p_i - 32u)));
}

// The covers whose box, widened by p_margin metres across its cloth (along its z), holds p_point (world): a ray starting
// there leaves its own cloth.
uvec2 fellow_gi_covers_holding(vec3 p_point, float p_margin) {
	uvec2 holding = uvec2(0u);
	uint n = min(fellow_gi_covers.count.x, uint(FELLOW_GI_COVER_MAX));
	for (uint i = 0u; i < n; i++) {
		vec4 r0 = fellow_gi_covers.data[i].to_local0;
		vec4 r1 = fellow_gi_covers.data[i].to_local1;
		vec4 r2 = fellow_gi_covers.data[i].to_local2;
		vec3 p = vec3(dot(r0.xyz, p_point) + r0.w, dot(r1.xyz, p_point) + r1.w, dot(r2.xyz, p_point) + r2.w);
		vec3 m = vec3(0.5, 0.5, 0.5 + p_margin * length(r2.xyz)); // widened across the cloth only
		if (all(lessThanEqual(abs(p), m))) {
			holding = fellow_gi_cover_pass(holding, i);
		}
	}
	return holding;
}

// Whose cloth a ray from p_from (world) along p_dir (unit) ended on at p_hit: the first cover whose box, widened by
// p_margin metres across its cloth (along its z: the cells around the cloth), holds the hit (-1: none). r_cover the share of the light its cloth stops
// there (the mask where the ray crosses the mid-plane, or under the hit, times the strength; 0 for a cover in p_passed,
// whose cloth the ray has gone through already), r_exit where the ray leaves the widened box (m from p_from).
int fellow_gi_cover_hit(vec3 p_from, vec3 p_dir, vec3 p_hit, float p_margin, uvec2 p_passed, sampler p_sampler, out float r_cover, out float r_exit) {
	r_cover = 0.0;
	r_exit = 0.0;
	uint n = min(fellow_gi_covers.count.x, uint(FELLOW_GI_COVER_MAX));
	for (uint i = 0u; i < n; i++) {
		vec4 r0 = fellow_gi_covers.data[i].to_local0;
		vec4 r1 = fellow_gi_covers.data[i].to_local1;
		vec4 r2 = fellow_gi_covers.data[i].to_local2;
		vec3 h = vec3(dot(r0.xyz, p_hit) + r0.w, dot(r1.xyz, p_hit) + r1.w, dot(r2.xyz, p_hit) + r2.w);
		vec3 m = vec3(0.5, 0.5, 0.5 + p_margin * length(r2.xyz)); // widened across the cloth only
		if (any(greaterThan(abs(h), m))) {
			continue;
		}
		vec3 o = vec3(dot(r0.xyz, p_from) + r0.w, dot(r1.xyz, p_from) + r1.w, dot(r2.xyz, p_from) + r2.w);
		vec3 d = vec3(dot(r0.xyz, p_dir), dot(r1.xyz, p_dir), dot(r2.xyz, p_dir));
		// Where the ray leaves the widened box.
		vec3 dd = mix(vec3(1e-9), d, greaterThan(abs(d), vec3(1e-9)));
		vec3 t_far = (sign(dd) * m - o) / dd;
		r_exit = min(t_far.x, min(t_far.y, t_far.z));
		if (fellow_gi_cover_passed(p_passed, i)) {
			return int(i);
		}
		vec2 uv = h.xy + 0.5;
		if (abs(d.z) > 1e-6) {
			float tz = -o.z / d.z;
			if (tz > 0.0) {
				uv = o.xy + d.xy * tz + 0.5;
			}
		}
		uv = clamp(uv, vec2(0.0), vec2(1.0));
		float cover = textureLod(sampler2DArray(fellow_gi_cover_masks, p_sampler), vec3(uv, fellow_gi_covers.data[i].params.y), 0.0).r;
		r_cover = clamp(cover * fellow_gi_covers.data[i].params.x, 0.0, 1.0);
		return int(i);
	}
	return -1;
}
