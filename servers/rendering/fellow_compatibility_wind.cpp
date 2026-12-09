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

// As RendererRD::FellowWeather fills its block's wind and pushers (decisions 0125, 0515).
void FellowCompatibilityWind::fill(Block &r_block, bool p_gusts) {
	memset(&r_block, 0, sizeof(Block));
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
