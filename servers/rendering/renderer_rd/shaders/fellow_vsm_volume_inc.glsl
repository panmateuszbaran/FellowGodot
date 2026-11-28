// FellowEngine milestone 258 (docs/decisions/0399-vsm-replaces-cascades.md): the view's virtual shadow map (decision
// 0396) read by volumes — the volumetric fog, the gas volumes' smoke — as the colour passes read it
// (scene_forward_clustered_inc.glsl), so that the light's cascades can go undrawn. The includer defines
// FELLOW_VSM_SET, FELLOW_VSM_POOL_BINDING and FELLOW_VSM_BUFFER_BINDING and enables GL_EXT_samplerless_texture_functions.

struct FellowVSMHeader {
	uint levels;
	uint light_index; // in the directional lights' buffer
	uint pool_pages; // per side
	uint flags; // 1: an orthogonal view; 2: the cascades drawn this frame; bits 8-15: the first coarse level
	float texel0; // level 0's texel (m)
	float lod_bias;
	float footprint; // a pixel's size (m) per metre of depth (orthogonal: its size)
	float max_distance; // the view depth beyond which there is no shadow
	int h_top_fixed;
	int cam_h_fixed; // the view's camera's height towards the light (fixed point, rounded)
	float cam_h_frac; // and what was rounded away (fixed point units)
	float soft_radius;
	vec4 axis_x; // the light's axes in view space (z towards the light)
	vec4 axis_y;
	vec4 axis_z;
	vec4 origin[16]; // xy: the camera in each level's window, in that level's texels
};

layout(set = FELLOW_VSM_SET, binding = FELLOW_VSM_POOL_BINDING) uniform utexture2D fellow_vsm_pool;
layout(set = FELLOW_VSM_SET, binding = FELLOW_VSM_BUFFER_BINDING, std430) restrict readonly buffer FellowVSMBuffer {
	FellowVSMHeader header;
	uint table[]; // levels * 64 * 64: 0 none, else the physical page + 1 (| flags in the high bits)
}
fellow_vsm;

// A volume's cell size at a view-space point, from its share of the screen's pixels (p_pixels: the pixels a cell spans).
float fellow_vsm_cell_size(vec3 p_view_pos, float p_pixels) {
	return (bool(fellow_vsm.header.flags & 1u) ? fellow_vsm.header.footprint : -p_view_pos.z * fellow_vsm.header.footprint) * p_pixels;
}

// The light reaching a point (view space) through the map: its height against the highest caster's in the texel over it,
// faded as the cascades' volumes fade it (p_fade per metre the caster stands over it); on the finest level a cell of
// p_cell_size asks for with its page resident, else a coarser one (the coarse levels only where the cascades are not
// drawn). -1 where no level has it: the cascades then, or no shadow where they are not drawn
// (fellow_vsm_cascades_drawn()).
float fellow_vsm_volume_shadow(vec3 p_view_pos, float p_cell_size, float p_fade) {
	if (-p_view_pos.z > fellow_vsm.header.max_distance) {
		return -1.0;
	}
	int levels = int(fellow_vsm.header.levels);
	float texel0 = fellow_vsm.header.texel0;
	int l = clamp(int(ceil(log2(max(p_cell_size / texel0, 1e-8)) + fellow_vsm.header.lod_bias)), 0, levels - 1);
	int l_own = l;
	int coarse_from = int((fellow_vsm.header.flags >> 8) & 0xffu);
	bool cascades = (fellow_vsm.header.flags & 2u) != 0u;
	vec3 ax = fellow_vsm.header.axis_x.xyz;
	vec3 ay = fellow_vsm.header.axis_y.xyz;
	vec3 az = fellow_vsm.header.axis_z.xyz;
	uint pool_pages = fellow_vsm.header.pool_pages;
	for (; l < levels; l++) {
		if (cascades && l > l_own && l >= coarse_from) {
			break;
		}
		float t = texel0 * exp2(float(l));
		ivec2 k = ivec2(floor(fellow_vsm.header.origin[l].xy + vec2(dot(ax, p_view_pos), dot(ay, p_view_pos)) / t));
		ivec2 pg = k >> 7;
		if (any(lessThan(pg, ivec2(0))) || any(greaterThanEqual(pg, ivec2(64)))) {
			continue;
		}
		uint e = fellow_vsm.table[uint(l) * 4096u + uint(pg.y) * 64u + uint(pg.x)];
		if (e == 0u) {
			continue;
		}
		uint phys = (e & 0x00ffffffu) - 1u;
		uint s = texelFetch(fellow_vsm_pool, ivec2(int(phys % pool_pages), int(phys / pool_pages)) * 128 + (k & 127), 0).r;
		if (s == 0u) {
			return 1.0; // no caster over it
		}
		float above = (float(int(s - 0x80000000u) - fellow_vsm.header.cam_h_fixed) - fellow_vsm.header.cam_h_frac - dot(az, p_view_pos) * 1024.0) * (1.0 / 1024.0);
		return exp(-max(above, 0.0) * p_fade);
	}
	return -1.0;
}

bool fellow_vsm_cascades_drawn() {
	return (fellow_vsm.header.flags & 2u) != 0u;
}
