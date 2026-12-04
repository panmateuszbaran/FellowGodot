/**************************************************************************/
/*  register_types.cpp                                                    */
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

#include "register_types.h"

#include "fellow_acoustic_portal_3d.h"
#include "fellow_acoustics_3d.h"
#include "fellow_audio_director.h"
#include "fellow_destructible_3d.h"
#include "fellow_gi_cover_3d.h"
#include "fellow_hlod_3d.h"
#include "fellow_ies_profile.h"
#include "fellow_light_function_3d.h"
#include "fellow_interior_material_3d.h"
#include "fellow_pipeline_warmer_3d.h"
#include "fellow_terrain_3d.h"
#include "fellow_vehicle_3d.h"
#include "fellow_vehicle_damage_3d.h"
#include "fellow_vehicle_effects_3d.h"
#include "fellow_world_streamer_3d.h"

#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "main/performance.h"
#include "servers/rendering/fellow_bake_shaders.h"
#include "servers/rendering/fellow_settings.h"
#include "servers/rendering/rendering_server.h"

// Milestone 50 (tools): the streaming systems in the debugger's Monitors tab, under "FellowEngine" (and to
// Performance.get_custom_monitor() in a game). Read when the debugger samples them, about once a second.
static const char *FELLOW_WORLD_MONITORS[] = {
	"FellowEngine/Texture streaming resident",
	"FellowEngine/Texture streaming wanted",
	"FellowEngine/Texture streaming pending",
	"FellowEngine/World cells loaded",
	"FellowEngine/World cells loading",
	"FellowEngine/Debris pieces", // milestone 74
	"FellowEngine/Acoustics time", // milestone 78: seconds a frame, averaged since the last sample
	"FellowEngine/Video memory (device)", // milestone 114: the device's own heaps (the driver's total counts the host's too)
	"FellowEngine/Upload staging", // milestone 114: RenderingDevice's transfer workers' staging buffers (host memory)
	"FellowEngine/Video memory budget", // milestone 120 (decision 0240): the operating system's, for the device's heaps
	"FellowEngine/Video memory used (driver)", // the process's usage of them as the operating system counts it
	"FellowEngine/Texture streaming budget", // the budget in force (texture_budget_mb, texture_budget_auto)
};

static Ref<ResourceFormatLoaderFellowIES> fellow_ies_loader; // milestone 315

static Variant _fellow_world_monitor(int p_which) {
	if (p_which <= 2 || p_which == 11) {
		RenderingServer *rs = RenderingServer::get_singleton();
		if (!rs) {
			return 0;
		}
		const Dictionary d = rs->fellow_get_texture_streaming_info();
		static const char *keys[3] = { "resident_bytes", "wanted_bytes", "pending" };
		return d.get(p_which == 11 ? "budget_bytes" : keys[p_which], 0);
	}
	if (p_which == 9 || p_which == 10) {
		const Dictionary st = Fellow::get_stats_dictionary();
		return st.get(p_which == 9 ? "memory_budget_bytes" : "memory_budget_usage_bytes", 0);
	}
	if (p_which == 5) {
		return FellowDestructible3D::get_debris_count();
	}
	if (p_which == 7 || p_which == 8) {
		const Dictionary st = Fellow::get_stats_dictionary();
		return st.get(p_which == 7 ? "memory_device_local_bytes" : "transfer_staging_bytes", 0);
	}
	if (p_which == 6) {
		static uint64_t last_frames = 0;
		static int64_t last_usec = 0;
		static double per_frame = 0.0;
		const Dictionary st = FellowAcoustics3D::get_global_stats();
		const uint64_t frames = uint64_t(int64_t(st.get("frames", 0)));
		const int64_t usec = st.get("usec", 0);
		if (frames != last_frames) {
			per_frame = frames > last_frames && usec >= last_usec ? (usec - last_usec) / double(frames - last_frames) / 1e6 : 0.0;
			last_frames = frames;
			last_usec = usec;
		}
		return per_frame;
	}
	int cells, loaded, loading;
	FellowWorldStreamer3D::get_totals(cells, loaded, loading);
	return p_which == 3 ? loaded : loading;
}

void initialize_fellow_world_module(ModuleInitializationLevel p_level) {
	if (p_level == MODULE_INITIALIZATION_LEVEL_SCENE) {
		GDREGISTER_CLASS(FellowDestructible3D); // milestone 74
		GDREGISTER_INTERNAL_CLASS(FellowFractureResult);
		GDREGISTER_CLASS(FellowHLOD3D);
		GDREGISTER_CLASS(FellowPipelineWarmer3D);
		GDREGISTER_CLASS(FellowStreamingCell3D);
		GDREGISTER_CLASS(FellowTerrain3D);
		GDREGISTER_CLASS(FellowTerrainLayer);
		GDREGISTER_CLASS(FellowTerrainFoliage);
		GDREGISTER_CLASS(FellowWorldStreamer3D);
		GDREGISTER_CLASS(FellowVehicle3D); // milestone 77
		GDREGISTER_CLASS(FellowWheel3D);
		GDREGISTER_CLASS(FellowAcoustics3D); // milestone 78
		GDREGISTER_CLASS(FellowAcousticPortal3D); // milestone 99
		GDREGISTER_CLASS(FellowVehicleEffects3D); // milestone 79
		GDREGISTER_CLASS(FellowVehicleDamage3D); // milestone 105
		GDREGISTER_CLASS(FellowSoundEvent); // milestone 82
		GDREGISTER_CLASS(FellowMixSnapshot);
		GDREGISTER_CLASS(FellowAudioDirector);
		GDREGISTER_CLASS(FellowInteriorMaterial3D); // milestone 188
		GDREGISTER_CLASS(FellowGICover3D); // milestone 294
		GDREGISTER_CLASS(FellowIESProfile); // milestone 315
		GDREGISTER_CLASS(FellowIESTexture);
		GDREGISTER_CLASS(FellowLightFunction3D); // milestone 321
		fellow_ies_loader.instantiate();
		ResourceLoader::add_resource_format_loader(fellow_ies_loader);
		FellowBakeShaders::register_provider(&FellowTerrain3D::fellow_bake_shader_codes); // milestone 61
		FellowBakeShaders::register_provider(&FellowInteriorMaterial3D::fellow_bake_shader_codes);

		Performance *performance = Performance::get_singleton();
		if (performance) {
			static const Performance::MonitorType types[12] = { Performance::MONITOR_TYPE_MEMORY, Performance::MONITOR_TYPE_MEMORY, Performance::MONITOR_TYPE_QUANTITY, Performance::MONITOR_TYPE_QUANTITY, Performance::MONITOR_TYPE_QUANTITY, Performance::MONITOR_TYPE_QUANTITY, Performance::MONITOR_TYPE_TIME, Performance::MONITOR_TYPE_MEMORY, Performance::MONITOR_TYPE_MEMORY, Performance::MONITOR_TYPE_MEMORY, Performance::MONITOR_TYPE_MEMORY, Performance::MONITOR_TYPE_MEMORY };
			for (int i = 0; i < 12; i++) {
				if (!performance->has_custom_monitor(FELLOW_WORLD_MONITORS[i])) {
					performance->add_custom_monitor(FELLOW_WORLD_MONITORS[i], callable_mp_static(&_fellow_world_monitor).bind(i), Vector<Variant>(), types[i]);
				}
			}
		}
	}
}

void uninitialize_fellow_world_module(ModuleInitializationLevel p_level) {
	if (p_level == MODULE_INITIALIZATION_LEVEL_SCENE) {
		FellowDestructible3D::clear_cache(); // the shared pieces' meshes and shapes, before the servers go
		FellowInteriorMaterial3D::cleanup_shader();
		if (fellow_ies_loader.is_valid()) {
			ResourceLoader::remove_resource_format_loader(fellow_ies_loader);
			fellow_ies_loader.unref();
		}
		Performance *performance = Performance::get_singleton();
		if (performance) {
			for (const char *id : FELLOW_WORLD_MONITORS) {
				if (performance->has_custom_monitor(id)) {
					performance->remove_custom_monitor(id);
				}
			}
		}
	}
}
