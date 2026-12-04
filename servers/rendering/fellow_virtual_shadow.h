/**************************************************************************/
/*  fellow_virtual_shadow.h                                               */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#pragma once

#include "core/math/transform_3d.h"
#include "core/math/vector3.h"
#include "core/object/object_id.h"
#include "core/os/mutex.h"
#include "core/templates/hash_map.h"
#include "core/templates/local_vector.h"
#include "core/templates/paged_array.h"
#include "core/templates/rid.h"
#include "core/templates/safe_refcount.h"
#include "servers/rendering/fellow_settings.h"

class RenderGeometryInstance;

// FellowEngine virtual shadow maps (docs/decisions/0396-virtual-shadow-maps.md): the first directional light's shadow
// as clipmap levels of 128 x 128 texel pages, each level's texels twice the size of the one before, around the camera;
// only the pages the view's pixels look up are allocated in a physical pool and drawn, and they are kept (cached) until
// something in them changes. The view's depth pre-pass marks the pages its pixels need (on the GPU, read back a few
// frames late); the scene cull allocates them, finds what must be drawn again, and hands the renderer one pass per
// level with pages to draw. Apart from fellow_settings.h (included by the whole engine through rendering_server.h).
namespace Fellow {

static constexpr int VSM_PAGE = 128; // texels per page side
static constexpr int VSM_WINDOW = 64; // pages per level side (a level spans 8192 texels around the camera)
static constexpr int VSM_MAX_LEVELS = 16;
static constexpr int VSM_REGION = 16; // pages per pass side at most (a pass draws at most 2048 x 2048 texels)
static constexpr float VSM_DEPTH_SCALE = 1024.0f; // the pool's depths: heights towards the light in 1/1024 m
// A page table entry: the physical page + 1, and whether this frame draws the page's static layer again (pool A: the
// static casters) and makes the page read (pool B) again (its static layer copied, the dynamic casters drawn over it).
static constexpr uint32_t VSM_ENTRY_STATIC_DRAWN = 1u << 30;
static constexpr uint32_t VSM_ENTRY_DRAWN = 1u << 29;
static constexpr uint32_t VSM_ENTRY_STATIC_ONLY = 1u << 28; // milestone 260: the page holds the static casters alone
static constexpr uint32_t VSM_ENTRY_PHYS_MASK = 0x00ffffffu;

// On: the first shadowed directional light's shadow from the virtual shadow map where its pages are resident, from
// its cascades elsewhere. Changes the image (shadows sharp at every distance). Read every frame.
inline bool vsm_enabled() {
	return GLOBAL_GET_CACHED(bool, "rendering/fellow/shadows/virtual/enabled");
}

inline int vsm_levels() {
	return CLAMP((int)GLOBAL_GET_CACHED(int, "rendering/fellow/shadows/virtual/levels"), 1, VSM_MAX_LEVELS);
}

// The finest level's texel (metres); level l's is this times 2^l.
inline float vsm_texel_size() {
	return MAX(0.0001f, (float)GLOBAL_GET_CACHED(float, "rendering/fellow/shadows/virtual/texel_size"));
}

// The physical pool's side in texels (a multiple of the page's): (side / 128)^2 pages, 4 bytes a texel.
inline int vsm_pool_size() {
	const int s = CLAMP((int)GLOBAL_GET_CACHED(int, "rendering/fellow/shadows/virtual/pool_size"), 1024, 16384);
	return (s / VSM_PAGE) * VSM_PAGE;
}

// Levels added to the one a pixel's footprint asks for (> 0: coarser, fewer pages).
inline float vsm_lod_bias() {
	return (float)GLOBAL_GET_CACHED(float, "rendering/fellow/shadows/virtual/lod_bias");
}

// At most this many pages allocated (and drawn for the first time) a frame.
inline int vsm_max_new_pages() {
	return MAX(1, (int)GLOBAL_GET_CACHED(int, "rendering/fellow/shadows/virtual/max_new_pages_per_frame"));
}

// Milestone 258: the levels whose texel is at least this (metres) keep every page within the shadow's max distance of
// the camera resident, whatever the view asks for (0: none) — a pixel whose own pages are not there yet (a turn, a cut,
// a transparent surface) finds one of them instead of the cascades. Dynamic casters are not drawn on them.
inline float vsm_coarse_texel() {
	return MAX(0.0f, (float)GLOBAL_GET_CACHED(float, "rendering/fellow/shadows/virtual/coarse_texel_size"));
}

// Milestone 258: with the coarse pages, the light's cascades are not drawn while every coarse page is resident (the
// views the map serves; not with volumetric fog, which reads the cascades).
inline bool vsm_replace_cascades() {
	return GLOBAL_GET_CACHED(bool, "rendering/fellow/shadows/virtual/replace_cascades");
}

// Milestone 260: the near band. The near_band_levels levels under the coarse ones keep resident, whatever the view's
// pixels ask for, a square across the light around the camera, as far as a pixel there may take its shadow from them
// while its own pages are missing (a turn, a cut: they are marked and read back a few frames late): level l's texel at
// most near_band_ratio times the pixel's, so level l reaches 2 x its texel / (ratio x a pixel's size per metre of
// depth). Static casters only where no pixel asks for a page. 0: none (the cascades stand in while the camera turns).
inline float vsm_near_band_ratio() {
	return MAX(0.0f, (float)GLOBAL_GET_CACHED(float, "rendering/fellow/shadows/virtual/near_band_ratio"));
}
inline int vsm_near_band_levels() {
	return CLAMP((int)GLOBAL_GET_CACHED(int, "rendering/fellow/shadows/virtual/near_band_levels"), 0, VSM_MAX_LEVELS);
}

// Milestone 262: the transparent pass's surfaces (not in the depth pre-pass) mark the pages they look up.
// Milestone 264: a caster whose shadow (its box across the light) spans fewer than this many of a level's texels is not
// drawn on that level, nor do its changes draw that level's pages again; 0: every caster on every level.
inline float vsm_min_caster_texels() {
	return MAX(0.0f, (float)GLOBAL_GET_CACHED(float, "rendering/fellow/shadows/virtual/min_caster_texels"));
}

// Milestone 268: under a temporal filter the soft shadows' filter takes every other tap of its kernel.
inline bool vsm_soft_half_taps_temporal() {
	return GLOBAL_GET_CACHED(bool, "rendering/fellow/shadows/virtual/soft_half_taps_temporal");
}

// Milestone 263: the pages under the near band no pixel asks for any more hold the static casters alone, as the band's.
inline bool vsm_unasked_static() {
	return GLOBAL_GET_CACHED(bool, "rendering/fellow/shadows/virtual/unasked_static");
}

// Milestone 270: the pages under the dynamic casters the camera sees, on the levels the pixels around them ask for, asked
// for in the frame (not a few frames late, when its requests are read back): a view turned back to, or cut to, has its
// people's shadows in its first frames.
inline bool vsm_predict_dynamic() {
	return GLOBAL_GET_CACHED(bool, "rendering/fellow/shadows/virtual/predict_dynamic");
}

// Milestone 270: a page holding the static casters alone (the near band's, the coarse levels', those no pixel asks for)
// is marked so in the table (the soft shadows look past it to a coarser level) only while a dynamic caster is over it:
// without one it is whole.
inline bool vsm_complete_static_pages() {
	return GLOBAL_GET_CACHED(bool, "rendering/fellow/shadows/virtual/complete_static_pages");
}

inline bool vsm_mark_transparent() {
	return GLOBAL_GET_CACHED(bool, "rendering/fellow/shadows/virtual/mark_transparent");
}

// Milestone 259: the sun's shadows through the map soft as its cascades' are (a light with an angular size and a shadow
// blur, the soft shadow filter's quality above hard): a blocker search within this distance's (metres, along the light)
// worth of the light's angular size, a penumbra from the blockers' height over the receiver. 0: sharp.
inline float vsm_soft_distance() {
	if (!GLOBAL_GET_CACHED(bool, "rendering/fellow/shadows/virtual/soft")) {
		return 0.0f;
	}
	return MAX(0.0f, (float)GLOBAL_GET_CACHED(float, "rendering/fellow/shadows/virtual/soft_search_distance"));
}

// What the scene cull hands the renderer for one view and frame.
struct VSMFrame {
	bool active = false;
	RID light_instance;
	uint64_t frame = 0;
	uint32_t state_id = 0; // a new id: the pool's content is not the state's (nothing resident was drawn into it)
	int levels = 0;
	float texel0 = 0.0f;
	float lod_bias = 0.0f;
	float max_distance = 0.0f; // beyond it, no shadow (the light's)
	int pool_pages = 0; // per side
	// Light space: x and y across the light, z towards it.
	Vector3 axis_x, axis_y, axis_z;
	// The passes' cameras sit at h_top (light-space z) and see down to h_bottom (casters above h_top are flattened onto
	// it, as stock's shadows pancake them).
	double h_top = 0.0;
	double h_bottom = 0.0;
	int32_t window[VSM_MAX_LEVELS][2] = {}; // each level's first page (absolute page coordinates)
	double window_origin[VSM_MAX_LEVELS][2] = {}; // its corner across the light (m)
	float origin[VSM_MAX_LEVELS][2] = {}; // the camera in each level's window (its texels)
	Vector3 cam_origin; // the view's camera
	// Heights towards the light in the pool's fixed point (VSM_DEPTH_SCALE): the passes' top, the camera's (and the
	// fraction rounded away).
	int32_t h_top_fixed = 0;
	int32_t cam_h_fixed = 0;
	float cam_h_frac = 0.0f;
	// levels * VSM_WINDOW^2 entries: 0 none; else the physical page + 1, | VSM_ENTRY_STATIC_DRAWN, | VSM_ENTRY_DRAWN,
	// | VSM_ENTRY_STATIC_ONLY.
	LocalVector<uint32_t> table;
	LocalVector<uint32_t> clear_pages; // physical pages whose static layer is drawn again this frame (cleared before)
	LocalVector<uint32_t> copy_pages; // physical pages made again this frame (their static layer copied, then drawn over)
	// A pass draws the casters of a rectangle of one level's window (window page coordinates, at most VSM_REGION
	// pages a side) into its pages drawn this frame.
	struct Pass {
		int level = 0;
		bool dynamic = false; // into the pages read (the dynamic casters), else into the static layers
		int32_t page_min[2] = {};
		int32_t page_max[2] = {}; // inclusive
		PagedArray<RenderGeometryInstance *> *instances = nullptr;
	};
	LocalVector<Pass> passes; // the static passes, then from first_dynamic_pass the dynamic ones
	uint32_t first_dynamic_pass = 0;
	// Milestone 258: the first coarse level (levels: none) — a pixel's fallback when its own pages are missing, used
	// over the cascades only where they are not drawn (cascades_drawn false: the map replaces them this frame).
	int coarse_from = 0;
	bool cascades_drawn = true;
	// Counters for fellow_get_stats().
	uint32_t resident = 0;
	uint32_t drawn = 0;
};

// The pages a view's pixels asked for, read back from the GPU.
struct VSMRequests {
	uint64_t frame = 0;
	uint32_t state_id = 0;
	int levels = 0;
	float footprint = 0.0f; // a pixel's size per metre of depth the pages were marked with
	int32_t window[VSM_MAX_LEVELS][2] = {};
	Vector<uint8_t> bits; // levels * VSM_WINDOW^2 bits, level by level, row by row
};

struct VSMStore {
	Mutex mutex;
	HashMap<ObjectID, VSMRequests> requests;
	HashMap<ObjectID, uint8_t> lost; // render buffers whose pool no longer holds what their state thinks is resident
};

inline VSMStore &vsm_store() {
	static VSMStore store;
	return store;
}

// A readback's requests (an older frame's arriving after a newer one's is dropped).
inline void vsm_requests_set(ObjectID p_buffers, const VSMRequests &p_requests) {
	VSMStore &s = vsm_store();
	MutexLock lock(s.mutex);
	if (s.requests.size() > 64 && !s.requests.has(p_buffers)) {
		s.requests.clear(); // (render buffers freed long ago)
	}
	const VSMRequests *old = s.requests.getptr(p_buffers);
	if (old != nullptr && old->frame > p_requests.frame) {
		return;
	}
	s.requests[p_buffers] = p_requests;
}

// The latest requests not taken yet.
inline bool vsm_requests_take(ObjectID p_buffers, VSMRequests &r_requests) {
	VSMStore &s = vsm_store();
	MutexLock lock(s.mutex);
	VSMRequests *r = s.requests.getptr(p_buffers);
	if (r == nullptr || r->bits.is_empty()) {
		return false;
	}
	r_requests = *r;
	r->bits.clear();
	return true;
}

// The renderer found a pool that does not hold its state's pages (made again: the render buffers were resized, the
// pool's size changed): the scene cull starts a new state for these render buffers.
inline void vsm_pool_lost(ObjectID p_buffers) {
	VSMStore &s = vsm_store();
	MutexLock lock(s.mutex);
	if (s.lost.size() > 64) {
		s.lost.clear();
	}
	s.lost[p_buffers] = 1;
}

inline bool vsm_pool_lost_take(ObjectID p_buffers) {
	VSMStore &s = vsm_store();
	MutexLock lock(s.mutex);
	return s.lost.erase(p_buffers);
}

struct VSMStats {
	SafeNumeric<uint64_t> resident;
	SafeNumeric<uint64_t> drawn;
	SafeNumeric<uint64_t> passes;
	SafeNumeric<uint64_t> requested;
	SafeNumeric<uint64_t> update_usec; // the scene cull's part, the last frame
	SafeNumeric<uint64_t> coarse; // milestone 258: the coarse pages kept resident, the last frame
	SafeNumeric<uint64_t> cascades_skipped; // frames whose cascades the map replaced (since start)
	SafeNumeric<uint64_t> band; // milestone 260: the near band's pages kept resident, the last frame
	SafeNumeric<uint64_t> movers; // milestone 263: the dynamic casters found, the last frame
	SafeNumeric<uint64_t> movers_gone; // dynamic casters gone since the frame before (static again, or gone): static layers drawn
	SafeNumeric<uint64_t> static_events; // static casters' changes taken (their boxes' static layers drawn), the last frame
	SafeNumeric<uint64_t> drawn_new; // milestone 263: pages allocated (drawn for the first time), the last frame
	SafeNumeric<uint64_t> drawn_static; // pages whose static layer was drawn (new ones among them), the last frame
	SafeNumeric<uint64_t> drawn_static_fine; // of them levels 0-2
	SafeNumeric<uint64_t> drawn_static_mid; // levels 3-5
	SafeNumeric<uint64_t> drawn_static_coarse; // levels 6 and over
	SafeNumeric<uint64_t> drawn_dyn_fine; // pages made again for their dynamic casters alone, levels 0-2, the last frame
	SafeNumeric<uint64_t> drawn_dyn_mid; // levels 3-5
	SafeNumeric<uint64_t> drawn_dyn_coarse; // levels 6 and over
	SafeNumeric<uint64_t> static_draws; // the casters drawn by the static passes (one per pass a caster is in), the last frame
	SafeNumeric<uint64_t> dynamic_draws; // by the dynamic passes
	SafeNumeric<uint64_t> dynamic_draws_fine; // of them on levels 0-2
	SafeNumeric<uint64_t> static_draws_coarse; // the static passes' on levels 6 and over
	SafeNumeric<uint64_t> scan_usec; // milestone 263: the scan of the scenario's instances for casters, the last frame
	SafeNumeric<uint64_t> instances; // the scenario's instances scanned
	SafeNumeric<uint64_t> candidates; // the casters near enough to the window found
	SafeNumeric<uint64_t> predicted_casters; // milestone 270: the dynamic casters the camera sees, their pages asked for, the last frame
	SafeNumeric<uint64_t> predicted_pages; // the pages so asked for that no pixel had (read back), the last frame
};

inline VSMStats &vsm_stats() {
	static VSMStats stats;
	return stats;
}

// Milestone 308 (docs/decisions/0459-local-virtual-shadow-maps.md): spot lights' shadows through virtual maps of their
// own (milestone 309, decision 0460: omni lights' too, a map for each face of their cube). A light's map is its shadow
// camera's square perspective view (its cone's angle; a cube face's 90 degrees), 8192 texels a side at mip 0 in
// 64 x 64 pages of 128 texels, and six coarser mips (mip m: 64 >> m pages a side); the view's pixels mark the pages
// they look up (as the sun's), the scene cull allocates them in a pool of their own and draws them when they are new or
// a caster over them changed. The colour passes take the light's shadow from the finest resident mip at or above the
// one a pixel's size asks for, else from the shadow atlas (still drawn). Each texel holds 1 / the nearest caster's depth
// along the light's axis (float bits; 0: none).
static constexpr int VSM_LOCAL_MAX_MAPS = 32;
static constexpr int VSM_LOCAL_MIPS = 7;
static constexpr int VSM_LOCAL_PAGES = 64; // mip 0's pages a side
static constexpr int VSM_LOCAL_MAP_ENTRIES = 4096 + 1024 + 256 + 64 + 16 + 4 + 1; // a map's table: every mip's pages
static constexpr int VSM_LOCAL_MAP_WORDS = (VSM_LOCAL_MAP_ENTRIES + 31) / 32; // a map's request bits, in words

inline int vsm_local_mip_offset(int p_mip) {
	static const int offsets[VSM_LOCAL_MIPS] = { 0, 4096, 5120, 5376, 5440, 5456, 5460 };
	return offsets[p_mip];
}

inline bool vsm_local_enabled() {
	return GLOBAL_GET_CACHED(bool, "rendering/fellow/shadows/virtual/local_lights");
}

// The local maps' pool's side in texels (a multiple of the page's).
inline int vsm_local_pool_size() {
	const int s = CLAMP((int)GLOBAL_GET_CACHED(int, "rendering/fellow/shadows/virtual/local_pool_size"), 1024, 16384);
	return (s / VSM_PAGE) * VSM_PAGE;
}

// Milestone 312 (decision 0463): the side in pages of the regions the dynamic passes cover (a power of two, 1-16).
inline int vsm_local_dynamic_region() {
	const int r = CLAMP((int)GLOBAL_GET_CACHED(int, "rendering/fellow/shadows/virtual/local_dynamic_region"), 1, 16);
	return r >= 16 ? 16 : (r >= 8 ? 8 : (r >= 4 ? 4 : (r >= 2 ? 2 : 1)));
}

// One spot light's map this frame (the scene cull's).
struct VSMLocalMap {
	RID light_instance;
	uint32_t map_id = 0; // a new id: the map's camera or its pages changed (requests marked before are dropped)
	Transform3D transform; // the light's camera (looking along -Z, orthonormal)
	float tan_half = 1.0f; // tan of the cone's angle: the map's half side at a depth of 1 m
	float z_near = 0.025f;
	float range = 1.0f;
	int face = -1; // -1 a spot light's map; 0-5 an omni light's face (+X, -X, +Y, -Y, +Z, -Z in the light's space)
	float light_size = 0.0f; // decision 0461: the light's radius times its shadow blur (soft shadows), else 0
	// VSM_LOCAL_MAP_ENTRIES: 0 none, else the physical page + 1 (| VSM_ENTRY_STATIC_DRAWN: its static layer drawn this
	// frame; | VSM_ENTRY_DRAWN: its dynamic casters drawn over the page read this frame, milestone 312). Milestone 314
	// (decision 0466): the scene cull's own table, read in place while this frame renders (null: not active); its
	// version counts the map's frames, and the entries [table_from, table_to) are all that differ from the version
	// before — what the renderer uploads when its buffer holds that one.
	const uint32_t *table = nullptr;
	uint64_t table_version = 0;
	uint32_t table_from = 0;
	uint32_t table_to = 0;
};

struct VSMLocalFrame {
	bool active = false;
	uint64_t frame = 0;
	uint32_t state_id = 0;
	int pool_pages = 0; // per side
	float lod_bias = 0.0f;
	VSMLocalMap maps[VSM_LOCAL_MAX_MAPS];
	int map_count = 0;
	// Milestone 312 (decision 0463): as the sun's map, each physical page has a static layer (the static pool) and the
	// page read; the static passes draw the static casters into the static layers, the pages made again are copied from
	// them, then the dynamic passes draw the dynamic casters over the copies.
	LocalVector<uint32_t> clear_pages; // physical pages whose static layer is drawn this frame (emptied before)
	LocalVector<uint32_t> copy_pages; // physical pages made again this frame (their static layer copied, then drawn over)
	struct Pass {
		int map = 0;
		int mip = 0;
		bool dynamic = false; // into the pages read (the dynamic casters), else into the static layers
		int32_t page_min[2] = {};
		int32_t page_max[2] = {}; // inclusive
		PagedArray<RenderGeometryInstance *> *instances = nullptr;
	};
	LocalVector<Pass> passes; // the static passes, then the dynamic ones
	uint32_t resident = 0;
	uint32_t drawn = 0;
};

// The pages a view's pixels asked for in the local maps, read back from the GPU.
struct VSMLocalRequests {
	uint64_t frame = 0;
	uint32_t state_id = 0;
	uint32_t map_ids[VSM_LOCAL_MAX_MAPS] = {};
	Vector<uint8_t> bits; // VSM_LOCAL_MAX_MAPS * VSM_LOCAL_MAP_WORDS words
};

struct VSMLocalStore {
	Mutex mutex;
	HashMap<ObjectID, VSMLocalRequests> requests;
	HashMap<ObjectID, uint8_t> lost;
};

inline VSMLocalStore &vsm_local_store() {
	static VSMLocalStore store;
	return store;
}

inline void vsm_local_requests_set(ObjectID p_buffers, const VSMLocalRequests &p_requests) {
	VSMLocalStore &s = vsm_local_store();
	MutexLock lock(s.mutex);
	if (s.requests.size() > 64 && !s.requests.has(p_buffers)) {
		s.requests.clear();
	}
	const VSMLocalRequests *old = s.requests.getptr(p_buffers);
	if (old != nullptr && old->frame > p_requests.frame) {
		return;
	}
	s.requests[p_buffers] = p_requests;
}

inline bool vsm_local_requests_take(ObjectID p_buffers, VSMLocalRequests &r_requests) {
	VSMLocalStore &s = vsm_local_store();
	MutexLock lock(s.mutex);
	VSMLocalRequests *r = s.requests.getptr(p_buffers);
	if (r == nullptr || r->bits.is_empty()) {
		return false;
	}
	r_requests = *r;
	r->bits.clear();
	return true;
}

inline void vsm_local_pool_lost(ObjectID p_buffers) {
	VSMLocalStore &s = vsm_local_store();
	MutexLock lock(s.mutex);
	if (s.lost.size() > 64) {
		s.lost.clear();
	}
	s.lost[p_buffers] = 1;
}

inline bool vsm_local_pool_lost_take(ObjectID p_buffers) {
	VSMLocalStore &s = vsm_local_store();
	MutexLock lock(s.mutex);
	return s.lost.erase(p_buffers);
}

struct VSMLocalStats {
	SafeNumeric<uint64_t> maps; // the last frame
	SafeNumeric<uint64_t> resident;
	SafeNumeric<uint64_t> drawn;
	SafeNumeric<uint64_t> passes;
	SafeNumeric<uint64_t> requested;
	SafeNumeric<uint64_t> draws; // casters drawn by the passes (one per pass a caster is in)
	SafeNumeric<uint64_t> update_usec;
	// Milestone 312 (decision 0463), the last frame:
	SafeNumeric<uint64_t> drawn_static; // pages whose static layer was drawn
	SafeNumeric<uint64_t> remade; // pages made again for their dynamic casters
	SafeNumeric<uint64_t> static_draws; // casters drawn by the static passes
	SafeNumeric<uint64_t> dynamic_draws; // by the dynamic passes
	SafeNumeric<uint64_t> movers; // dynamic casters in the maps
};

inline VSMLocalStats &vsm_local_stats() {
	static VSMLocalStats stats;
	return stats;
}

} // namespace Fellow
