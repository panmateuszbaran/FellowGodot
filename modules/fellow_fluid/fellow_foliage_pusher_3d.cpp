/**************************************************************************/
/*  fellow_foliage_pusher_3d.cpp                                          */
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

#include "fellow_foliage_pusher_3d.h"

#include "fellow_foliage_trample.glsl.gen.h"
#include "fellow_node_warnings.h"
#include "fellow_shared_shaders.h"

#include "core/config/engine.h"
#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "scene/3d/camera_3d.h"
#include "scene/main/viewport.h"
#include "servers/rendering/fellow_compatibility_wind.h"
#include "servers/rendering/fellow_settings.h"
#include "servers/rendering/renderer_compositor.h"
#include "servers/rendering/renderer_rd/effects/fellow_weather.h"
#include "servers/rendering/rendering_device_binds.h"
#include "servers/rendering/rendering_server.h"
#include "servers/rendering/rendering_server_globals.h"

static_assert(RendererRD::FellowWeather::FOLIAGE_PUSHERS_MAX == 8, "FellowFoliagePusher3D::PUSHERS_MAX");

LocalVector<FellowFoliagePusher3D *> FellowFoliagePusher3D::pushers;
uint64_t FellowFoliagePusher3D::updated_frame = UINT64_MAX;
double FellowFoliagePusher3D::clock = 0.0;
LocalVector<float> FellowFoliagePusher3D::sent_now;
LocalVector<float> FellowFoliagePusher3D::sent_prev;
uint64_t FellowFoliagePusher3D::sends = 0;
RID FellowFoliagePusher3D::rt_trample_tex;
RID FellowFoliagePusher3D::rt_trample_shader;
RID FellowFoliagePusher3D::rt_trample_pipeline;
RID FellowFoliagePusher3D::rt_trample_stamps;
RID FellowFoliagePusher3D::rt_trample_set;
uint64_t FellowFoliagePusher3D::stamps_sent = 0;

static constexpr int TRAMPLE_SIZE = 256; // cells a side (the kernel's and the shaders' 255 and 8)
static constexpr float TRAMPLE_CELL = 0.25f; // m
static constexpr int TRAMPLE_MAX_STAMPS = 64;
static constexpr float TRAMPLE_STEP = 0.1f; // m moved before the next stamp

static bool same(const LocalVector<float> &p_a, const LocalVector<float> &p_b) {
	return p_a.size() == p_b.size() && (p_a.is_empty() || memcmp(p_a.ptr(), p_b.ptr(), sizeof(float) * p_a.size()) == 0);
}

static constexpr double SAMPLE_EVERY = 1.0 / 30.0; // s: the trail's samples
static constexpr float TELEPORT = 2.0f; // m in a frame: moved, not walked (its trail begins again)

PackedStringArray FellowFoliagePusher3D::get_configuration_warnings() const {
	PackedStringArray warnings = Node3D::get_configuration_warnings();
	if (FellowWarnings::fluids_off(warnings)) {
		return warnings;
	}
	if (trample > 0.0f && FellowWarnings::compatibility()) {
		// (milestone 365: the plants are pushed aside on the Compatibility renderer too; the trampling's kernel is compute)
		warnings.push_back(RTR("Plants are trampled (trample) only with the Forward+ and Mobile renderers; with Compatibility they are pushed aside but stand up again at once."));
	}
	return warnings;
}

void FellowFoliagePusher3D::set_trample(float p_trample) {
	const bool was = trample > 0.0f;
	trample = CLAMP(p_trample, 0.0f, 1.0f);
	if (was != (trample > 0.0f)) {
		update_configuration_warnings();
	}
	if (trample > 0.0f && is_inside_tree() && !Engine::get_singleton()->is_editor_hint() && RenderingServer::get_singleton()) {
		// The kernel made now, not at the first footprint (a pipeline compiled mid-game).
		RenderingServer::get_singleton()->call_on_render_thread(callable_mp_static(&FellowFoliagePusher3D::_rt_trample_ready));
	}
}

void FellowFoliagePusher3D::set_radius(float p_radius) {
	radius = MAX(0.01f, p_radius);
	update_gizmos();
}

// This frame's sphere and trail (false: it pushes nothing): its centre and radius (world), where it was `trail` ago and
// its strength.
bool FellowFoliagePusher3D::_take(float r_out[8]) {
	if (!enabled || strength <= 0.0f || !is_visible_in_tree()) {
		history.clear();
		return false;
	}
	const Transform3D xf = get_global_transform_interpolated();
	const Vector3 p = xf.origin;
	if (!history.is_empty() && history[history.size() - 1].position.distance_to(p) > TELEPORT) {
		history.clear();
	}
	if (history.is_empty() || clock - history[history.size() - 1].time >= SAMPLE_EVERY) {
		history.push_back({ clock, p });
	} else {
		history[history.size() - 1].position = p; // (the latest sample follows it until the next is due)
	}
	// The samples older than the trail but the newest of them (the trail's end lies after it).
	const double since = clock - double(trail);
	uint32_t keep = 0;
	while (keep + 1 < history.size() && history[keep + 1].time <= since) {
		keep++;
	}
	if (keep > 0) {
		for (uint32_t i = keep; i < history.size(); i++) {
			history[i - keep] = history[i];
		}
		history.resize(history.size() - keep);
	}
	// Where it was `trail` ago: between the two samples about then; where it began if that is younger.
	Vector3 end = history[0].position;
	if (trail <= 0.0f) {
		end = p;
	} else if (history.size() > 1 && history[0].time < since) {
		const Sample &a = history[0];
		const Sample &b = history[1];
		const double span = b.time - a.time;
		end = span > 1e-9 ? a.position.lerp(b.position, real_t(CLAMP((since - a.time) / span, 0.0, 1.0))) : b.position;
	}
	const Vector3 s = xf.basis.get_scale_abs();
	r_out[0] = float(p.x);
	r_out[1] = float(p.y);
	r_out[2] = float(p.z);
	r_out[3] = radius * float(MAX(s.x, MAX(s.y, s.z)));
	r_out[4] = float(end.x);
	r_out[5] = float(end.y);
	r_out[6] = float(end.z);
	r_out[7] = strength;
	return true;
}

// Once a frame (whichever pusher is processed first): every pusher's sphere and trail; the nearest the camera to the
// renderer when they differ from what it has — or when its previous frame's still differ from this one's (the motion
// vectors: once more after they stop).
void FellowFoliagePusher3D::_update_all(double p_delta, const Viewport *p_viewport) {
	clock += p_delta;
	struct Taken {
		float data[8];
		float distance;
	};
	LocalVector<Taken> taken;
	const Camera3D *camera = p_viewport ? p_viewport->get_camera_3d() : nullptr;
	const Vector3 eye = camera ? camera->get_global_transform().origin : Vector3();
	for (FellowFoliagePusher3D *p : pushers) {
		Taken t;
		if (!p->_take(t.data)) {
			continue;
		}
		t.distance = camera ? MAX(0.0f, float(eye.distance_to(Vector3(t.data[0], t.data[1], t.data[2]))) - t.data[3]) : 0.0f;
		taken.push_back(t);
	}
	if (taken.size() > uint32_t(PUSHERS_MAX)) {
		// (a stable order: the nearest, then the order they entered the tree)
		for (uint32_t i = 1; i < taken.size(); i++) {
			const Taken t = taken[i];
			uint32_t j = i;
			while (j > 0 && taken[j - 1].distance > t.distance) {
				taken[j] = taken[j - 1];
				j--;
			}
			taken[j] = t;
		}
		taken.resize(PUSHERS_MAX);
	}
	// Decision 0520: the stamps of the pushers that trample, from where each stamped last to where it is (not in the
	// editor: there the plants are only pushed).
	LocalVector<float> stamps;
	float recovery = 0.0f;
	if (!Engine::get_singleton()->is_editor_hint()) {
		for (FellowFoliagePusher3D *p : pushers) {
			if (p->trample <= 0.0f || !p->enabled || !p->is_visible_in_tree()) {
				p->trample_has_last = false;
				continue;
			}
			const Transform3D xf = p->get_global_transform_interpolated();
			const Vector3 at = xf.origin;
			const Vector2 d(at.x - p->trample_last.x, at.z - p->trample_last.z);
			if (!p->trample_has_last || d.length() > TELEPORT) {
				p->trample_last = at;
				p->trample_has_last = true;
				continue;
			}
			if (d.length() < TRAMPLE_STEP || stamps.size() >= uint32_t(TRAMPLE_MAX_STAMPS * 8)) {
				continue;
			}
			const Vector3 sc = xf.basis.get_scale_abs();
			const float r = p->radius * float(MAX(sc.x, MAX(sc.y, sc.z)));
			const float st[8] = { float(p->trample_last.x), float(p->trample_last.z), float(at.x), float(at.z), r, p->trample, 0.0f, 0.0f };
			for (float f : st) {
				stamps.push_back(f);
			}
			recovery = MAX(recovery, p->trample_time);
			p->trample_last = at;
		}
	}
	LocalVector<float> now;
	now.resize(taken.size() * 8);
	for (uint32_t i = 0; i < taken.size(); i++) {
		memcpy(now.ptr() + i * 8, taken[i].data, sizeof(float) * 8);
	}
	if (stamps.is_empty() && same(now, sent_now) && same(sent_prev, sent_now)) {
		return; // the renderer has it, and still since the frame before
	}
	_send(now, sent_now, stamps, recovery);
}

void FellowFoliagePusher3D::_send(const LocalVector<float> &p_now, const LocalVector<float> &p_prev, const LocalVector<float> &p_stamps, float p_recovery) {
	sent_prev = p_prev;
	sent_now = p_now;
	sends++;
	PackedByteArray data;
	stamps_sent += p_stamps.size() / 8;
	data.resize(int64_t(sizeof(float)) * (4 + p_now.size() + p_prev.size() + p_stamps.size()));
	float *f = reinterpret_cast<float *>(data.ptrw());
	f[0] = float(p_now.size() / 8);
	f[1] = float(p_prev.size() / 8);
	if (!p_now.is_empty()) {
		memcpy(f + 2, p_now.ptr(), sizeof(float) * p_now.size());
	}
	if (!p_prev.is_empty()) {
		memcpy(f + 2 + p_now.size(), p_prev.ptr(), sizeof(float) * p_prev.size());
	}
	float *t = f + 2 + p_now.size() + p_prev.size();
	t[0] = float(p_stamps.size() / 8);
	t[1] = p_recovery;
	if (!p_stamps.is_empty()) {
		memcpy(t + 2, p_stamps.ptr(), sizeof(float) * p_stamps.size());
	}
	RenderingServer::get_singleton()->call_on_render_thread(callable_mp_static(&FellowFoliagePusher3D::_rt_set).bind(data));
	Fellow::request_redraw(); // (the editor draws only on a change: the plants moving, or standing up again)
}

void FellowFoliagePusher3D::_rt_set(PackedByteArray p_data) {
	RendererRD::FellowWeather *w = RendererRD::FellowWeather::get_singleton();
	if (p_data.size() < int64_t(sizeof(float)) * 2) {
		return;
	}
	const float *f = reinterpret_cast<const float *>(p_data.ptr());
	const int now = CLAMP(int(f[0]), 0, int(PUSHERS_MAX));
	const int prev = CLAMP(int(f[1]), 0, int(PUSHERS_MAX));
	if (p_data.size() < int64_t(sizeof(float)) * (4 + (now + prev) * 8)) {
		return;
	}
	if (!w) {
		// The Compatibility renderer (milestone 365, decision 0522): pushed aside, not trampled (no compute kernels).
		FellowCompatibilityWind::set_pushers(f + 2, now, f + 2 + now * 8, prev);
		return;
	}
	w->set_foliage_pushers(f + 2, now, f + 2 + now * 8, prev);
	const float *t = f + 2 + (now + prev) * 8;
	const int stamp_count = CLAMP(int(t[0]), 0, TRAMPLE_MAX_STAMPS);
	if (stamp_count > 0 && p_data.size() >= int64_t(sizeof(float)) * (4 + (now + prev + stamp_count) * 8)) {
		_rt_trample(t + 2, stamp_count, t[1]);
	}
}

// Decision 0520: the kernel, the texture and the stamps' buffer, made once (render thread).
bool FellowFoliagePusher3D::_rt_trample_ready() {
	RD *rd = RD::get_singleton();
	if (!rd) {
		return false;
	}
	if (rt_trample_pipeline.is_valid() && rd->compute_pipeline_is_valid(rt_trample_pipeline) && rt_trample_tex.is_valid() && rd->texture_is_valid(rt_trample_tex)) {
		return true;
	}
	Ref<RDShaderFile> file = FellowSharedShaders::file(fellow_foliage_trample_shader_glsl, "fellow_foliage_trample");
	if (file.is_null()) {
		return false;
	}
	rt_trample_shader = rd->shader_create_from_spirv(file->get_spirv_stages(), "FellowFoliagePusher3D trample");
	if (rt_trample_shader.is_null()) {
		return false;
	}
	rt_trample_pipeline = rd->compute_pipeline_create(rt_trample_shader);
	RD::TextureFormat tf;
	tf.format = RD::DATA_FORMAT_R32G32B32A32_SFLOAT;
	tf.width = TRAMPLE_SIZE;
	tf.height = TRAMPLE_SIZE;
	tf.usage_bits = RD::TEXTURE_USAGE_SAMPLING_BIT | RD::TEXTURE_USAGE_STORAGE_BIT | RD::TEXTURE_USAGE_CAN_UPDATE_BIT | RD::TEXTURE_USAGE_CAN_COPY_TO_BIT;
	rt_trample_tex = rd->texture_create(tf, RD::TextureView());
	rd->set_resource_name(rt_trample_tex, "FellowFoliagePusher3D trample");
	rd->texture_clear(rt_trample_tex, Color(0, 0, 0, 0), 0, 1, 0, 1);
	rt_trample_stamps = rd->storage_buffer_create(TRAMPLE_MAX_STAMPS * 8 * sizeof(float));
	Vector<RD::Uniform> u;
	u.push_back(RD::Uniform(RD::UNIFORM_TYPE_IMAGE, 0, rt_trample_tex));
	u.push_back(RD::Uniform(RD::UNIFORM_TYPE_STORAGE_BUFFER, 1, rt_trample_stamps));
	rt_trample_set = rd->uniform_set_create(u, rt_trample_shader, 0);
	return rt_trample_set.is_valid();
}

// The stamps pressed into the texture over their bounds (in cells), and the weather told the plants lie down until
// the recovery after now.
void FellowFoliagePusher3D::_rt_trample(const float *p_stamps, int p_count, float p_recovery) {
	if (!_rt_trample_ready()) {
		return;
	}
	RD *rd = RD::get_singleton();
	RendererRD::FellowWeather *w = RendererRD::FellowWeather::get_singleton();
	if (!w || !RSG::rasterizer) {
		return;
	}
	rd->buffer_update(rt_trample_stamps, 0, p_count * 8 * sizeof(float), p_stamps);
	float lo[2] = { 1e30f, 1e30f };
	float hi[2] = { -1e30f, -1e30f };
	for (int i = 0; i < p_count; i++) {
		const float *s = p_stamps + i * 8;
		for (int k = 0; k < 2; k++) {
			lo[k] = MIN(lo[k], MIN(s[k], s[2 + k]) - s[4]);
			hi[k] = MAX(hi[k], MAX(s[k], s[2 + k]) + s[4]);
		}
	}
	struct Push {
		int32_t region_lo[2];
		int32_t region_size[2];
		int32_t stamp_count;
		float cell;
		float now;
		float recovery;
	} push;
	static_assert(sizeof(Push) == 32);
	const double clock = RSG::rasterizer->get_total_time();
	for (int k = 0; k < 2; k++) {
		push.region_lo[k] = int32_t(Math::floor(lo[k] / TRAMPLE_CELL));
		push.region_size[k] = MIN(int32_t(Math::floor(hi[k] / TRAMPLE_CELL)) - push.region_lo[k] + 1, TRAMPLE_SIZE);
	}
	push.stamp_count = p_count;
	push.cell = TRAMPLE_CELL;
	push.now = float(Math::fmod(clock, 4096.0));
	push.recovery = MAX(p_recovery, 0.1f);
	RD::ComputeListID list = rd->compute_list_begin();
	rd->compute_list_bind_compute_pipeline(list, rt_trample_pipeline);
	rd->compute_list_bind_uniform_set(list, rt_trample_set, 0);
	rd->compute_list_set_push_constant(list, &push, sizeof(Push));
	rd->compute_list_dispatch_threads(list, push.region_size[0], push.region_size[1], 1);
	rd->compute_list_end();
	w->set_trample(rt_trample_tex, TRAMPLE_CELL, push.recovery, clock + double(push.recovery));
}

void FellowFoliagePusher3D::_rt_free_trample() {
	RD *rd = RD::get_singleton();
	if (!rd) {
		return;
	}
	if (RendererRD::FellowWeather *w = RendererRD::FellowWeather::get_singleton_if_exists()) {
		w->set_trample(RID(), TRAMPLE_CELL, 1.0f, -1.0);
	}
	if (rt_trample_set.is_valid() && rd->uniform_set_is_valid(rt_trample_set)) {
		rd->free_rid(rt_trample_set);
	}
	rt_trample_set = RID();
	for (RID *r : { &rt_trample_stamps, &rt_trample_tex, &rt_trample_pipeline, &rt_trample_shader }) {
		if (r->is_valid()) {
			rd->free_rid(*r);
			*r = RID();
		}
	}
}

void FellowFoliagePusher3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			pushers.push_back(this);
			history.clear();
			trample_has_last = false;
			set_process_internal(Fellow::fluid_enabled());
			if (trample > 0.0f && !Engine::get_singleton()->is_editor_hint()) {
				RenderingServer::get_singleton()->call_on_render_thread(callable_mp_static(&FellowFoliagePusher3D::_rt_trample_ready));
			}
		} break;
		case NOTIFICATION_INTERNAL_PROCESS: {
			const uint64_t frame = Engine::get_singleton()->get_process_frames();
			if (updated_frame != frame) {
				updated_frame = frame;
				_update_all(get_process_delta_time(), get_viewport());
			}
		} break;
		case NOTIFICATION_EXIT_TREE: {
			pushers.erase(this);
			history.clear();
			if (pushers.is_empty() && !sent_now.is_empty()) {
				// The last one gone: the plants stand straight at once (no one is left to let them up).
				_send(LocalVector<float>(), LocalVector<float>());
			}
			if (pushers.is_empty() && RenderingServer::get_singleton()) {
				RenderingServer::get_singleton()->call_on_render_thread(callable_mp_static(&FellowFoliagePusher3D::_rt_free_trample));
			}
		} break;
	}
}

void FellowFoliagePusher3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_enabled", "enabled"), &FellowFoliagePusher3D::set_enabled);
	ClassDB::bind_method(D_METHOD("is_enabled"), &FellowFoliagePusher3D::is_enabled);
	ClassDB::bind_method(D_METHOD("set_radius", "metres"), &FellowFoliagePusher3D::set_radius);
	ClassDB::bind_method(D_METHOD("get_radius"), &FellowFoliagePusher3D::get_radius);
	ClassDB::bind_method(D_METHOD("set_trail", "seconds"), &FellowFoliagePusher3D::set_trail);
	ClassDB::bind_method(D_METHOD("get_trail"), &FellowFoliagePusher3D::get_trail);
	ClassDB::bind_method(D_METHOD("set_strength", "strength"), &FellowFoliagePusher3D::set_strength);
	ClassDB::bind_method(D_METHOD("get_strength"), &FellowFoliagePusher3D::get_strength);
	ClassDB::bind_method(D_METHOD("set_trample", "trample"), &FellowFoliagePusher3D::set_trample);
	ClassDB::bind_method(D_METHOD("get_trample"), &FellowFoliagePusher3D::get_trample);
	ClassDB::bind_method(D_METHOD("set_trample_time", "seconds"), &FellowFoliagePusher3D::set_trample_time);
	ClassDB::bind_method(D_METHOD("get_trample_time"), &FellowFoliagePusher3D::get_trample_time);
	ClassDB::bind_static_method("FellowFoliagePusher3D", D_METHOD("get_send_count"), &FellowFoliagePusher3D::get_send_count);
	ClassDB::bind_static_method("FellowFoliagePusher3D", D_METHOD("get_trample_stamp_count"), &FellowFoliagePusher3D::get_trample_stamp_count);

	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enabled"), "set_enabled", "is_enabled");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "radius", PROPERTY_HINT_RANGE, "0.01,5,0.001,or_greater,suffix:m"), "set_radius", "get_radius");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "trail", PROPERTY_HINT_RANGE, "0,5,0.01,or_greater,suffix:s"), "set_trail", "get_trail");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "strength", PROPERTY_HINT_RANGE, "0,1,0.01"), "set_strength", "get_strength");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "trample", PROPERTY_HINT_RANGE, "0,1,0.01"), "set_trample", "get_trample");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "trample_time", PROPERTY_HINT_RANGE, "0.1,600,0.1,or_greater,suffix:s"), "set_trample_time", "get_trample_time");
}
