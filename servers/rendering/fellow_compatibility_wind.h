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

#include "core/math/transform_3d.h"
#include "core/math/vector2.h"
#include "core/object/object_id.h"
#include "core/templates/local_vector.h"
#include "core/templates/rid.h"

// FellowEngine (milestone 365, decision 0522): the wind's plants on the Compatibility renderer. The RenderingDevice
// renderers keep the wind and the plants' pushers in RendererRD::FellowWeather; the Compatibility renderer has none, so
// FellowWind3D and FellowFoliagePusher3D hand them here instead (on the render thread) and RasterizerSceneGLES3 binds
// them for the materials with the render mode fellow_wind: the same block's wind and pushers' part. Milestone 368
// (decision 0525): the trampling too, its stamps queued here for the renderer's full-screen pass. Milestone 391 (decision
// 0548): the weather on surfaces — FellowRain3D's wetness, puddles, frost and snow and its shelter, the same block's
// head as RendererRD::FellowWeather fills it.
class FellowCompatibilityWind {
public:
	static constexpr int PUSHERS_MAX = 8; // (RendererRD::FellowWeather::FOLIAGE_PUSHERS_MAX)
	static constexpr int DECALS_MAX = 32; // (milestone 403: a view's decals on the Compatibility renderer)
	static constexpr int DECAL_VEC4S = 10;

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

	// Milestone 391: the weather on surfaces, as FellowRain3D gives RendererRD::FellowWeather its State (no tracks: their
	// texture comes from a compute kernel). Milestone 393: the ripples' rain, clock and tile, for the renderer's pass.
	struct Surfaces {
		bool enabled = false;
		float wetness = 0.0f;
		float puddles = 0.0f;
		float rain = 0.0f; // 0..1: the drops' rate (the ripples)
		float time = 0.0f; // s
		float ripple_tile = 1.5f; // m
		float ripple_strength = 1.0f;
		float snow = 0.0f;
		float snow_sparkle = 0.0f;
		float freeze = 0.0f;
		float frost = 0.0f;
		float drying_patches = 0.0f;
		float slush = 0.0f;
		Vector2 rain_drift;
		float rain_slant = 0.0f;
		float snow_depth = 0.08f;
		RID occlusion_collider; // a particles collision heightfield (RS base RID), or none
		Transform3D occlusion_transform;
		Vector3 occlusion_extents;
		float occlusion_bias = 0.25f;
		// Milestone 394: the snow tracks' window (its centre, m, and side, m; 0: no tracks).
		Vector2 tracks_origin;
		float tracks_window = 0.0f;
		// Milestone 418 (decision 0575): the rainbow's strength (the rain seen lately) and whether the node can show one.
		float rainbow = 0.0f;
		bool rainbow_enabled = false;
	};

	// Milestone 428 (decision 0586): FellowWeathering3D's state, as it gives RendererRD::FellowWeather its WeatheringState:
	// the weathering's strengths and colours, and its layers (RS base RIDs of particles collision heightfields, bottom up,
	// drawn into the renderer's array of depth layers, `resolution` texels square; layer i spans
	// [base + i * layer_height - layer_overlap, base + (i + 1) * layer_height] around its own centre).
	static constexpr int WEATHERING_MAX_LAYERS = 16;
	struct Weathering {
		bool enabled = false;
		float strength = 1.0f;
		float streaks = 1.0f;
		float streak_length = 1.5f;
		float damp = 1.0f;
		float damp_height = 0.8f;
		float patina = 0.5f;
		float seed = 0.0f;
		float stain_color[3] = { 0.56f, 0.53f, 0.48f };
		float damp_color[3] = { 0.6f, 0.6f, 0.52f };
		uint32_t cull_mask = 0xFFFFF;
		RID layers[WEATHERING_MAX_LAYERS];
		float layer_center[WEATHERING_MAX_LAYERS][2] = {};
		uint32_t layer_count = 0;
		uint32_t resolution = 1024;
		float base = 0.0f;
		float size_x = 0.0f;
		float size_z = 0.0f;
		float layer_height = 3.0f;
		float layer_overlap = 0.1f;
	};

	// Milestone 394 (decision 0551): the snow tracks' work for the renderer's pass, as FellowRain3D gives its compute
	// kernel: the window (its centre in cells, its texels a side, a cell in m), the refill since the last pass (m) and the
	// stamps (8 floats each: x0, z0, x1, z1; radius, depth, the presser's height, its contact height).
	struct Tracks {
		int32_t origin[2] = { 0, 0 };
		int size = 0;
		float cell = 0.0f;
		float refill = 0.0f;
		LocalVector<float> stamps;
	};

	// What the Compatibility renderer's scene shader reads (drivers/gles3/shaders/fellow_weather_block_inc.glsl,
	// std140): FellowWeatherData's members the wind and (milestone 391) the weather on surfaces read, then the tail
	// RendererRD::FellowWeather writes after it.
	struct Block {
		float wind[4];
		float wind2[4];
		float wind_prev[4];
		float wind2_prev[4];
		float wind_time[4];
		float params[4]; // wetness, puddles, rain (0: no ripples), time
		float occlusion[4]; // origin x, origin z, 1 / width x, 1 / width z
		float occlusion2[4]; // origin y, half height, enabled, bias
		float ripples[4];
		float snow[4]; // cover, sparkle, depth (m), tracks (0)
		float tracks[4];
		float frost[4]; // ice, hoarfrost, drying patches, slush
		float slant[4]; // the drops' drift per metre of fall (x, z), how slanted the shelter is
		// Milestone 428 (decision 0586): the weathering, as RendererRD::FellowWeather's UBO has it — strength, streaks,
		// 1 / streak length, damp; damp height, patina, cull mask (a float), seed; the stain's colour; the damp's colour
		// and the layers' overlap; 1 / the layers' width (x, z); their base, a layer's height, their count, texels a metre;
		// the layers' centres (xz, two a vector).
		float weathering[4];
		float weathering2[4];
		float weathering3[4];
		float weathering4[4];
		float weathering_occ[4];
		float weathering_occ2[4];
		float weathering_centers[WEATHERING_MAX_LAYERS / 2][4];
		float pushers_info[4];
		float pushers_bounds[4];
		float pushers_bounds_prev[4];
		float trample[4]; // on (1), the renderer's clock (s, modulo 4096), the recovery (s), 1 / the cell (1/m)
		float pushers[PUSHERS_MAX * 6][4];
		// Milestone 401 (decision 0558): the frame's directional light function — its plane's axes over the tile's size
		// (view space) with the camera's place, then the light's index and the strength; written by the scene renderer.
		float light_function[3][4];
		// Milestone 403 (decision 0560): the view's decals (DECALS_MAX, DECAL_VEC4S each): the view to the decal's box
		// (3 rows), its normals' basis (3 columns; the first's w its cull mask), its normal and normal fade, its modulate
		// (linear, alpha faded), its emission energy (faded), albedo mix, upper and lower fades, and its textures' layers
		// + 1 (albedo, normal, ORM, emission); written by the scene renderer.
		float decals[DECALS_MAX * DECAL_VEC4S][4];
		// Milestone 411 (decision 0568): the frame's volumetric fog, as the scene shader and the sky read its volume — 1 /
		// its length, 1 / its detail spread, 1 when the frame is drawn the right way up (the screen's y flipped to find
		// the volume's) and its effect on the sky; the slices' width, height and count and the atlas's columns; 1 / the
		// atlas's size (x, y). Written by the scene renderer.
		float volumetric_fog[3][4];
		// Milestone 414 (decision 0571): the frame's light grid (lights/compatibility_light_grid) — its tiles across and
		// down, the words of a tile's mask, 1 when the frame is drawn the right way up; 1 / the near plane, the depth bins
		// over log2 of the depth's ratio to it, the bins, the lights (0: no grid). Written by the scene renderer.
		float light_grid[2][4];
		// Milestone 418 (decision 0575): the frame's rainbow — the point opposite the sun (view space) and ln 2 / the
		// distance at which half the bow shows; its light (rgb). Written by the scene renderer.
		float rainbow[2][4];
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
	static Surfaces surfaces;
	static ObjectID surfaces_owner;
	static bool wetting_node_seen;
	static Tracks tracks;
	static bool tracks_pending;
	static Weathering weathering;

public:
	// Each frame while a FellowWind3D blows (disabled: no wind, at once).
	static void set_wind(const Wind &p_wind);
	// The plants' pushers this frame and the last (two vec4 each: centre and radius, the trail's end and strength).
	static void set_pushers(const float *p_now, int p_count, const float *p_prev, int p_prev_count);
	static bool is_active() { return wind.enabled || pusher_count > 0 || pusher_prev_count > 0; }
	static RID get_gust_texture() { return wind.enabled ? wind.gust_texture : RID(); }
	// Changes whenever the block would (the renderer updates its buffer then).
	static uint64_t get_version() { return version; }
	// p_occlusion: the heightfield's texture is there to read (its part of the block left zero otherwise: no shelter);
	// p_ripples: the ripples' texture (milestone 393; without it the puddles lie still); p_tracks: the snow tracks'
	// texture (milestone 394).
	// p_weathering_layers: the layers drawn into the renderer's array (0: none), p_weathering_size its side (milestone 428).
	static void fill(Block &r_block, bool p_gusts, bool p_occlusion = false, bool p_ripples = false, bool p_tracks = false, int p_weathering_layers = 0, int p_weathering_size = 0);

	// Milestone 428 (decision 0586): FellowWeathering3D's state (on the render thread; disabled: none).
	static void set_weathering(const Weathering &p_weathering);
	static const Weathering &get_weathering() { return weathering; }
	static bool is_weathering() { return weathering.enabled && weathering.strength > 0.0f; }

	// Milestone 391: the weather on surfaces from the rain node p_owner (on the render thread); cleared by the same node.
	static void set_surfaces(const Surfaces &p_surfaces, ObjectID p_owner);
	static void clear_surfaces(ObjectID p_owner);
	static const Surfaces &get_surfaces() { return surfaces; }
	// Something wet, frosted or snowed on now.
	static bool is_wet() { return surfaces.enabled && (surfaces.wetness > 0.0f || surfaces.snow > 0.0f || surfaces.frost > 0.0f); }
	// Decision 0161's stable bits: a rain node has existed, dry or not (materials keep the code from then on).
	static bool is_wetting_node_seen() { return wetting_node_seen; }
	// Milestone 394: this frame's tracks (the refill and the stamps add up until the renderer takes them).
	static void add_tracks(const int32_t p_origin[2], int p_size, float p_cell, float p_refill, const float *p_stamps, int p_count);
	// The work waiting (false: none since the last time), cleared.
	static bool take_tracks(Tracks &r_tracks);

	// Milestone 368: a trampling pusher entered the tree (the renderer makes its textures and shader now, not at the first
	// footprint), and the stamps it gave (8 floats each, as the compute kernel's), the recovery (s) and the cell (m).
	static void request_trample() { trample_wanted = true; }
	static bool is_trample_wanted() { return trample_wanted || !trample_stamps.is_empty(); }
	static void add_trample_stamps(const float *p_stamps, int p_count, float p_recovery, float p_cell);
	// The stamps waiting (cleared), the recovery and the cell they were given with.
	static void take_trample_stamps(LocalVector<float> &r_stamps, float &r_recovery, float &r_cell);
};
