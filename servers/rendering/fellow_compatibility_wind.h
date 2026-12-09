/**************************************************************************/
/*  fellow_compatibility_wind.h                                           */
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

#include "core/math/vector2.h"
#include "core/templates/local_vector.h"
#include "core/templates/rid.h"

// FellowEngine (milestone 365, decision 0522): the wind's plants on the Compatibility renderer. The RenderingDevice
// renderers keep the wind and the plants' pushers in RendererRD::FellowWeather; the Compatibility renderer has none, so
// FellowWind3D and FellowFoliagePusher3D hand them here instead (on the render thread) and RasterizerSceneGLES3 binds
// them for the materials with the render mode fellow_wind: the same block's wind and pushers' part. Milestone 368
// (decision 0525): the trampling too, its stamps queued here for the renderer's full-screen pass.
class FellowCompatibilityWind {
public:
	static constexpr int PUSHERS_MAX = 8; // (RendererRD::FellowWeather::FOLIAGE_PUSHERS_MAX)

	struct Wind {
		bool enabled = false;
		Vector2 direction = Vector2(1.0f, 0.0f); // xz, unit: where the wind blows to
		float speed = 0.0f; // m/s
		float gustiness = 0.0f; // 0..1
		float offset = 0.0f; // m: how far the gust field has travelled along the wind
		float gust_size = 30.0f; // m
		float flutter = 1.0f;
		float time = 0.0f; // s: the sway's clock
		RID gust_texture; // the RenderingServer's texture (the gust field's tiling noise, r)
	};

	// What the Compatibility renderer's scene shader reads (scene.glsl's FellowWeatherBlock, std140): the head of
	// FellowWeatherData up to the wind's clock, then the tail RendererRD::FellowWeather writes after it.
	struct Block {
		float wind[4];
		float wind2[4];
		float wind_prev[4];
		float wind2_prev[4];
		float wind_time[4];
		float pushers_info[4];
		float pushers_bounds[4];
		float pushers_bounds_prev[4];
		float trample[4]; // on (1), the renderer's clock (s, modulo 4096), the recovery (s), 1 / the cell (1/m)
		float pushers[PUSHERS_MAX * 6][4];
	};

private:
	static Wind wind;
	static Wind wind_prev;
	static bool wind_has_prev;
	static float pushers[PUSHERS_MAX * 2][4];
	static float pushers_prev[PUSHERS_MAX * 2][4];
	static int pusher_count;
	static int pusher_prev_count;
	static uint64_t version;
	static LocalVector<float> trample_stamps; // 8 floats a stamp, waiting for the renderer
	static float trample_recovery;
	static float trample_cell;
	static bool trample_wanted;

public:
	// Each frame while a FellowWind3D blows (disabled: no wind, at once).
	static void set_wind(const Wind &p_wind);
	// The plants' pushers this frame and the last (two vec4 each: centre and radius, the trail's end and strength).
	static void set_pushers(const float *p_now, int p_count, const float *p_prev, int p_prev_count);
	static bool is_active() { return wind.enabled || pusher_count > 0 || pusher_prev_count > 0; }
	static RID get_gust_texture() { return wind.enabled ? wind.gust_texture : RID(); }
	// Changes whenever the block would (the renderer updates its buffer then).
	static uint64_t get_version() { return version; }
	static void fill(Block &r_block, bool p_gusts);

	// Milestone 368: a trampling pusher entered the tree (the renderer makes its textures and shader now, not at the first
	// footprint), and the stamps it gave (8 floats each, as the compute kernel's), the recovery (s) and the cell (m).
	static void request_trample() { trample_wanted = true; }
	static bool is_trample_wanted() { return trample_wanted || !trample_stamps.is_empty(); }
	static void add_trample_stamps(const float *p_stamps, int p_count, float p_recovery, float p_cell);
	// The stamps waiting (cleared), the recovery and the cell they were given with.
	static void take_trample_stamps(LocalVector<float> &r_stamps, float &r_recovery, float &r_cell);
};
