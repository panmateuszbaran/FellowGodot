#[compute]

#version 450

#VERSION_DEFINES

// FellowEngine virtual shadow maps (docs/decisions/0396-virtual-shadow-maps.md).
// MODE_CLEAR: the physical pages whose static layer is drawn this frame, emptied (0: no caster) before their passes.
// MODE_COPY: the pages made again this frame: their static layer (pool A) copied into the pages read (pool B), before
// the dynamic casters are drawn over them.
// MODE_MARK: the pages the view's pixels look up, from the depth pre-pass: each pixel's level as the colour passes
// choose it (fellow_vsm_shadow() in scene_forward_clustered.glsl), its page and the pages its filter and normal offset
// reach (and the soft shadows' search level's, milestone 259), as bits (levels * 64 * 64, level by level, row by row),
// read back for the scene cull.

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

#ifdef MODE_CLEAR

layout(r32ui, set = 0, binding = 0) uniform restrict writeonly uimage2D pool;

layout(set = 0, binding = 1, std430) buffer restrict readonly ClearList {
	uint pages[];
}
clear_list;

layout(push_constant, std430) uniform Params {
	uint pool_pages;
	uint count;
	uint pad[2];
}
params;

void main() {
	uint i = gl_GlobalInvocationID.z;
	if (i >= params.count) {
		return;
	}
	uint phys = clear_list.pages[i];
	ivec2 base = ivec2(int(phys % params.pool_pages), int(phys / params.pool_pages)) * 128;
	imageStore(pool, base + ivec2(gl_GlobalInvocationID.xy), uvec4(0u));
}

#endif

#ifdef MODE_COPY

layout(r32ui, set = 0, binding = 0) uniform restrict readonly uimage2D pool_static;
layout(r32ui, set = 0, binding = 2) uniform restrict writeonly uimage2D pool_read;

layout(set = 0, binding = 1, std430) buffer restrict readonly CopyList {
	uint pages[];
}
copy_list;

layout(push_constant, std430) uniform Params {
	uint pool_pages;
	uint count;
	uint pad[2];
}
params;

void main() {
	uint i = gl_GlobalInvocationID.z;
	if (i >= params.count) {
		return;
	}
	uint phys = copy_list.pages[i];
	ivec2 p = ivec2(int(phys % params.pool_pages), int(phys / params.pool_pages)) * 128 + ivec2(gl_GlobalInvocationID.xy);
	imageStore(pool_read, p, imageLoad(pool_static, p));
}

#endif

#ifdef MODE_MARK

struct FellowVSMHeader {
	uint levels;
	uint light_index;
	uint pool_pages;
	uint flags;
	float texel0;
	float lod_bias;
	float footprint;
	float max_distance;
	int h_top_fixed;
	int cam_h_fixed;
	float cam_h_frac;
	float soft_radius;
	vec4 axis_x;
	vec4 axis_y;
	vec4 axis_z;
	vec4 origin[16];
};

layout(set = 0, binding = 0) uniform sampler2D depth_buffer;

layout(set = 0, binding = 1, std430) buffer restrict readonly VSM {
	FellowVSMHeader header;
}
vsm;

layout(set = 0, binding = 2, std430) buffer restrict Requests {
	uint bits[];
}
requests;

layout(push_constant, std430) uniform Params {
	mat4 inv_projection; // NDC (x, y, depth * 2 - 1) to view
	ivec2 size;
	ivec2 pad;
}
params;

void mark(int p_level, ivec2 p_page) {
	if (any(lessThan(p_page, ivec2(0))) || any(greaterThanEqual(p_page, ivec2(64)))) {
		return;
	}
	uint index = uint(p_level) * 4096u + uint(p_page.y) * 64u + uint(p_page.x);
	atomicOr(requests.bits[index >> 5], 1u << (index & 31u));
}

void main() {
	ivec2 p = ivec2(gl_GlobalInvocationID.xy);
	if (any(greaterThanEqual(p, params.size))) {
		return;
	}
	float d = texelFetch(depth_buffer, p, 0).r;
	if (d <= 0.0) {
		return; // sky (reverse Z)
	}
	vec2 uv = (vec2(p) + 0.5) / vec2(params.size);
	vec4 v = params.inv_projection * vec4(uv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
	vec3 vertex = v.xyz / v.w;
	float z = -vertex.z;
	if (z > vsm.header.max_distance) {
		return;
	}
	int levels = int(vsm.header.levels);
	float texel0 = vsm.header.texel0;
	float size = bool(vsm.header.flags & 1u) ? vsm.header.footprint : z * vsm.header.footprint;
	int l = clamp(int(ceil(log2(max(size / texel0, 1e-8)) + vsm.header.lod_bias)), 0, levels - 1);
	float t = texel0 * exp2(float(l));
	vec2 tc = vsm.header.origin[l].xy + vec2(dot(vsm.header.axis_x.xyz, vertex), dot(vsm.header.axis_y.xyz, vertex)) / t;
	// The filter's texels (two around) and the normal offset (1.5 texels), with a texel to spare.
	ivec2 a = ivec2(floor(tc - 4.5)) >> 7;
	ivec2 b = ivec2(floor(tc + 4.5)) >> 7;
	for (int y = a.y; y <= b.y; y++) {
		for (int x = a.x; x <= b.x; x++) {
			mark(l, ivec2(x, y));
		}
	}
	// Milestone 259: the soft shadows' blocker search (fellow_vsm_soft()): its level's pages within its radius, a texel
	// and the normal offset to spare.
	float radius = vsm.header.soft_radius;
	if (radius > 0.0) {
		int ls = clamp(int(ceil(log2(max(radius / (16.0 * texel0), 1e-8)))), l, levels - 1);
		if (ls > l) {
			float ts = texel0 * exp2(float(ls));
			vec2 tcs = vsm.header.origin[ls].xy + vec2(dot(vsm.header.axis_x.xyz, vertex), dot(vsm.header.axis_y.xyz, vertex)) / ts;
			float reach = radius / ts + 2.0;
			ivec2 sa = ivec2(floor(tcs - reach)) >> 7;
			ivec2 sb = ivec2(floor(tcs + reach)) >> 7;
			for (int y = sa.y; y <= sb.y; y++) {
				for (int x = sa.x; x <= sb.x; x++) {
					mark(ls, ivec2(x, y));
				}
			}
		}
	}
}

#endif

#ifdef MODE_MARK_LOCAL

// Milestone 308 (decision 0459): the pages of spot lights' maps the view's pixels look up, each pixel's mip as the colour
// passes choose it (fellow_vsm_local_shadow()), its page and the pages its filter and normal offset reach; bits per map
// (VSM_LOCAL_MAP_WORDS words each: mip 0's 64 x 64 pages, then each coarser mip's).

struct FellowVSMLocalHeader {
	uint count;
	uint pool_pages;
	float lod_bias;
	float footprint;
	uint flags;
	uint pad0;
	uint pad1;
	uint pad2;
};

struct FellowVSMLocalMap {
	mat4 view_to_light;
	float tan_half;
	float z_near;
	float range;
	uint flags;
	float texel0;
	float light_size;
	float pad1;
	float pad2;
};

layout(set = 0, binding = 0) uniform sampler2D depth_buffer;

layout(set = 0, binding = 1, std430) buffer restrict readonly Maps {
	FellowVSMLocalHeader header;
	FellowVSMLocalMap maps[32];
}
local_maps;

layout(set = 0, binding = 2, std430) buffer restrict Requests {
	uint bits[];
}
requests;

layout(push_constant, std430) uniform Params {
	mat4 inv_projection; // NDC (x, y, depth * 2 - 1) to view
	ivec2 size;
	ivec2 pad;
}
params;

const int mip_offset[7] = int[](0, 4096, 5120, 5376, 5440, 5456, 5460);

void main() {
	ivec2 p = ivec2(gl_GlobalInvocationID.xy);
	if (any(greaterThanEqual(p, params.size))) {
		return;
	}
	float depth = texelFetch(depth_buffer, p, 0).r;
	if (depth <= 0.0) {
		return; // sky (reverse Z)
	}
	vec2 uv = (vec2(p) + 0.5) / vec2(params.size);
	vec4 v = params.inv_projection * vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
	vec3 vertex = v.xyz / v.w;
	float pixel = -vertex.z * local_maps.header.footprint;
	uint count = min(local_maps.header.count, 32u);
	for (uint i = 0u; i < count; i++) {
		if ((local_maps.maps[i].flags & 1u) == 0u) {
			continue;
		}
		vec3 lp = (local_maps.maps[i].view_to_light * vec4(vertex, 1.0)).xyz;
		float d = -lp.z;
		if (d < local_maps.maps[i].z_near || dot(lp, lp) > local_maps.maps[i].range * local_maps.maps[i].range) {
			continue;
		}
		vec2 t = lp.xy / (d * local_maps.maps[i].tan_half);
		if ((local_maps.maps[i].flags & 2u) != 0u ? max(abs(t.x), abs(t.y)) > 1.0 : dot(t, t) > 1.0) {
			continue; // (outside the cone, or the cube face)
		}
		int m = clamp(int(ceil(log2(max(pixel / (d * local_maps.maps[i].texel0), 1e-8)) + local_maps.header.lod_bias)), 0, 6);
		int side = 64 >> m;
		vec2 tc = (t * 0.5 + 0.5) * float(8192 >> m);
		// (milestone 312: a sized light's filter may take this mip too, within 8 texels and 2)
		float reach_m = local_maps.maps[i].light_size > 0.0 ? 10.5 : 4.5;
		ivec2 a = clamp(ivec2(floor(tc - reach_m)) >> 7, ivec2(0), ivec2(side - 1));
		ivec2 b = clamp(ivec2(floor(tc + reach_m)) >> 7, ivec2(0), ivec2(side - 1));
		uint base = i * 171u * 32u + uint(mip_offset[m]);
		for (int y = a.y; y <= b.y; y++) {
			for (int x = a.x; x <= b.x; x++) {
				uint index = base + uint(y * side + x);
				atomicOr(requests.bits[index >> 5], 1u << (index & 31u));
			}
		}
		// Decision 0461: a light with a size — its soft shadows' blocker search, on the mip fitting its radius (as the colour
		// passes choose them), within that radius and two texels.
		float size = local_maps.maps[i].light_size;
		if (size > 0.0) {
			float r_s = size * (1.0 / (0.3 * d) - 1.0 / d);
			int ms = clamp(int(ceil(log2(max(r_s / (8.0 * local_maps.maps[i].texel0), 1e-8)))), m, 6);
			int sides = 64 >> ms;
			float res_s = float(8192 >> ms);
			vec2 tcs = (t * 0.5 + 0.5) * res_s;
			float reach = r_s * 0.5 / local_maps.maps[i].tan_half * res_s + 2.0;
			ivec2 sa = clamp(ivec2(floor(tcs - reach)) >> 7, ivec2(0), ivec2(sides - 1));
			ivec2 sb = clamp(ivec2(floor(tcs + reach)) >> 7, ivec2(0), ivec2(sides - 1));
			uint bases = i * 171u * 32u + uint(mip_offset[ms]);
			for (int y = sa.y; y <= sb.y; y++) {
				for (int x = sa.x; x <= sb.x; x++) {
					uint index = bases + uint(y * sides + x);
					atomicOr(requests.bits[index >> 5], 1u << (index & 31u));
				}
			}
			// Milestone 312 (decision 0463): the filter's pages on the mips between the pixel's and the search's — it takes
			// the mip whose texels are about a quarter of its radius (so at most 8 of them: the radius is bounded by the
			// search's), within 8 texels and 2 of the receiver. The colour passes ask for none (an atomic in the opaque pass
			// costs its early depth test).
			for (int mf = m + 1; mf < ms; mf++) {
				int sidef = 64 >> mf;
				vec2 tcf = (t * 0.5 + 0.5) * float(8192 >> mf);
				ivec2 fa = clamp(ivec2(floor(tcf - 10.5)) >> 7, ivec2(0), ivec2(sidef - 1));
				ivec2 fb = clamp(ivec2(floor(tcf + 10.5)) >> 7, ivec2(0), ivec2(sidef - 1));
				uint basef = i * 171u * 32u + uint(mip_offset[mf]);
				for (int y = fa.y; y <= fb.y; y++) {
					for (int x = fa.x; x <= fb.x; x++) {
						uint index = basef + uint(y * sidef + x);
						atomicOr(requests.bits[index >> 5], 1u << (index & 31u));
					}
				}
			}
		}
	}
}

#endif
