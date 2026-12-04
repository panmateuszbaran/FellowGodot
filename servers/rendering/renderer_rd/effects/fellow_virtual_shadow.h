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

#include "core/math/projection.h"
#include "core/templates/local_vector.h"
#include "servers/rendering/renderer_rd/shaders/effects/fellow_virtual_shadow.glsl.gen.h"
#include "servers/rendering/rendering_device.h"

namespace RendererRD {

// FellowEngine virtual shadow maps (docs/decisions/0396-virtual-shadow-maps.md): the GPU side. The frame's header and
// page table (read by the scene shader's colour and virtual shadow passes, binding 57), the pages emptied before they
// are drawn again, and the pages the view's pixels look up, marked from the depth pre-pass and read back for the scene
// cull. The pool itself is the render buffers' (one per view).
class FellowVirtualShadow {
public:
	static constexpr int MAX_LEVELS = 16;
	static constexpr int WINDOW = 64;
	static constexpr int PAGE = 128;

	struct Header { // std430: FellowVSMHeader in scene_forward_clustered_inc.glsl and fellow_virtual_shadow.glsl
		uint32_t levels = 0;
		uint32_t light_index = 0;
		uint32_t pool_pages = 0;
		uint32_t flags = 0;
		float texel0 = 0.0f;
		float lod_bias = 0.0f;
		float footprint = 0.0f;
		float max_distance = 0.0f;
		int32_t h_top_fixed = 0;
		int32_t cam_h_fixed = 0;
		float cam_h_frac = 0.0f;
		float soft_radius = 0.0f; // milestone 259: the soft shadows' blocker search radius (m; 0: sharp)
		float axis_x[4] = {};
		float axis_y[4] = {};
		float axis_z[4] = {};
		float origin[MAX_LEVELS][4] = {};
	};
	// Milestone 308 (decision 0459): spot lights' maps (Fellow::VSMLocalFrame). Binding 61: this header, the maps and
	// their tables; binding 62: their pool.
	static constexpr int LOCAL_MAX_MAPS = 32;
	static constexpr int LOCAL_MAP_ENTRIES = 5461;
	static constexpr int LOCAL_MAP_WORDS = (LOCAL_MAP_ENTRIES + 31) / 32;
	struct LocalHeader { // std430: FellowVSMLocalHeader
		uint32_t count = 0;
		uint32_t pool_pages = 0;
		float lod_bias = 0.0f;
		float footprint = 0.0f; // a pixel's size (m) per metre of depth
		uint32_t flags = 0;
		uint32_t pad[3] = {};
	};
	struct LocalMap { // std430: FellowVSMLocalMap
		float view_to_light[16] = {}; // the view's view space to the light's camera space (column major)
		float tan_half = 1.0f;
		float z_near = 0.025f;
		float range = 1.0f;
		uint32_t flags = 0; // 1: valid; 2: a cube face (its square, not a cone, is lit)
		float texel0 = 0.0f; // mip 0's texel (m) per metre of depth along the light: 2 tan_half / 8192
		float light_size = 0.0f; // decision 0461: the light's radius times its shadow blur where its shadows are soft, else 0
		float pad[2] = {};
	};
	static constexpr uint32_t LOCAL_BUFFER_SIZE = sizeof(LocalHeader) + LOCAL_MAX_MAPS * sizeof(LocalMap) + LOCAL_MAX_MAPS * LOCAL_MAP_ENTRIES * 4;
	static constexpr uint32_t LOCAL_REQUEST_WORDS = LOCAL_MAX_MAPS * LOCAL_MAP_WORDS;
	struct LocalPass { // std140: FellowVSMPass (binding 59) of a local map's pass
		uint32_t drawn_bit[4] = {}; // x: the pages the pass draws (milestone 312: Fellow::VSM_ENTRY_STATIC_DRAWN, _DRAWN)
		int32_t local[4] = {}; // x 1, y the map, z the mip
		float params[4] = {}; // x the map's tan_half
	};

	static constexpr uint32_t TABLE_ENTRIES = MAX_LEVELS * WINDOW * WINDOW;
	static constexpr uint32_t BUFFER_SIZE = sizeof(Header) + TABLE_ENTRIES * 4;
	static constexpr uint32_t REQUEST_WORDS = TABLE_ENTRIES / 32;

private:
	struct ClearPush { // std430
		uint32_t pool_pages;
		uint32_t count;
		uint32_t pad[2];
	};
	struct MarkPush { // std430
		float inv_projection[16];
		int32_t size[2];
		int32_t pad[2];
	};

	FellowVirtualShadowShaderRD shader;
	RID shader_version;
	RID pipelines[4]; // clear, mark, copy, mark the local maps' pages
	bool compiled = false;
	RID buffer; // header + table
	RID request_buffer;
	RID clear_buffer;
	uint32_t clear_capacity = 0;
	RID copy_buffers[2]; // the sun's map's list, the local maps' (milestone 312)
	uint32_t copy_capacity[2] = {};
	RID pass_buffers[2]; // the passes' drawn bit: the static layers', the pages read's
	RID dummy_pool; // 1 x 1, for the passes that do not read the pool
	RID dummy_requests; // milestone 262: binding 60 of the passes that do not mark pages
	RID empty_framebuffer; // the passes' (no attachments)
	uint32_t copy_count[2] = {};
	RID local_buffer; // milestone 308
	RID local_request_buffer;
	LocalVector<RID> local_pass_buffers;

	void _compile();

public:
	RID get_buffer();
	RID get_dummy_pool();
	RID get_empty_framebuffer();
	// The frame's header and table (p_table: p_levels * WINDOW^2 entries).
	void upload(const Header &p_header, const uint32_t *p_table, uint32_t p_levels);
	// Empties the pool's physical pages p_pages (before they are drawn again).
	void clear_pages(RID p_pool, uint32_t p_pool_pages, const LocalVector<uint32_t> &p_pages);
	// The list of pages copy_pages() copies (uploaded before the frame's shadow passes; p_local: the local maps').
	void set_copy_list(const LocalVector<uint32_t> &p_pages, bool p_local = false);
	// The static layers of the pages set_copy_list() named, copied into the pool read.
	void copy_pages(RID p_pool_static, RID p_pool_read, uint32_t p_pool_pages, bool p_local = false);
	// A pass's drawn bit (binding 59 of its render pass uniform set): p_dynamic the pages read's, else the static layers'.
	RID get_pass_buffer(bool p_dynamic);
	// Marks the pages the depth buffer's pixels look up (with this frame's header), into the request buffer.
	void mark(RID p_depth, const Size2i &p_size, const Projection &p_projection);
	// Milestone 262: the request buffer (binding 60 of the transparent pass, whose surfaces mark theirs after mark()), and
	// a placeholder for the other passes.
	RID get_request_buffer();
	RID get_dummy_requests();
	// The request bits go to p_callback (a Callable taking a PackedByteArray first) once the GPU has done the marks.
	void read_requests(const Callable &p_callback);

	// Milestone 308 (decision 0459): the local maps.
	RID get_local_buffer();
	// (milestone 311: a map's table uploaded only where p_tables[i] is not null; milestone 312: only its entries
	// p_ranges[i][0] to p_ranges[i][1] (excluded), all of them without p_ranges)
	void upload_local(const LocalHeader &p_header, const LocalMap *p_maps, const uint32_t *const *p_tables, const uint32_t (*p_ranges)[2], int p_count);
	// A local pass's buffer for binding 59 (one per pass of the frame, p_index), its content set.
	RID get_local_pass_buffer(uint32_t p_index, const LocalPass &p_pass);
	RID get_local_pass_buffer_rid(uint32_t p_index) const { return p_index < local_pass_buffers.size() ? local_pass_buffers[p_index] : RID(); }
	RID get_local_request_buffer();
	void mark_local(RID p_depth, const Size2i &p_size, const Projection &p_projection);
	void read_local_requests(const Callable &p_callback);

	FellowVirtualShadow();
	~FellowVirtualShadow();
};

} // namespace RendererRD
