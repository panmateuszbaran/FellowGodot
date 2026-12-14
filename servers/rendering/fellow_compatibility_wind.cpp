/**************************************************************************/
/*  fellow_compatibility_wind.cpp                                         */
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

#include "fellow_compatibility_wind.h"

#include "core/math/math_funcs.h"

#include <cstring>

FellowCompatibilityWind::Wind FellowCompatibilityWind::wind;
FellowCompatibilityWind::Wind FellowCompatibilityWind::wind_prev;
bool FellowCompatibilityWind::wind_has_prev = false;
float FellowCompatibilityWind::pushers[PUSHERS_MAX * 2][4] = {};
float FellowCompatibilityWind::pushers_prev[PUSHERS_MAX * 2][4] = {};
int FellowCompatibilityWind::pusher_count = 0;
int FellowCompatibilityWind::pusher_prev_count = 0;
uint64_t FellowCompatibilityWind::version = 0;
LocalVector<float> FellowCompatibilityWind::trample_stamps;
float FellowCompatibilityWind::trample_recovery = 20.0f;
float FellowCompatibilityWind::trample_cell = 0.25f;
bool FellowCompatibilityWind::trample_wanted = false;
FellowCompatibilityWind::Surfaces FellowCompatibilityWind::surfaces;
ObjectID FellowCompatibilityWind::surfaces_owner;
bool FellowCompatibilityWind::wetting_node_seen = false;
FellowCompatibilityWind::Tracks FellowCompatibilityWind::tracks;
bool FellowCompatibilityWind::tracks_pending = false;
FellowCompatibilityWind::Weathering FellowCompatibilityWind::weathering;

void FellowCompatibilityWind::set_weathering(const Weathering &p_weathering) {
	version++;
	weathering = p_weathering;
	if (weathering.enabled) {
		wetting_node_seen = true; // (decision 0161: the materials keep the weather's code from now on)
	}
}

void FellowCompatibilityWind::add_tracks(const int32_t p_origin[2], int p_size, float p_cell, float p_refill, const float *p_stamps, int p_count) {
	if (!tracks_pending) {
		tracks.refill = 0.0f;
		tracks.stamps.clear();
	}
	tracks.origin[0] = p_origin[0];
	tracks.origin[1] = p_origin[1];
	tracks.size = p_size;
	tracks.cell = p_cell;
	tracks.refill += MAX(p_refill, 0.0f);
	// (at most 1024 stamps waiting: a renderer not drawing does not grow the queue for ever)
	const int count = MIN(p_count, MAX(0, 1024 - int(tracks.stamps.size() / 8)));
	for (int i = 0; i < count * 8; i++) {
		tracks.stamps.push_back(p_stamps[i]);
	}
	tracks_pending = true;
}

bool FellowCompatibilityWind::take_tracks(Tracks &r_tracks) {
	if (!tracks_pending) {
		return false;
	}
	r_tracks = tracks;
	tracks.stamps.clear();
	tracks.refill = 0.0f;
	tracks_pending = false;
	return true;
}

void FellowCompatibilityWind::set_surfaces(const Surfaces &p_surfaces, ObjectID p_owner) {
	version++;
	surfaces = p_surfaces;
	surfaces_owner = p_owner;
	wetting_node_seen = true;
}

void FellowCompatibilityWind::clear_surfaces(ObjectID p_owner) {
	if (surfaces_owner != p_owner) {
		return;
	}
	version++;
	surfaces = Surfaces();
	surfaces_owner = ObjectID();
}

void FellowCompatibilityWind::add_trample_stamps(const float *p_stamps, int p_count, float p_recovery, float p_cell) {
	trample_wanted = true;
	trample_recovery = MAX(p_recovery, 0.1f);
	trample_cell = MAX(p_cell, 0.01f);
	// (at most 1024 waiting: a renderer not drawing does not grow the queue for ever)
	const int room = MAX(0, 1024 - int(trample_stamps.size() / 8));
	const int count = MIN(p_count, room);
	for (int i = 0; i < count * 8; i++) {
		trample_stamps.push_back(p_stamps[i]);
	}
}

void FellowCompatibilityWind::take_trample_stamps(LocalVector<float> &r_stamps, float &r_recovery, float &r_cell) {
	r_stamps = trample_stamps;
	trample_stamps.clear();
	r_recovery = trample_recovery;
	r_cell = trample_cell;
}

void FellowCompatibilityWind::set_wind(const Wind &p_wind) {
	version++;
	if (!p_wind.enabled) {
		wind = Wind();
		wind_prev = Wind();
		wind_has_prev = false;
		return;
	}
	wind_prev = wind_has_prev ? wind : p_wind;
	wind = p_wind;
	wind_has_prev = true;
}

void FellowCompatibilityWind::set_pushers(const float *p_now, int p_count, const float *p_prev, int p_prev_count) {
	version++;
	pusher_count = CLAMP(p_count, 0, PUSHERS_MAX);
	pusher_prev_count = CLAMP(p_prev_count, 0, PUSHERS_MAX);
	memset(pushers, 0, sizeof(pushers));
	memset(pushers_prev, 0, sizeof(pushers_prev));
	if (pusher_count > 0) {
		memcpy(pushers, p_now, sizeof(float) * 8 * pusher_count);
	}
	if (pusher_prev_count > 0) {
		memcpy(pushers_prev, p_prev, sizeof(float) * 8 * pusher_prev_count);
	}
}

// As RendererRD::FellowWeather fills its block's wind and pushers (decisions 0125, 0515) and (milestone 391) the weather
// on surfaces (decisions 0124, 0128, 0136-0140).
void FellowCompatibilityWind::fill(Block &r_block, bool p_gusts, bool p_occlusion, bool p_ripples, bool p_tracks, int p_weathering_layers, int p_weathering_size) {
	memset(&r_block, 0, sizeof(Block));
	const Surfaces &st = surfaces;
	r_block.params[0] = st.enabled ? CLAMP(st.wetness, 0.0f, 1.0f) : 0.0f;
	r_block.params[1] = CLAMP(st.puddles, 0.0f, 1.0f);
	r_block.params[2] = p_ripples ? CLAMP(st.rain, 0.0f, 1.0f) : 0.0f;
	r_block.params[3] = st.time;
	if (p_occlusion && st.enabled) {
		const Vector3 e = st.occlusion_extents;
		if (e.x > 0.0f && e.y > 0.0f && e.z > 0.0f) {
			r_block.occlusion[0] = st.occlusion_transform.origin.x;
			r_block.occlusion[1] = st.occlusion_transform.origin.z;
			r_block.occlusion[2] = 1.0f / (2.0f * e.x);
			r_block.occlusion[3] = 1.0f / (2.0f * e.z);
			r_block.occlusion2[0] = st.occlusion_transform.origin.y;
			r_block.occlusion2[1] = e.y;
			r_block.occlusion2[2] = 1.0f;
			r_block.occlusion2[3] = st.occlusion_bias;
		}
	}
	r_block.ripples[0] = 1.0f / MAX(st.ripple_tile, 0.01f);
	r_block.ripples[1] = st.ripple_strength;
	r_block.snow[0] = st.enabled ? CLAMP(st.snow, 0.0f, 1.0f) : 0.0f;
	r_block.snow[1] = CLAMP(st.snow_sparkle, 0.0f, 1.0f);
	r_block.snow[2] = MAX(0.001f, st.snow_depth);
	if (p_tracks && st.enabled && st.tracks_window > 0.0f) {
		r_block.snow[3] = 1.0f;
		r_block.tracks[0] = st.tracks_origin.x;
		r_block.tracks[1] = st.tracks_origin.y;
		r_block.tracks[2] = 1.0f / st.tracks_window;
		r_block.tracks[3] = st.tracks_window * 0.5f * 0.97f;
	}
	r_block.frost[0] = st.enabled ? CLAMP(st.freeze, 0.0f, 1.0f) : 0.0f;
	r_block.frost[1] = st.enabled ? CLAMP(st.frost, 0.0f, 1.0f) : 0.0f;
	r_block.frost[2] = st.enabled ? CLAMP(st.drying_patches, 0.0f, 1.0f) : 0.0f;
	r_block.frost[3] = st.enabled ? CLAMP(st.slush, 0.0f, 1.0f) : 0.0f;
	r_block.slant[0] = st.enabled ? st.rain_drift.x : 0.0f;
	r_block.slant[1] = st.enabled ? st.rain_drift.y : 0.0f;
	r_block.slant[2] = st.enabled ? CLAMP(st.rain_slant, 0.0f, 1.0f) : 0.0f;
	// Milestone 428 (decision 0586): the weathering, as RendererRD::FellowWeather fills it.
	if (is_weathering()) {
		const Weathering &we = weathering;
		r_block.weathering[0] = CLAMP(we.strength, 0.0f, 1.0f);
		r_block.weathering[1] = CLAMP(we.streaks, 0.0f, 1.0f);
		r_block.weathering[2] = 1.0f / MAX(we.streak_length, 0.01f);
		r_block.weathering[3] = CLAMP(we.damp, 0.0f, 1.0f);
		r_block.weathering2[0] = MAX(we.damp_height, 0.0f);
		r_block.weathering2[1] = CLAMP(we.patina, 0.0f, 1.0f);
		r_block.weathering2[2] = float(we.cull_mask & 0xFFFFFu); // exact in a float
		r_block.weathering2[3] = we.seed;
		for (int i = 0; i < 3; i++) {
			r_block.weathering3[i] = we.stain_color[i];
			r_block.weathering4[i] = we.damp_color[i];
		}
		r_block.weathering4[3] = MAX(we.layer_overlap, 0.0f);
		if (p_weathering_layers > 0 && p_weathering_size > 0 && we.size_x > 0.0f && we.size_z > 0.0f && we.layer_height > 0.0f) {
			r_block.weathering_occ[0] = 1.0f / we.size_x;
			r_block.weathering_occ[1] = 1.0f / we.size_z;
			for (int i = 0; i < WEATHERING_MAX_LAYERS; i++) {
				r_block.weathering_centers[i / 2][(i % 2) * 2 + 0] = we.layer_center[i][0];
				r_block.weathering_centers[i / 2][(i % 2) * 2 + 1] = we.layer_center[i][1];
			}
			r_block.weathering_occ2[0] = we.base;
			r_block.weathering_occ2[1] = we.layer_height;
			r_block.weathering_occ2[2] = float(p_weathering_layers);
			r_block.weathering_occ2[3] = float(p_weathering_size) / we.size_x;
		}
	}
	const Wind *ws[2] = { &wind, &wind_prev };
	float *w0[2] = { r_block.wind, r_block.wind_prev };
	float *w1[2] = { r_block.wind2, r_block.wind2_prev };
	for (int i = 0; i < 2; i++) {
		const Wind &w = *ws[i];
		if (!w.enabled) {
			continue;
		}
		const Vector2 d = w.direction.length_squared() > 0.0f ? w.direction.normalized() : Vector2(1.0f, 0.0f);
		w0[i][0] = d.x;
		w0[i][1] = d.y;
		w0[i][2] = MAX(0.0f, w.speed);
		w0[i][3] = p_gusts ? CLAMP(w.gustiness, 0.0f, 1.0f) : 0.0f;
		w1[i][0] = w.offset;
		w1[i][1] = 1.0f / MAX(w.gust_size, 0.1f);
		w1[i][2] = MAX(0.0f, w.flutter);
		w1[i][3] = 1.0f;
		r_block.wind_time[i] = w.time;
	}
	r_block.pushers_info[0] = float(pusher_count);
	r_block.pushers_info[1] = float(pusher_prev_count);
	for (int f = 0; f < 2; f++) {
		const float(*src)[4] = f == 0 ? pushers : pushers_prev;
		const int count = f == 0 ? pusher_count : pusher_prev_count;
		float *bounds = f == 0 ? r_block.pushers_bounds : r_block.pushers_bounds_prev;
		bounds[0] = bounds[1] = 1e30f;
		bounds[2] = bounds[3] = -1e30f;
		for (int i = 0; i < count; i++) {
			const float *a = src[i * 2];
			const float *b = src[i * 2 + 1];
			float *dst = r_block.pushers[f * PUSHERS_MAX * 3 + i * 3];
			memcpy(dst, a, sizeof(float) * 4);
			memcpy(dst + 4, b, sizeof(float) * 4);
			const float cx = (a[0] + b[0]) * 0.5f;
			const float cz = (a[2] + b[2]) * 0.5f;
			const float reach = 0.5f * Math::sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[2] - b[2]) * (a[2] - b[2])) + a[3] + 0.01f;
			dst[8] = cx;
			dst[9] = cz;
			dst[10] = reach * reach;
			bounds[0] = MIN(bounds[0], cx - reach);
			bounds[1] = MIN(bounds[1], cz - reach);
			bounds[2] = MAX(bounds[2], cx + reach);
			bounds[3] = MAX(bounds[3], cz + reach);
		}
	}
}
