/**************************************************************************/
/*  fellow_virtual_shadow.cpp                                             */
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

#include "fellow_virtual_shadow.h"

#include "servers/rendering/renderer_rd/storage_rd/material_storage.h"
#include "servers/rendering/renderer_rd/uniform_set_cache_rd.h"

using namespace RendererRD;

static_assert(sizeof(FellowVirtualShadow::Header) == 352, "FellowVSMHeader's std430 layout");
static_assert(sizeof(FellowVirtualShadow::LocalHeader) == 32, "FellowVSMLocalHeader's std430 layout");
static_assert(sizeof(FellowVirtualShadow::LocalMap) == 96, "FellowVSMLocalMap's std430 layout");
static_assert(sizeof(FellowVirtualShadow::LocalPass) == 48, "FellowVSMPass's std140 layout");

FellowVirtualShadow::FellowVirtualShadow() {
}

FellowVirtualShadow::~FellowVirtualShadow() {
	RD *rd = RD::get_singleton();
	if (empty_framebuffer.is_valid() && rd->framebuffer_is_valid(empty_framebuffer)) {
		rd->free_rid(empty_framebuffer);
	}
	for (RID *rid : { &buffer, &request_buffer, &clear_buffer, &copy_buffers[0], &copy_buffers[1], &dummy_pool, &dummy_requests, &pass_buffers[0], &pass_buffers[1], &local_buffer, &local_request_buffer }) {
		if (rid->is_valid()) {
			rd->free_rid(*rid);
		}
	}
	for (const RID &rid : local_pass_buffers) {
		rd->free_rid(rid);
	}
	if (compiled) {
		shader.version_free(shader_version);
	}
}

void FellowVirtualShadow::_compile() {
	if (compiled) {
		return;
	}
	Vector<String> modes;
	modes.push_back("\n#define MODE_CLEAR\n");
	modes.push_back("\n#define MODE_MARK\n");
	modes.push_back("\n#define MODE_COPY\n");
	modes.push_back("\n#define MODE_MARK_LOCAL\n");
	shader.initialize(modes);
	shader_version = shader.version_create();
	for (int i = 0; i < 4; i++) {
		pipelines[i] = RD::get_singleton()->compute_pipeline_create(shader.version_get_shader(shader_version, i));
	}
	compiled = true;
}

RID FellowVirtualShadow::get_buffer() {
	if (buffer.is_null()) {
		Vector<uint8_t> init;
		init.resize(BUFFER_SIZE);
		init.fill(0);
		buffer = RD::get_singleton()->storage_buffer_create(BUFFER_SIZE, init);
		RD::get_singleton()->set_resource_name(buffer, "FellowEngine VSM Table");
	}
	return buffer;
}

RID FellowVirtualShadow::get_dummy_pool() {
	if (dummy_pool.is_null()) {
		RD::TextureFormat tf;
		tf.format = RD::DATA_FORMAT_R32_UINT;
		tf.width = 1;
		tf.height = 1;
		tf.usage_bits = RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_CAN_UPDATE_BIT;
		Vector<uint8_t> zero;
		zero.resize(4);
		zero.fill(0);
		Vector<Vector<uint8_t>> data;
		data.push_back(zero);
		dummy_pool = RD::get_singleton()->texture_create(tf, RD::TextureView(), data);
		RD::get_singleton()->set_resource_name(dummy_pool, "FellowEngine VSM Pool Placeholder");
	}
	return dummy_pool;
}

RID FellowVirtualShadow::get_empty_framebuffer() {
	if (empty_framebuffer.is_null() || !RD::get_singleton()->framebuffer_is_valid(empty_framebuffer)) {
		const int side = 16 * PAGE; // Fellow::VSM_REGION pages
		empty_framebuffer = RD::get_singleton()->framebuffer_create_empty(Size2i(side, side));
	}
	return empty_framebuffer;
}

void FellowVirtualShadow::upload(const Header &p_header, const uint32_t *p_table, uint32_t p_levels) {
	RID b = get_buffer();
	RD::get_singleton()->buffer_update(b, 0, sizeof(Header), &p_header);
	const uint32_t entries = MIN(p_levels, uint32_t(MAX_LEVELS)) * WINDOW * WINDOW;
	if (entries > 0) {
		RD::get_singleton()->buffer_update(b, sizeof(Header), entries * 4, p_table);
	}
}

void FellowVirtualShadow::clear_pages(RID p_pool, uint32_t p_pool_pages, const LocalVector<uint32_t> &p_pages) {
	if (p_pages.is_empty()) {
		return;
	}
	_compile();
	RD *rd = RD::get_singleton();
	if (clear_capacity < p_pages.size()) {
		if (clear_buffer.is_valid()) {
			rd->free_rid(clear_buffer);
		}
		clear_capacity = MAX(1024u, Math::nearest_power_of_2_templated(p_pages.size()));
		clear_buffer = rd->storage_buffer_create(clear_capacity * 4);
	}
	rd->buffer_update(clear_buffer, 0, p_pages.size() * 4, p_pages.ptr());

	UniformSetCacheRD *uniform_set_cache = UniformSetCacheRD::get_singleton();
	ERR_FAIL_NULL(uniform_set_cache);
	ClearPush push;
	memset(&push, 0, sizeof(push));
	push.pool_pages = p_pool_pages;
	push.count = p_pages.size();
	rd->draw_command_begin_label("FellowEngine VSM Clear Pages");
	RID shader_rd = shader.version_get_shader(shader_version, 0);
	RD::ComputeListID list = rd->compute_list_begin();
	rd->compute_list_bind_compute_pipeline(list, pipelines[0]);
	RD::Uniform u_pool(RD::UNIFORM_TYPE_IMAGE, 0, p_pool);
	RD::Uniform u_list(RD::UNIFORM_TYPE_STORAGE_BUFFER, 1, clear_buffer);
	rd->compute_list_bind_uniform_set(list, uniform_set_cache->get_cache(shader_rd, 0, u_pool, u_list), 0);
	rd->compute_list_set_push_constant(list, &push, sizeof(push));
	rd->compute_list_dispatch(list, PAGE / 8, PAGE / 8, p_pages.size());
	rd->compute_list_end();
	rd->draw_command_end_label();
}

void FellowVirtualShadow::set_copy_list(const LocalVector<uint32_t> &p_pages, bool p_local) {
	const int k = p_local ? 1 : 0;
	copy_count[k] = p_pages.size();
	if (p_pages.is_empty()) {
		return;
	}
	RD *rd = RD::get_singleton();
	if (copy_capacity[k] < p_pages.size()) {
		if (copy_buffers[k].is_valid()) {
			rd->free_rid(copy_buffers[k]);
		}
		copy_capacity[k] = MAX(1024u, Math::nearest_power_of_2_templated(p_pages.size()));
		copy_buffers[k] = rd->storage_buffer_create(copy_capacity[k] * 4);
	}
	rd->buffer_update(copy_buffers[k], 0, p_pages.size() * 4, p_pages.ptr());
}

void FellowVirtualShadow::copy_pages(RID p_pool_static, RID p_pool_read, uint32_t p_pool_pages, bool p_local) {
	const int k = p_local ? 1 : 0;
	const uint32_t count = copy_count[k];
	if (count == 0) {
		return;
	}
	_compile();
	RD *rd = RD::get_singleton();
	UniformSetCacheRD *uniform_set_cache = UniformSetCacheRD::get_singleton();
	ERR_FAIL_NULL(uniform_set_cache);
	ClearPush push;
	memset(&push, 0, sizeof(push));
	push.pool_pages = p_pool_pages;
	push.count = count;
	rd->draw_command_begin_label("FellowEngine VSM Copy Pages");
	RID shader_rd = shader.version_get_shader(shader_version, 2);
	RD::ComputeListID list = rd->compute_list_begin();
	rd->compute_list_bind_compute_pipeline(list, pipelines[2]);
	RD::Uniform u_static(RD::UNIFORM_TYPE_IMAGE, 0, p_pool_static);
	RD::Uniform u_list(RD::UNIFORM_TYPE_STORAGE_BUFFER, 1, copy_buffers[k]);
	RD::Uniform u_read(RD::UNIFORM_TYPE_IMAGE, 2, p_pool_read);
	rd->compute_list_bind_uniform_set(list, uniform_set_cache->get_cache(shader_rd, 0, u_static, u_list, u_read), 0);
	rd->compute_list_set_push_constant(list, &push, sizeof(push));
	rd->compute_list_dispatch(list, PAGE / 8, PAGE / 8, count);
	rd->compute_list_end();
	rd->draw_command_end_label();
}

RID FellowVirtualShadow::get_pass_buffer(bool p_dynamic) {
	RID &b = pass_buffers[p_dynamic ? 1 : 0];
	if (b.is_null()) {
		LocalPass data; // (the sun's: local.x 0)
		data.drawn_bit[0] = p_dynamic ? (1u << 29) : (1u << 30); // Fellow::VSM_ENTRY_DRAWN, _STATIC_DRAWN
		b = RD::get_singleton()->uniform_buffer_create(sizeof(LocalPass), Span<uint8_t>((const uint8_t *)&data, sizeof(LocalPass)));
	}
	return b;
}

RID FellowVirtualShadow::get_request_buffer() {
	if (request_buffer.is_null()) {
		request_buffer = RD::get_singleton()->storage_buffer_create(REQUEST_WORDS * 4);
	}
	return request_buffer;
}

RID FellowVirtualShadow::get_dummy_requests() {
	if (dummy_requests.is_null()) {
		dummy_requests = RD::get_singleton()->storage_buffer_create(16);
	}
	return dummy_requests;
}

void FellowVirtualShadow::read_requests(const Callable &p_callback) {
	RD::get_singleton()->buffer_get_data_async(get_request_buffer(), p_callback, 0, REQUEST_WORDS * 4);
}

void FellowVirtualShadow::mark(RID p_depth, const Size2i &p_size, const Projection &p_projection) {
	_compile();
	RD *rd = RD::get_singleton();
	get_request_buffer();
	rd->buffer_clear(request_buffer, 0, REQUEST_WORDS * 4);

	UniformSetCacheRD *uniform_set_cache = UniformSetCacheRD::get_singleton();
	ERR_FAIL_NULL(uniform_set_cache);
	MaterialStorage *material_storage = MaterialStorage::get_singleton();
	ERR_FAIL_NULL(material_storage);
	RID nearest = material_storage->sampler_rd_get_default(RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);

	// As the contact shadows (decision 0107) reconstruct the view's positions.
	Projection correction;
	correction.set_depth_correction(true, true, false);
	const Projection inv = (correction * p_projection).inverse();
	MarkPush push;
	memset(&push, 0, sizeof(push));
	for (int c = 0; c < 4; c++) {
		for (int r = 0; r < 4; r++) {
			push.inv_projection[c * 4 + r] = inv.columns[c][r];
		}
	}
	push.size[0] = p_size.x;
	push.size[1] = p_size.y;

	rd->draw_command_begin_label("FellowEngine VSM Mark Pages");
	RID shader_rd = shader.version_get_shader(shader_version, 1);
	RD::ComputeListID list = rd->compute_list_begin();
	rd->compute_list_bind_compute_pipeline(list, pipelines[1]);
	RD::Uniform u_depth(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 0, Vector<RID>({ nearest, p_depth }));
	RD::Uniform u_header(RD::UNIFORM_TYPE_STORAGE_BUFFER, 1, get_buffer());
	RD::Uniform u_requests(RD::UNIFORM_TYPE_STORAGE_BUFFER, 2, request_buffer);
	rd->compute_list_bind_uniform_set(list, uniform_set_cache->get_cache(shader_rd, 0, u_depth, u_header, u_requests), 0);
	rd->compute_list_set_push_constant(list, &push, sizeof(push));
	rd->compute_list_dispatch_threads(list, p_size.x, p_size.y, 1);
	rd->compute_list_end();
	rd->draw_command_end_label();
}

// Milestone 308 (decision 0459): spot lights' virtual maps.

RID FellowVirtualShadow::get_local_buffer() {
	if (local_buffer.is_null()) {
		Vector<uint8_t> init;
		init.resize(LOCAL_BUFFER_SIZE);
		init.fill(0);
		local_buffer = RD::get_singleton()->storage_buffer_create(LOCAL_BUFFER_SIZE, init);
		RD::get_singleton()->set_resource_name(local_buffer, "FellowEngine VSM Local Maps");
	}
	return local_buffer;
}

void FellowVirtualShadow::upload_local(const LocalHeader &p_header, const LocalMap *p_maps, const uint32_t *const *p_tables, const uint32_t (*p_ranges)[2], int p_count) {
	RID b = get_local_buffer();
	RD *rd = RD::get_singleton();
	rd->buffer_update(b, 0, sizeof(LocalHeader), &p_header);
	if (p_count > 0) {
		rd->buffer_update(b, sizeof(LocalHeader), p_count * sizeof(LocalMap), p_maps);
		const uint32_t tables = sizeof(LocalHeader) + LOCAL_MAX_MAPS * sizeof(LocalMap);
		for (int i = 0; i < p_count; i++) {
			const uint32_t from = p_ranges != nullptr ? MIN(p_ranges[i][0], uint32_t(LOCAL_MAP_ENTRIES)) : 0;
			const uint32_t to = p_ranges != nullptr ? MIN(p_ranges[i][1], uint32_t(LOCAL_MAP_ENTRIES)) : LOCAL_MAP_ENTRIES;
			if (p_tables[i] != nullptr && to > from) {
				rd->buffer_update(b, tables + (i * LOCAL_MAP_ENTRIES + from) * 4, (to - from) * 4, p_tables[i] + from);
			}
		}
	}
}

RID FellowVirtualShadow::get_local_pass_buffer(uint32_t p_index, const LocalPass &p_pass) {
	RD *rd = RD::get_singleton();
	while (local_pass_buffers.size() <= p_index) {
		local_pass_buffers.push_back(rd->uniform_buffer_create(sizeof(LocalPass)));
	}
	rd->buffer_update(local_pass_buffers[p_index], 0, sizeof(LocalPass), &p_pass);
	return local_pass_buffers[p_index];
}

RID FellowVirtualShadow::get_local_request_buffer() {
	if (local_request_buffer.is_null()) {
		local_request_buffer = RD::get_singleton()->storage_buffer_create(LOCAL_REQUEST_WORDS * 4);
	}
	return local_request_buffer;
}

void FellowVirtualShadow::read_local_requests(const Callable &p_callback) {
	RD::get_singleton()->buffer_get_data_async(get_local_request_buffer(), p_callback, 0, LOCAL_REQUEST_WORDS * 4);
}

void FellowVirtualShadow::mark_local(RID p_depth, const Size2i &p_size, const Projection &p_projection) {
	_compile();
	RD *rd = RD::get_singleton();
	get_local_request_buffer();
	rd->buffer_clear(local_request_buffer, 0, LOCAL_REQUEST_WORDS * 4);

	UniformSetCacheRD *uniform_set_cache = UniformSetCacheRD::get_singleton();
	ERR_FAIL_NULL(uniform_set_cache);
	MaterialStorage *material_storage = MaterialStorage::get_singleton();
	ERR_FAIL_NULL(material_storage);
	RID nearest = material_storage->sampler_rd_get_default(RSE::CANVAS_ITEM_TEXTURE_FILTER_NEAREST, RSE::CANVAS_ITEM_TEXTURE_REPEAT_DISABLED);

	Projection correction;
	correction.set_depth_correction(true, true, false);
	const Projection inv = (correction * p_projection).inverse();
	MarkPush push;
	memset(&push, 0, sizeof(push));
	for (int c = 0; c < 4; c++) {
		for (int r = 0; r < 4; r++) {
			push.inv_projection[c * 4 + r] = inv.columns[c][r];
		}
	}
	push.size[0] = p_size.x;
	push.size[1] = p_size.y;

	rd->draw_command_begin_label("FellowEngine VSM Mark Local Pages");
	RID shader_rd = shader.version_get_shader(shader_version, 3);
	RD::ComputeListID list = rd->compute_list_begin();
	rd->compute_list_bind_compute_pipeline(list, pipelines[3]);
	RD::Uniform u_depth(RD::UNIFORM_TYPE_SAMPLER_WITH_TEXTURE, 0, Vector<RID>({ nearest, p_depth }));
	RD::Uniform u_maps(RD::UNIFORM_TYPE_STORAGE_BUFFER, 1, get_local_buffer());
	RD::Uniform u_requests(RD::UNIFORM_TYPE_STORAGE_BUFFER, 2, local_request_buffer);
	rd->compute_list_bind_uniform_set(list, uniform_set_cache->get_cache(shader_rd, 0, u_depth, u_maps, u_requests), 0);
	rd->compute_list_set_push_constant(list, &push, sizeof(push));
	rd->compute_list_dispatch_threads(list, p_size.x, p_size.y, 1);
	rd->compute_list_end();
	rd->draw_command_end_label();
}
