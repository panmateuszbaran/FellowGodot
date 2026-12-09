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

#include "fellow_node_warnings.h"

#include "core/config/engine.h"
#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "scene/3d/camera_3d.h"
#include "scene/main/viewport.h"
#include "servers/rendering/fellow_settings.h"
#include "servers/rendering/renderer_rd/effects/fellow_weather.h"
#include "servers/rendering/rendering_server.h"

static_assert(RendererRD::FellowWeather::FOLIAGE_PUSHERS_MAX == 8, "FellowFoliagePusher3D::PUSHERS_MAX");

LocalVector<FellowFoliagePusher3D *> FellowFoliagePusher3D::pushers;
uint64_t FellowFoliagePusher3D::updated_frame = UINT64_MAX;
double FellowFoliagePusher3D::clock = 0.0;
LocalVector<float> FellowFoliagePusher3D::sent_now;
LocalVector<float> FellowFoliagePusher3D::sent_prev;
uint64_t FellowFoliagePusher3D::sends = 0;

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
	if (FellowWarnings::mobile() || FellowWarnings::compatibility()) {
		warnings.push_back(RTR("Plants bend in FellowEngine's wind, and are pushed aside, only with the Forward+ renderer."));
	}
	return warnings;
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
	LocalVector<float> now;
	now.resize(taken.size() * 8);
	for (uint32_t i = 0; i < taken.size(); i++) {
		memcpy(now.ptr() + i * 8, taken[i].data, sizeof(float) * 8);
	}
	if (same(now, sent_now) && same(sent_prev, sent_now)) {
		return; // the renderer has it, and still since the frame before
	}
	_send(now, sent_now);
}

void FellowFoliagePusher3D::_send(const LocalVector<float> &p_now, const LocalVector<float> &p_prev) {
	sent_prev = p_prev;
	sent_now = p_now;
	sends++;
	PackedByteArray data;
	data.resize(int64_t(sizeof(float)) * (2 + p_now.size() + p_prev.size()));
	float *f = reinterpret_cast<float *>(data.ptrw());
	f[0] = float(p_now.size() / 8);
	f[1] = float(p_prev.size() / 8);
	if (!p_now.is_empty()) {
		memcpy(f + 2, p_now.ptr(), sizeof(float) * p_now.size());
	}
	if (!p_prev.is_empty()) {
		memcpy(f + 2 + p_now.size(), p_prev.ptr(), sizeof(float) * p_prev.size());
	}
	RenderingServer::get_singleton()->call_on_render_thread(callable_mp_static(&FellowFoliagePusher3D::_rt_set).bind(data));
	Fellow::request_redraw(); // (the editor draws only on a change: the plants moving, or standing up again)
}

void FellowFoliagePusher3D::_rt_set(PackedByteArray p_data) {
	RendererRD::FellowWeather *w = RendererRD::FellowWeather::get_singleton();
	if (!w || p_data.size() < int64_t(sizeof(float)) * 2) {
		return;
	}
	const float *f = reinterpret_cast<const float *>(p_data.ptr());
	const int now = CLAMP(int(f[0]), 0, int(PUSHERS_MAX));
	const int prev = CLAMP(int(f[1]), 0, int(PUSHERS_MAX));
	if (p_data.size() < int64_t(sizeof(float)) * (2 + (now + prev) * 8)) {
		return;
	}
	w->set_foliage_pushers(f + 2, now, f + 2 + now * 8, prev);
}

void FellowFoliagePusher3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			pushers.push_back(this);
			history.clear();
			set_process_internal(Fellow::fluid_enabled());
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
	ClassDB::bind_static_method("FellowFoliagePusher3D", D_METHOD("get_send_count"), &FellowFoliagePusher3D::get_send_count);

	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enabled"), "set_enabled", "is_enabled");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "radius", PROPERTY_HINT_RANGE, "0.01,5,0.001,or_greater,suffix:m"), "set_radius", "get_radius");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "trail", PROPERTY_HINT_RANGE, "0,5,0.01,or_greater,suffix:s"), "set_trail", "get_trail");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "strength", PROPERTY_HINT_RANGE, "0,1,0.01"), "set_strength", "get_strength");
}
