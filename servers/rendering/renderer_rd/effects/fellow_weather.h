/**************************************************************************/
/*  fellow_weather.h                                                      */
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
#include "core/templates/safe_refcount.h"
#include "servers/rendering/rendering_device.h"

namespace RendererRD {

// FellowEngine weather: wet surfaces (docs/decisions/0124-rain.md). The scene side is modules/fellow_fluid's
// FellowRain3D, which hands its state over on the render thread once per frame. While it is enabled the Forward+
// renderer specializes its depth pre-pass and opaque colour passes with `fellow_wetness`: every opaque material is
// wetted after its own code (and its decals) — porous surfaces darker, all of them glossier, puddles on flat ground with
// the rain's ripples — where the rain reaches it (a heightfield of the scene seen from above: a particle collision
// heightfield, which the rain's drops collide with too).
//
// Snow (docs/decisions/0128-snow.md): the same node in its snow mode; the same pass covers what faces up, where the
// snow falls, with snow.
//
// Wind (docs/decisions/0125-wind.md): the scene side is FellowWind3D. Materials with the render mode `fellow_wind` (a
// BaseMaterial3D's Wind group) are displaced in the vertex shader by the wind and its gusts, a noise field travelling
// with the wind; the previous frame's wind is kept for the motion vectors.
class FellowWeather {
	bool wetting_node_seen = false;
	static FellowWeather *singleton;

public:
	struct State {
		bool enabled = false;
		float wetness = 0.0f; // 0..1
		float puddles = 0.0f; // 0..1: share of the flat ground under standing water
		float rain = 0.0f; // 0..1: drops' rate (the ripples)
		float time = 0.0f;
		RID occlusion_collider; // a particles collision heightfield (RS base RID), or none: everything is exposed
		Transform3D occlusion_transform;
		Vector3 occlusion_extents;
		float occlusion_bias = 0.25f; // m: a surface this far below the heightfield's top still counts as the top
		RID ripple_texture; // RD texture: rain ripples' slopes (rg), mipmapped, tiling
		float ripple_tile = 1.5f; // m
		float ripple_strength = 1.0f;
		float snow = 0.0f; // 0..1: the snow cover (decision 0128)
		float snow_sparkle = 0.0f; // 0..1: the fresh snow's glints
		float freeze = 0.0f; // 0..1: how much of the wet surfaces' water is ice (decision 0136)
		float frost = 0.0f; // 0..1: hoarfrost on what is exposed to the sky
		float drying_patches = 0.0f; // 0..1: the ground wets and dries in patches, the puddles shrinking (decision 0138)
		float slush = 0.0f; // 0..1: the snow cover soaked with its meltwater (decision 0140)
		Vector2 rain_drift; // decision 0139: the drops' horizontal drift per metre of fall (the wind over their speed)
		float rain_slant = 0.0f; // 0..1: how much the shelter follows the slanted rain
		float snow_depth = 0.08f; // m (decision 0130: how deep tracks can go before the ground shows)
		RID tracks_texture; // RD texture (r16f): the tracks' depth in m (negative: a rim), world-anchored, wrapping
		Vector2 tracks_origin; // m: the window's centre
		float tracks_window = 0.0f; // m: its side (0: no tracks)
		float rainbow = 0.0f; // the rain's rainbow (decision 0134): its strength times the rain seen lately
		bool rainbow_enabled = false; // an active rain node with a rainbow: the bow's shader made before its first (0169)
		float shafts = 0.0f; // rain shafts (decision 0135): the rain's (or snow's) rate, times its shafts' strength
		bool shafts_snow = false;
		float showers = 0.0f; // decision 0137: > 0 while a rain node raining asks where the clouds let it fall
	};

	struct WindState {
		bool enabled = false;
		Vector2 direction = Vector2(1.0f, 0.0f); // xz, unit: where the wind blows to
		float speed = 0.0f; // m/s
		float gustiness = 0.0f; // 0..1: the gusts' share of the speed
		float offset = 0.0f; // m: how far the gust field has travelled along the wind
		float gust_size = 30.0f; // m
		float flutter = 1.0f; // scale of the leaves' flutter
		float time = 0.0f; // s: the sway's clock (FellowWind3D's time, repeating)
		RID gust_texture; // RD texture: the gust field's tiling noise (r)
	};

	// A lightning flash (decision 0131): the volumetric clouds glow around it.
	struct LightningState {
		bool active = false;
		Vector3 position; // the flash in the cloud, world (m)
		Color color; // its light (colour * energy, the stroke's envelope included)
		float radius = 1000.0f; // m: how far through the cloud it lights
	};

	// The sky under a FellowWeather3D (decision 0132): the volumetric clouds' coverage and density in place of the project
	// settings', and the sun dimmed on the scene's surfaces by the clouds over it (not in the sky or on the clouds).
	struct SkyState {
		bool active = false; // the clouds' coverage and density
		float coverage = 0.45f;
		float density = 1.0f;
		RID sun_light; // RS light (base) RID: the sun the clouds dim
		float sun_factor = 1.0f;
	};

	// The volumetric clouds' shadow on the scene (decision 0133): the sun's light through the cloud layer over the ground
	// around the camera, set by the renderer each frame before the colour passes.
	struct CloudShadowState {
		bool active = false;
		RID texture; // RD texture (r16f): the sun's transmittance through the clouds
		Vector2 origin; // m: the map's centre
		float extent = 16000.0f; // m: its side
		float strength = 1.0f;
		uint32_t light_index = 0; // the sun's index among the frame's directional lights
		Vector3 sun_direction = Vector3(0, 1, 0); // world, towards the sun
		float ground_height = 0.0f; // m
		float beyond = 1.0f; // the sun's share beyond the map (the clear sky's share)
		float sky_cover = 0.0f; // 0..1: how grey the sky's light is under the clouds (its ambient light, its reflections)
	};

	// Milestone 381 (decision 0538): the smoke's shadow on the Mobile renderer's surfaces — FellowGas's sun map (its
	// SunMap) for the first directional light, which has shadows.
	struct GasShadowState {
		bool active = false;
		RID texture; // RGBA16F: the optical depth at the middle and end of the volumes' stretch, its start and end (m)
		Vector3 origin; // world: the map's corner
		Vector3 axis_u; // world: its sides (m)
		Vector3 axis_v;
		Vector3 direction; // down from the sun
	};

	// Weathering (decision 0332): years of weather on every opaque surface of the instances in `cull_mask` — a patina,
	// dark streaks hanging from the ledges above, damp at the foot of the walls — from the scene's shape seen from above
	// in layers: a stack of heightfields `layer_height` tall each, so that a sill under a cornice is seen in its own
	// layer (one heightfield sees only the highest surface over each point).
	static constexpr int WEATHERING_MAX_LAYERS = 16;
	// Decision 0515: the most FellowFoliagePusher3D spheres the plants are pushed aside by (the nearest the camera).
	static constexpr int FOLIAGE_PUSHERS_MAX = 8;
	struct WeatheringState {
		bool enabled = false;
		float strength = 1.0f; // 0..1
		float streaks = 1.0f; // 0..1
		float streak_length = 1.5f; // m
		float damp = 1.0f; // 0..1
		float damp_height = 0.8f; // m
		float patina = 0.5f; // 0..1
		float seed = 0.0f;
		Color stain_color = Color(0.56f, 0.53f, 0.48f); // what a full streak multiplies the albedo by
		Color damp_color = Color(0.6f, 0.6f, 0.52f); // what full damp multiplies it by
		uint32_t cull_mask = 0xFFFFF;
		// The layers, bottom up: RS base RIDs of particles collision heightfields, drawn into one 2D array texture's
		// layers (`resolution` texels square); layer i spans [base + i * layer_height - layer_overlap,
		// base + (i + 1) * layer_height] around its own centre (they follow the camera one a frame).
		RID layers[WEATHERING_MAX_LAYERS];
		float layer_center[WEATHERING_MAX_LAYERS][2] = {};
		uint32_t layer_count = 0;
		uint32_t resolution = 1024;
		float base = 0.0f; // m
		float size_x = 0.0f; // m
		float size_z = 0.0f; // m
		float layer_height = 3.0f; // m
		float layer_overlap = 0.1f; // m
	};

	// std140: the shader's FellowWeatherData.
	struct UBO {
		float params[4]; // wetness, puddles, rain, time
		float occlusion[4]; // origin x, origin z, 1 / (2 extents x), 1 / (2 extents z)
		float occlusion2[4]; // origin y, extents y, enabled, bias
		float ripples[4]; // 1 / tile, strength, -, -
		float wind[4]; // direction x, direction z, speed, gustiness
		float wind2[4]; // offset along the wind, 1 / gust size, flutter, enabled
		float wind_prev[4]; // the previous frame's wind (motion vectors)
		float wind2_prev[4];
		float wind_time[4]; // this frame's and the previous frame's time of the wind
		float snow[4]; // cover, sparkle, depth (m), tracks on (decision 0128, 0130)
		float tracks[4]; // the tracks' window: centre x, z (m), 1 / side (m), half its side less a margin (m)
		float cloud_shadow[4]; // the clouds' shadow map (decision 0133): centre x, z (m), 1 / side (1/m), strength
		float cloud_shadow2[4]; // the sun's directional light index, its direction's x / y and z / y, the ground (m)
		float cloud_shadow3[4]; // beyond the map: the sun's share there; the sky's light's cover (greyed)
		float frost[4]; // decision 0136: the water's ice (0..1), the hoarfrost (0..1); 0138: the drying's patches (0..1); 0140: the slush (0..1)
		float slant[4]; // decision 0139: the rain's drift per metre of fall (x, z), how slanted it counts (0..1)
		float weathering[4]; // decision 0332: strength, streaks, 1 / streak length (1/m), damp
		float weathering2[4]; // damp height (m), patina, cull mask (a float: 20 bits), seed
		float weathering3[4]; // stain colour (rgb)
		float weathering4[4]; // damp colour (rgb), the layers' overlap (m)
		float weathering_occ[4]; // the layers' 1 / width x, 1 / width z
		float weathering_occ2[4]; // their base (m), a layer's height (m), the layers' count, texels per metre
		float weathering_centers[8][4]; // each layer's centre (x, z): two a vec4
		// Decision 0515: the plants' pushers (FellowFoliagePusher3D) — outside the shader's FellowWeatherData, after it in
		// the block (the passes that copy that struct do not copy these).
		float pushers_info[4]; // this frame's pushers, the previous frame's
		float pushers_bounds[4]; // what this frame's reach, together: min x, min z, max x, max z (m)
		float pushers_bounds_prev[4];
		float trample[4]; // decision 0520: on (1), the renderer's clock (s, modulo 4096), the recovery (s), 1 / the cell (1/m)
		// Three a pusher: (centre, radius), (its trail's end, strength), (the centre x, z and the square of the radius of
		// the circle its sphere and trail reach); this frame's, then the previous frame's from 3 x MAX.
		float pushers[FOLIAGE_PUSHERS_MAX * 6][4];
		// Milestone 381 (decision 0538): the smoke's sun map (Mobile's scene shader; after the pushers, so that no other
		// field moves): uv = dot(p, gas_shadow[0].xyz) + w, dot(p, gas_shadow[1].xyz) + w; the distance down the light's
		// way dot(p, gas_shadow[2].xyz) + w; gas_shadow[3].x: 1 while on.
		float gas_shadow[4][4];
		// Milestone 388 (decision 0545): the environment's volumetric fog on Mobile (its scene shader reads the froxel
		// volume, binding 35): 1 while on, 1 / its length (1/m), its detail spread's exponent, -.
		float volumetric_fog[4];
	};

private:
	State state;
	WindState wind;
	WindState wind_prev;
	bool wind_has_prev = false;
	LightningState lightning;
	SkyState sky;
	CloudShadowState cloud_shadow;
	GasShadowState gas_shadow;
	float volumetric_fog[3] = {}; // milestone 388: on (1), 1 / length, detail spread's exponent
	WeatheringState weathering;
	// Decision 0515: each pusher's (centre, radius) and (its trail's end, strength), this frame's and the last one's.
	float foliage_pushers[FOLIAGE_PUSHERS_MAX * 2][4] = {};
	float foliage_pushers_prev[FOLIAGE_PUSHERS_MAX * 2][4] = {};
	int foliage_pusher_count = 0;
	int foliage_pusher_prev_count = 0;
	// Decision 0520: the trampled plants' texture (FellowFoliagePusher3D's, rgba32f, 256 cells a side, wrapping), its
	// cell (m), how long they take to stand up (s), and the renderer's time (s) after which none lies down any more.
	RID trample_texture;
	float trample_cell = 0.25f;
	float trample_recovery = 20.0f;
	double trample_until = -1.0;
	bool trample_written = false; // (the block last written with them lying down)
	// Decision 0332: the weathering's layers' depth, one layer each (the heightfields draw into it).
	RID weathering_array;
	uint32_t weathering_array_size = 0;
	uint32_t weathering_array_layers = 0;
	RID weathering_targeted[WEATHERING_MAX_LAYERS];
	void _weathering_untarget();
	RID ubo;
	bool ubo_dirty = true;
	// Showers (decision 0137): the clouds' rain at the camera, read back from the GPU (render thread), read by the rain
	// node (main thread).
	static SafeNumeric<float> rain_here;
	static SafeNumeric<uint64_t> rain_here_msec;

public:
	static FellowWeather *get_singleton();
	static FellowWeather *get_singleton_if_exists() { return singleton; }
	// Decision 0161: a node that can wet the scene (a FellowRain3D) has existed, dry or not.
	void fellow_note_wetting_node() { wetting_node_seen = true; }
	bool fellow_wetting_node_seen() const { return wetting_node_seen; }
	static void finalize();

	void set_state(const State &p_state);
	// Once per frame while a FellowWind3D is active; the previous call's state becomes the previous frame's.
	void set_wind_state(const WindState &p_wind);
	bool is_active() const { return state.enabled || wind.enabled || cloud_shadow.active || gas_shadow.active || volumetric_fog[0] > 0.0f || weathering.enabled || foliage_pusher_count > 0 || foliage_pusher_prev_count > 0 || is_trampled(); }
	// Decision 0515: the plants' pushers this frame and the last (two vec4 each: centre and radius, the trail's end and
	// strength; at most FOLIAGE_PUSHERS_MAX), whenever they change (FellowFoliagePusher3D).
	void set_foliage_pushers(const float *p_now, int p_count, const float *p_prev, int p_prev_count);
	int get_foliage_pusher_count() const { return foliage_pusher_count; }
	// Decision 0520: the trampled plants' texture after a stamp into it (its owner keeps it), lying down until `p_until`
	// (the renderer's clock, s).
	void set_trample(RID p_texture, float p_cell, float p_recovery, double p_until);
	// Some plants still lie down (the texture bound at 66 and the strands' 23 while so).
	bool is_trampled() const;
	RID get_trample_texture() const { return is_trampled() ? trample_texture : RID(); }
	// Decision 0332: once per frame while a FellowWeathering3D is active.
	void set_weathering_state(const WeatheringState &p_weathering);
	const WeatheringState &get_weathering_state() const { return weathering; }
	// Weathering drawn this frame (enabled, some strength, its layers).
	bool is_weathering() const { return weathering.enabled && weathering.strength > 0.0f && weathering.cull_mask != 0; }
	const State &get_state() const { return state; }
	const WindState &get_wind_state() const { return wind; }
	void set_lightning_state(const LightningState &p_lightning) { lightning = p_lightning; }
	const LightningState &get_lightning_state() const { return lightning; }
	void set_sky_state(const SkyState &p_sky) { sky = p_sky; }
	const SkyState &get_sky_state() const { return sky; }
	// The share of a light's energy the weather's clouds leave it (decision 0132's sun_factor) for what takes the scene's
	// lights itself — SDFGI's and VoxelGI's light, the atmosphere's aerial perspective (milestone 214): their sun had
	// stayed whole under an overcast sky. 1 for any other light, or without a weather. (The clouds' shadow map, when they
	// cast one, is for the surfaces; these take the weather's mean share.)
	static float indirect_light_factor(RID p_light) {
		const FellowWeather *w = get_singleton_if_exists();
		if (!w || !w->sky.sun_light.is_valid() || w->sky.sun_light != p_light) {
			return 1.0f;
		}
		return w->sky.sun_factor;
	}
	void set_cloud_shadow(const CloudShadowState &p_shadow);
	const CloudShadowState &get_cloud_shadow() const { return cloud_shadow; }
	RID get_cloud_shadow_texture() const { return cloud_shadow.active ? cloud_shadow.texture : RID(); }
	void set_gas_shadow(const GasShadowState &p_shadow);
	// Milestone 388 (decision 0545): Mobile's volumetric fog this frame (p_on false: none).
	void set_volumetric_fog(bool p_on, float p_inv_length, float p_detail_spread);
	RID get_gas_shadow_texture() const { return gas_shadow.active ? gas_shadow.texture : RID(); }
	bool is_gas_shadowing() const { return gas_shadow.active && gas_shadow.texture.is_valid(); }
	// The clouds shade the sun this frame (their map, at some strength).
	bool is_cloud_shadowing() const { return cloud_shadow.active && cloud_shadow.texture.is_valid() && cloud_shadow.strength > 0.0f; }
	static void set_rain_here(float p_rain);
	// The share of the rain falling at the camera (0..1) as the clouds let it, or -1 when it is not known (no clouds
	// probed in the last half second).
	static float get_rain_here();
	RID get_uniform_buffer();
	RID get_occlusion_texture() const;
	// Decision 0332: the weathering's layers (binding 55: a 2D array, one layer each), or none while it is off.
	RID get_weathering_layers_texture() const;
	RID get_ripple_texture() const;
	RID get_gust_texture() const;
	RID get_tracks_texture() const;

	FellowWeather();
	~FellowWeather();
};

} // namespace RendererRD
