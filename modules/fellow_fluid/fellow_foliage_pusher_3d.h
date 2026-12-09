/**************************************************************************/
/*  fellow_foliage_pusher_3d.h                                            */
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

#include "core/templates/local_vector.h"
#include "scene/3d/node_3d.h"

// FellowEngine's plants pushed aside (docs/decisions/0515-foliage-pushers.md): a sphere — a character's legs, a rolling
// boulder, a wheel — that the plants of FellowEngine's wind (materials with the render mode `fellow_wind`, a
// FellowTerrain3D's grass blades) bend out of, to its edge, and that leaves a trail behind it along which they stand up
// again over `trail` seconds. The nearest FOLIAGE_PUSHERS_MAX (8) to the camera push; the renderer is told only when
// one moves (or its trail is still settling).
class FellowFoliagePusher3D : public Node3D {
	GDCLASS(FellowFoliagePusher3D, Node3D);

	static constexpr int PUSHERS_MAX = 8; // RendererRD::FellowWeather::FOLIAGE_PUSHERS_MAX
	static LocalVector<FellowFoliagePusher3D *> pushers;
	static uint64_t updated_frame;
	static double clock;
	// What the renderer has: this frame's pushers and the previous frame's (8 floats each).
	static LocalVector<float> sent_now;
	static LocalVector<float> sent_prev;
	static uint64_t sends;
	// Decision 0520: the trampled plants' texture, its kernel and stamps (render thread).
	static RID rt_trample_tex;
	static RID rt_trample_shader;
	static RID rt_trample_pipeline;
	static RID rt_trample_stamps;
	static RID rt_trample_set;
	static uint64_t stamps_sent;

	bool enabled = true;
	float radius = 0.4f; // m
	float trail = 0.5f; // s
	float strength = 1.0f;
	float trample = 0.0f; // decision 0520: how far the plants it went over lie down (0..1)
	float trample_time = 20.0f; // s: how long they take to stand up again
	bool trample_has_last = false;
	Vector3 trample_last;

	struct Sample {
		double time = 0.0;
		Vector3 position;
	};
	LocalVector<Sample> history; // a sample every 1/30 s at least, back to `trail` ago

	bool _take(float r_out[8]);
	static void _update_all(double p_delta, const Viewport *p_viewport);
	static void _send(const LocalVector<float> &p_now, const LocalVector<float> &p_prev, const LocalVector<float> &p_stamps = LocalVector<float>(), float p_recovery = 0.0f);
	static void _rt_set(PackedByteArray p_data);
	static bool _rt_trample_ready();
	static void _rt_trample(const float *p_stamps, int p_count, float p_recovery);
	static void _rt_free_trample();

protected:
	void _notification(int p_what);
	static void _bind_methods();

public:
	PackedStringArray get_configuration_warnings() const override;

	void set_enabled(bool p_enabled) { enabled = p_enabled; }
	bool is_enabled() const { return enabled; }
	void set_radius(float p_radius);
	float get_radius() const { return radius; }
	void set_trail(float p_seconds) { trail = MAX(0.0f, p_seconds); }
	float get_trail() const { return trail; }
	void set_strength(float p_strength) { strength = CLAMP(p_strength, 0.0f, 1.0f); }
	float get_strength() const { return strength; }
	void set_trample(float p_trample);
	float get_trample() const { return trample; }
	void set_trample_time(float p_seconds) { trample_time = MAX(0.1f, p_seconds); }
	float get_trample_time() const { return trample_time; }

	// (tools) how many times the pushers have been handed to the renderer.
	static int get_send_count() { return int(sends); }
	// (tools) how many trampling stamps have been handed to the renderer (decision 0520).
	static int get_trample_stamp_count() { return int(stamps_sent); }
};
