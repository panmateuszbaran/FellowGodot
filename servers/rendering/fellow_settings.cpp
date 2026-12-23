/**************************************************************************/
/*  fellow_settings.cpp                                                   */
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

#include "fellow_settings.h"

#include "core/config/engine.h"
#include "core/os/os.h"
#include "core/variant/dictionary.h"
#include "servers/rendering/fellow_cluster_dag_settings.h"
#include "servers/rendering/fellow_depth_fit.h"
#include "servers/rendering/fellow_gi_follow.h"
#include "servers/rendering/fellow_hitch_sampler.h"
#include "servers/rendering/fellow_memory_counters.h"
#include "servers/rendering/fellow_parallel.h"
#include "servers/rendering/fellow_positional_shadow_cache.h"
#include "servers/rendering/fellow_virtual_shadow.h"
#include "servers/rendering/renderer_compositor.h"
#include "servers/rendering/rendering_device.h"
#include "servers/rendering/rendering_server_default.h"
#include "servers/rendering/rendering_server_globals.h"

#include <atomic>

void Fellow::register_settings() {
	GLOBAL_DEF("rendering/fellow/enabled", true);
	GLOBAL_DEF("rendering/fellow/postfx/enabled", true);
	GLOBAL_DEF("rendering/fellow/postfx/taa_resolve_v2", true);
	GLOBAL_DEF("rendering/fellow/postfx/taa_tile16", false);
	// Visual features (milestone 16 on): off by default, they add to the image what the project turns on.
	GLOBAL_DEF("rendering/fellow/post/motion_blur/enabled", false); // decision 0078
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/motion_blur/amount", PROPERTY_HINT_RANGE, "0,1,0.01"), 0.5); // fraction of the frame the shutter is open
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/post/motion_blur/samples", PROPERTY_HINT_RANGE, "2,64,1"), 12);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/motion_blur/max_radius", PROPERTY_HINT_RANGE, "1,32,0.5,suffix:px"), 32.0);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/sharpen/strength", PROPERTY_HINT_RANGE, "0,1,0.01"), 0.0); // decision 0110
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/bloom/lens_dirt", PROPERTY_HINT_RANGE, "0,20,0.01"), 0.0); // decision 0111
	GLOBAL_DEF("rendering/fellow/post/bloom/enabled", false); // decision 0112
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/bloom/intensity", PROPERTY_HINT_RANGE, "0,1,0.001"), 0.05);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/bloom/scatter", PROPERTY_HINT_RANGE, "0,1,0.01"), 0.7);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/bloom/lens_flare", PROPERTY_HINT_RANGE, "0,10,0.01"), 0.0); // decision 0113
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/bloom/lens_flare_threshold", PROPERTY_HINT_RANGE, "0,100000,0.1,or_greater"), 8.0);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/light_shafts/intensity", PROPERTY_HINT_RANGE, "0,10,0.01"), 0.0); // decision 0116
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/light_shafts/threshold", PROPERTY_HINT_RANGE, "0,100,0.01,or_greater"), 0.5);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/light_shafts/length", PROPERTY_HINT_RANGE, "0,1,0.01"), 0.9);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/white_balance/temperature", PROPERTY_HINT_RANGE, "1500,15000,10,suffix:K"), 6500.0); // decision 0114
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/white_balance/tint", PROPERTY_HINT_RANGE, "-1,1,0.01"), 0.0);
	GLOBAL_DEF("rendering/fellow/post/clouds/enabled", false); // decision 0109
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/clouds/coverage", PROPERTY_HINT_RANGE, "0,1,0.01"), 0.45);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/clouds/density", PROPERTY_HINT_RANGE, "0,5,0.01"), 1.0);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/clouds/altitude", PROPERTY_HINT_RANGE, "0.1,10,0.1,suffix:km"), 1.5);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/clouds/thickness", PROPERTY_HINT_RANGE, "0.1,10,0.1,suffix:km"), 2.5);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/clouds/wind", PROPERTY_HINT_RANGE, "0,0.2,0.001,suffix:km/s"), 0.01);
	GLOBAL_DEF("rendering/fellow/post/clouds/interleaved", true); // decision 0115
	GLOBAL_DEF("rendering/fellow/post/clouds/detail", true); // decision 0310: fine steps inside the clouds, deeper erosion, the powder term
	GLOBAL_DEF("rendering/fellow/post/clouds/realism", true); // decision 0324: finer octaves, the sky's light through the clouds, the aerial perspective
	GLOBAL_DEF("rendering/fellow/post/clouds/domes", true); // milestone 257: domes over the footprints, not walls
	GLOBAL_DEF(PropertyInfo(Variant::COLOR, "rendering/fellow/post/clouds/light_color", PROPERTY_HINT_COLOR_NO_ALPHA), Color(1, 1, 1)); // milestone 257
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/clouds/shadows", PROPERTY_HINT_RANGE, "0,1,0.01"), 1.0); // decision 0133
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/clouds/sky_light", PROPERTY_HINT_RANGE, "0,1,0.01"), 1.0); // decision 0133
	GLOBAL_DEF("rendering/fellow/post/atmosphere/enabled", false); // decision 0108
	GLOBAL_DEF("rendering/fellow/post/atmosphere/aerial_perspective", true);
	GLOBAL_DEF("rendering/fellow/post/atmosphere/sun_transmittance", true); // the sun's light coloured by the atmosphere
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/atmosphere/aerial_distance_scale", PROPERTY_HINT_RANGE, "0,100,0.01"), 1.0);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/atmosphere/mie_scale", PROPERTY_HINT_RANGE, "0,20,0.01"), 1.0);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/atmosphere/rayleigh_scale", PROPERTY_HINT_RANGE, "0,10,0.01"), 1.0);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/atmosphere/ground_albedo", PROPERTY_HINT_RANGE, "0,1,0.01"), 0.3);
	GLOBAL_DEF("rendering/fellow/post/atmosphere/srgb_rayleigh", true); // false: Unreal's coefficients
	GLOBAL_DEF("rendering/fellow/post/contact_shadows/enabled", false); // decision 0107
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/contact_shadows/length", PROPERTY_HINT_RANGE, "0.01,5,0.01,suffix:m"), 0.3);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/post/contact_shadows/steps", PROPERTY_HINT_RANGE, "2,64,1"), 8);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/contact_shadows/thickness", PROPERTY_HINT_RANGE, "0.001,1,0.001,suffix:m"), 0.02);
	GLOBAL_DEF("rendering/fellow/post/contact_shadows/local_lights", false); // decision 0464
	GLOBAL_DEF("rendering/fellow/post/exposure/histogram", false); // decision 0105
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/exposure/low_percent", PROPERTY_HINT_RANGE, "0,100,0.5,suffix:%"), 10.0);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/exposure/high_percent", PROPERTY_HINT_RANGE, "0,100,0.5,suffix:%"), 90.0);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/exposure/speed_up", PROPERTY_HINT_RANGE, "0,20,0.1"), 3.0); // exposure rising (to darker scenes)
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/exposure/speed_down", PROPERTY_HINT_RANGE, "0,20,0.1"), 1.0);
	GLOBAL_DEF("rendering/fellow/post/exposure/mobile", false); // milestone 380, decision 0537
	GLOBAL_DEF_RST("rendering/fellow/post/volumetric_fog/mobile", false); // milestone 388, decision 0545 (its shaders made at the start)
	GLOBAL_DEF_RST("rendering/fellow/post/volumetric_fog/compatibility", false); // milestone 411, decision 0568 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/post/compatibility_glow", false); // milestone 426, decision 0584 (changes the image)
	GLOBAL_DEF("rendering/fellow/post/local_exposure/enabled", false); // decision 0106
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/local_exposure/highlight_contrast", PROPERTY_HINT_RANGE, "0,1,0.01"), 0.8);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/local_exposure/shadow_contrast", PROPERTY_HINT_RANGE, "0,1,0.01"), 0.8);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/local_exposure/detail_strength", PROPERTY_HINT_RANGE, "0,4,0.01"), 1.0);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/local_exposure/blurred_blend", PROPERTY_HINT_RANGE, "0,1,0.01"), 0.6);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/local_exposure/blur_size", PROPERTY_HINT_RANGE, "0.05,1,0.01"), 0.5);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/lens/chromatic_aberration", PROPERTY_HINT_RANGE, "-0.05,0.05,0.0005"), 0.0); // decision 0079
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/lens/vignette", PROPERTY_HINT_RANGE, "0,1,0.01"), 0.0);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/lens/vignette_smoothness", PROPERTY_HINT_RANGE, "0.01,1,0.01"), 0.5);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/post/lens/film_grain", PROPERTY_HINT_RANGE, "0,0.2,0.001"), 0.0);
	// Ray tracing (decision 0080; start-up): mesh buffers usable as acceleration structure inputs, a scene of the
	// instances near the camera built for the ray-traced effects that are on.
	GLOBAL_DEF_RST("rendering/fellow/raytracing/enabled", false);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/raytracing/radius", PROPERTY_HINT_RANGE, "10,5000,1,suffix:m"), 200.0);
	GLOBAL_DEF("rendering/fellow/raytracing/skinned", true); // skinned and blend shape meshes rebuilt when they change
	GLOBAL_DEF("rendering/fellow/raytracing/multimesh", true); // MultiMesh instances in the scene (decision 0080)
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/raytracing/multimesh_min_angle", PROPERTY_HINT_RANGE, "0,10,0.05,suffix:°"), 1.0); // MultiMesh instances smaller than this seen from the camera left out (as Unreal's r.RayTracing.Culling.Angle)
	GLOBAL_DEF("rendering/fellow/raytracing/ambient_occlusion", false); // decision 0081: RTAO in place of SSAO
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/raytracing/ao_rays", PROPERTY_HINT_RANGE, "1,16,1"), 2);
	GLOBAL_DEF("rendering/fellow/raytracing/ao_interleaved", true); // a quarter of the pixels traced per frame, the others from history
	GLOBAL_DEF("rendering/fellow/raytracing/sun_shadows", false); // decision 0082: the first directional light's shadow traced
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/raytracing/sun_shadow_rays", PROPERTY_HINT_RANGE, "1,16,1"), 1); // per pixel and frame (soft shadows)
	GLOBAL_DEF("rendering/fellow/raytracing/sun_shadows_interleaved", true); // a quarter of the pixels traced per frame, the others from history clamped to the traced neighbours
	GLOBAL_DEF("rendering/fellow/raytracing/gi", false); // decision 0083: DDGI probes in place of the ambient light
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/raytracing/gi_probe_spacing", PROPERTY_HINT_RANGE, "0.25,16,0.05,suffix:m"), 2.0);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/raytracing/gi_probes_xz", PROPERTY_HINT_RANGE, "4,64,1"), 24);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/raytracing/gi_probes_y", PROPERTY_HINT_RANGE, "2,32,1"), 8);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/raytracing/gi_rays", PROPERTY_HINT_RANGE, "16,256,1"), 128);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/raytracing/gi_hysteresis", PROPERTY_HINT_RANGE, "0,0.999,0.001"), 0.97);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/raytracing/gi_energy", PROPERTY_HINT_RANGE, "0,4,0.01"), 1.0);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/raytracing/gi_sky_leak", PROPERTY_HINT_RANGE, "0,1,0.01"), 0.1); // the share of the ambient light kept where the probes are dark (Lumen's "skylight leaking")
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/raytracing/gi_update_interval", PROPERTY_HINT_RANGE, "1,8,1"), 4); // frames between a probe's updates (a share of the probes traced per frame)
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/raytracing/gi_cascades", PROPERTY_HINT_RANGE, "1,2,1"), 2); // 2: a coarser volume (4 x the spacing, half the update rate) around the fine one, read where it ends
	GLOBAL_DEF("rendering/fellow/raytracing/gi_probe_relocation", true); // probes moved out of geometry and away from surfaces (within their cell)
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/sdfgi/trace_max_steps", PROPERTY_HINT_RANGE, "8,256,1"), 64); // sdfgi/screen_gather: a ray's steps through each of SDFGI's cascades
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/sdfgi/trace_surface_bias", PROPERTY_HINT_RANGE, "0,2,0.05"), 1.0); // sdfgi/screen_gather: a ray hits a surface this many cells short of the field's distance (SDFGI's own rays: 1)
	GLOBAL_DEF("rendering/fellow/sdfgi/screen_gather", false); // decision 0308: where the environment enables SDFGI, its diffuse light gathered per screen probe (rays through its distance fields) in place of its world probes'
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/sdfgi/screen_gather_tile", PROPERTY_HINT_RANGE, "4,64,1,suffix:px"), 16); // a screen probe per tile of this many pixels
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/sdfgi/screen_gather_rays", PROPERTY_HINT_RANGE, "8,64,1"), 16); // rays per screen probe and frame
	GLOBAL_DEF("rendering/fellow/sdfgi/screen_gather_filter", true); // the probes' light averaged over their neighbours on the same surface before the pixels read it
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/sdfgi/screen_gather_history", PROPERTY_HINT_RANGE, "1,64,1"), 16); // frames a probe's light is averaged over (where its surface stays in view)
	GLOBAL_DEF_RST("rendering/fellow/sdfgi/precise", true); // decision 0440: SDFGI without what Vulkan leaves to the driver: its distance field in 16 bits (an 8-bit one filtered at 8 bits self-shadowed sunlit walls), an unlit cell's anisotropy 0 (not 0 / 0)
	GLOBAL_DEF_RST("rendering/fellow/sdfgi/exact_probe_light", true); // decision 0441: SDFGI's probes' light at the scale of Godot's sky light (stock multiplied their spherical harmonics by 4 where pi is right: 27 % too bright)
	GLOBAL_DEF("rendering/fellow/sdfgi/bounce_probe_visibility", false); // decision 0480: a cell's bounce light only from the probes it sees through the distance field (small rooms with thin walls)
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/sdfgi/bounce_probe_visibility_share", PROPERTY_HINT_RANGE, "0,1,0.01"), 0.5); // decision 0480: a face seeing less than this share of its probes' weight takes that share of their light
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/sdfgi/hit_face", PROPERTY_HINT_ENUM, "Gradient,Gradient Facing The Ray,Towards The Ray"), 0); // decision 0483: which face of the cell a ray of SDFGI's probes or of the screen gather hits lights it
	GLOBAL_DEF("rendering/fellow/sdfgi/hit_light_per_cell", false); // decision 0497: the screen gather's hit lit by the cells around it each by its own light and faces, not their light and faces interpolated apart
	GLOBAL_DEF_RST("rendering/fellow/sdfgi/skip_embedded_probes", true); // decision 0447: the gather weighs a probe inside a solid (a wall, a slab) as an occluded one: it sees both sides, a room lit from outside
	GLOBAL_DEF("rendering/fellow/sdfgi/follow_changes", false); // decision 0397: cascades voxelized again where static GI geometry or its materials changed
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/sdfgi/voxelized_cascades_per_frame", PROPERTY_HINT_RANGE, "0,8,1"), 0); // decision 0485: at most this many cascades voxelized (whole or a scroll's slabs) a frame — a camera cut moves them all at once —, those left waiting first, then the finest (0: all at once, stock)
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/sdfgi/follow_interval", PROPERTY_HINT_RANGE, "1,120,1"), 8); // frames between two cascades' refreshes
	GLOBAL_DEF("rendering/fellow/sdfgi/screen_gather_persistent", true); // a probe keeps its point and its history while that point stays in view in its tile (milestone 168)
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/sdfgi/screen_gather_pixel_history", PROPERTY_HINT_RANGE, "1,32,1"), 8); // frames a pixel's gathered light is averaged over where its surface point stays in view, followed by the camera's motion (1: none; milestone 191)
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/sdfgi/screen_gather_contact", PROPERTY_HINT_RANGE, "0,1,0.05"), 0.0); // decision 0433: the gathered light's contact detail, its strength (0: off)
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/sdfgi/screen_gather_contact_reach", PROPERTY_HINT_RANGE, "0.05,2,0.01,suffix:m"), 0.3); // how far from each pixel the depth buffer's occluders count for it
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/sdfgi/screen_gather_screen_trace", PROPERTY_HINT_RANGE, "0,8,0.1,suffix:m"), 1.5); // decision 0434: the SDF gather's rays' first metres through the depth buffer (0: off)
	GLOBAL_DEF("rendering/fellow/raytracing/gi_screen_gather", false); // decision 0308: with DDGI's screen pass, the first bounce traced per screen probe (sdfgi/screen_gather_* tile, rays, history, filter), DDGI's probes for the further bounces; no sky leak then
	GLOBAL_DEF("rendering/fellow/raytracing/gi_screen_gather_feedback", true); // the gather's rays' further bounces from the previous frame's screen probes where it saw their hits (DDGI's probes elsewhere)
	GLOBAL_DEF("rendering/fellow/raytracing/reflections", false); // decision 0084: traced reflections in place of SSR
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/raytracing/reflections_max_roughness", PROPERTY_HINT_RANGE, "0,1,0.01"), 0.7); // SSR's range (it fades out from 0.6 to 0.7)
	GLOBAL_DEF("rendering/fellow/raytracing/reflections_interleaved", true); // surfaces rougher than 0.3 traced a quarter of the pixels per frame
	GLOBAL_DEF("rendering/fellow/debug/raytracing_decode_positions", false);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/debug/raytracing_gi_dump_every", PROPERTY_HINT_RANGE, "0,10000,1"), 0); // DDGI probes written to user://fellow_ddgi_dump.bin every n updates (diagnostics; stalls the GPU)
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/debug/sdfgi_dump_frame", PROPERTY_HINT_RANGE, "0,100000,1"), 0); // decision 0440: SDFGI's state written to user://fellow_sdfgi_n.bin after its n-th probe update (diagnostics; stalls the GPU)
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/debug/sdfgi_dump_frames", PROPERTY_HINT_RANGE, "1,64,1"), 1); // and after as many updates in a row
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/debug/sdfgi_load_frame", PROPERTY_HINT_RANGE, "0,100000,1"), 0); // decision 0440: after its n-th probe update SDFGI's state is replaced by user://fellow_sdfgi_load.bin (a dump of the same scene)
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/debug/raytracing_gi_reference", PROPERTY_HINT_RANGE, "0,16,1"), 0); // n > 0: a path traced per pixel (n bounces, accumulated while the camera stands still) in place of the probes' irradiance: a reference for DDGI
	GLOBAL_DEF("rendering/fellow/debug/raytracing_gi_in_shader", false); // DDGI looked up by the opaque passes themselves (no screen pass): for comparisons
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/debug/raytracing_view", PROPERTY_HINT_ENUM, "Off,Hit Distance,Depth Match"), 0); // compressed positions decoded even where the device builds from them
	GLOBAL_DEF("rendering/fellow/animation/elide_modifier_backup", true); // decision 0076 (exact; on from fellow168)
	GLOBAL_DEF("rendering/fellow/animation/full_weight_slerp", true); // decision 0076 (exact; on from fellow168)
	GLOBAL_DEF("rendering/fellow/animation/track_shortcuts", true); // decision 0076 (exact; on from fellow168)
	GLOBAL_DEF("rendering/fellow/animation/key_hints", true); // decision 0076 (exact; from fellow170)
	GLOBAL_DEF("rendering/fellow/animation/batched_skin_transforms", true); // decision 0077 (exact; on from fellow170)
	GLOBAL_DEF("rendering/fellow/animation/shared_no_override_pose", true); // decision 0163 (exact)
	GLOBAL_DEF("rendering/fellow/animation/lazy_simulator_poses", true); // decision 0163
	GLOBAL_DEF("rendering/fellow/animation/update_lod", false); // decision 0265 (opt-in: far characters animate less often)
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/animation/update_lod_distance", PROPERTY_HINT_RANGE, "1,1000,0.5,or_greater,suffix:m"), 20.0);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/animation/update_lod_max_interval", PROPERTY_HINT_RANGE, "1,64,1"), 8);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/animation/update_lod_offscreen_interval", PROPERTY_HINT_RANGE, "1,64,1"), 8);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/animation/update_lod_offscreen_margin", PROPERTY_HINT_RANGE, "0,100,0.1,or_greater,suffix:m"), 2.0);
	GLOBAL_DEF("rendering/fellow/physics/distance_face_cull", true); // decision 0085 (exact)
	GLOBAL_DEF("rendering/fellow/physics/distance_face_order", true); // decision 0085 (exact)
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/physics/distance_face_batch", PROPERTY_HINT_RANGE, "1,32,1"), 8);
	GLOBAL_DEF("rendering/fellow/physics/convex_vertex_cache", true); // decision 0086 (exact)
	GLOBAL_DEF("rendering/fellow/physics/parallel_pair_culls", true); // decision 0087 (exact)
	GLOBAL_DEF("rendering/fellow/physics/pair_prefilter", true); // decision 0219 (exact)
	GLOBAL_DEF("rendering/fellow/streaming/texture_swaps_keep_shadows", true); // decision 0222 (exact)
	GLOBAL_DEF("rendering/fellow/streaming/texture_budget_from_used_level", true); // decision 0223 (no change without a budget)
	GLOBAL_DEF("rendering/fellow/frame/transfer_staging_trim", false); // decision 0225 (host memory); off since decision 0233 (a freed block holds the driver up)
	GLOBAL_DEF("rendering/fellow/frame/transfer_tight_staging", true); // decision 0234: compressed uploads' staging their rows of blocks (read at start)
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/frame/transfer_staging_trim_idle_s", PROPERTY_HINT_RANGE, "0,60,0.1"), 5.0);
	GLOBAL_DEF("rendering/fellow/frame/transfer_large_own_submit", true); // decision 0227 (the same frames)
	GLOBAL_DEF("rendering/fellow/physics/jolt_deferred_sensor_contacts", true); // decision 0088
	GLOBAL_DEF("rendering/fellow/physics/parallel_island_solve", true); // decision 0089 (exact)
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/physics/parallel_island_solve_grab", PROPERTY_HINT_RANGE, "1,1024,1"), 16);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/physics/jolt_max_jobs", PROPERTY_HINT_RANGE, "-1,256,1"), -1); // decision 0090 (exact)
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/physics/jolt_bodies_per_job", PROPERTY_HINT_RANGE, "1,100000,1"), 128);
	GLOBAL_DEF("rendering/fellow/physics/island_constraint_lists", true); // decision 0091 (exact)
	GLOBAL_DEF("rendering/fellow/physics/jolt_job_pumps", false); // decision 0092 (exact; REJECT, no gain on the laptop)
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/physics/jolt_pump_spins", PROPERTY_HINT_RANGE, "1,1000000,1"), 2000);
	GLOBAL_DEF("rendering/fellow/physics/motion_query_cache", true); // decision 0093 (exact)
	GLOBAL_DEF("rendering/fellow/physics/distance_face_shape_axes", true); // decision 0096 (exact)
	GLOBAL_DEF("rendering/fellow/physics/distance_face_cull_cache", true); // decision 0097 (exact)
	GLOBAL_DEF("rendering/fellow/physics/ray_prune", true); // decision 0098 (exact)
	GLOBAL_DEF("rendering/fellow/physics/distance_face_sweep_reuse", true); // decision 0100 (exact)
	GLOBAL_DEF("rendering/fellow/physics/fast/jolt_shape_cast", false); // decision 0095 (fast mode: not stock's results)
	GLOBAL_DEF("rendering/fellow/physics/fast/godot_toi", false); // decision 0102 (fast mode: not stock's results)
	GLOBAL_DEF("rendering/fellow/physics/verify", false);
	GLOBAL_DEF("rendering/fellow/postfx/taa_strided_load", false); // decision 0075: REJECT (exact, no gain)
	GLOBAL_DEF("rendering/fellow/postfx/taa_history_pingpong", true);
	// TAA resolve v2: each tile texel's velocity loaded into shared memory with its colour and depth (the closest
	// neighbour's velocity then read from there), and the previous velocity fetched as soon as the reprojection is known
	// (exact; start-up; decision 0044).
	GLOBAL_DEF_RST("rendering/fellow/postfx/taa_shared_velocity", true);
	GLOBAL_DEF("rendering/fellow/postfx/ss_last_frame_direct", true);
	GLOBAL_DEF("rendering/fellow/postfx/taa_direct_output", true);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/postfx/taa_v2_gamma", PROPERTY_HINT_RANGE, "0.5,4,0.01"), 1.25);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/postfx/taa_v2_feedback_min", PROPERTY_HINT_RANGE, "0.5,0.99,0.001"), 0.88);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/postfx/taa_v2_feedback_max", PROPERTY_HINT_RANGE, "0.5,0.99,0.001"), 0.9375);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/postfx/taa_v2_antiflicker", PROPERTY_HINT_RANGE, "0,1,0.01"), 0.0);
	GLOBAL_DEF("rendering/fellow/postfx/taa_v2_velocity_dilation", true);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/postfx/taa_v2_motion_soften", PROPERTY_HINT_RANGE, "0,1,0.01"), 0.35);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/postfx/taa_v2_soften_contrast", PROPERTY_HINT_RANGE, "0.01,2,0.01"), 0.45);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/postfx/taa_v2_stability", PROPERTY_HINT_RANGE, "0,1,0.01"), 1.0); // decision 0331
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/postfx/taa_v2_stability_contrast", PROPERTY_HINT_RANGE, "0,8,0.05"), 1.0);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/postfx/taa_v2_soften_untrusted", PROPERTY_HINT_RANGE, "0,1,0.01"), 1.0); // decision 0331
	GLOBAL_DEF("rendering/fellow/fluid/enabled", true);
	GLOBAL_DEF("rendering/fellow/fluid/gas_rendering", true);
	GLOBAL_DEF("rendering/fellow/fluid/gas_scene_shadows", true);
	GLOBAL_DEF("rendering/fellow/fluid/gas_ambient_bounce", false); // milestone 267
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/fluid/gas_solver", PROPERTY_HINT_ENUM, "Node's,SOR,Multigrid"), 0);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/fluid/gas_mg_tail_cells", PROPERTY_HINT_RANGE, "0,65536,1"), 0);
	// Milestone 61: the multigrid's red-black sweeps before and after the finest level's correction (2: decision 0117's).
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/fluid/gas_mg_fine_sweeps", PROPERTY_HINT_RANGE, "1,4,1"), 2);
	// Milestone 220 (decision 0362): the gas volumes' steps of a physics frame recorded together (the same passes; fewer
	// compute lists for the render thread and the render graph).
	GLOBAL_DEF("rendering/fellow/fluid/gas_batch_steps", true);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/fluid/gas_sparse", PROPERTY_HINT_ENUM, "Node's,Off,On"), 0);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/fluid/gas_sparse_margin", PROPERTY_HINT_RANGE, "0,4,1"), 0);
	GLOBAL_DEF("rendering/fellow/fluid/gas_profile_passes", false);
	// fluid/burn_vertices_cached (decision 0120): a burning mesh's vertices march into the voxels once per frame with
	// steps, in a compute pass writing a texture its materials read by VERTEX_ID, instead of in every pass that draws
	// them (the depth prepass, the opaque pass, each shadow). Off: the march in the material's vertex code, as before.
	// Read when a FellowBurnable3D builds its display (fellow_burnable_3d.cpp).
	GLOBAL_DEF("rendering/fellow/fluid/burn_vertices_cached", true);
	GLOBAL_DEF("rendering/fellow/profiling/pass_timestamps", false);
	GLOBAL_DEF("rendering/fellow/strands/tiled", true); // milestone 288: the strand rasterizer's segments binned into tiles
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/strands/tile_chunk", PROPERTY_HINT_RANGE, "256,65536,256"), 2048); // milestone 289: a dense tile's entries a workgroup takes
	GLOBAL_DEF("rendering/fellow/profiling/list_markers", false);
	GLOBAL_DEF("rendering/fellow/shadows/enabled", true);
	GLOBAL_DEF("rendering/fellow/shadows/directional_cache", true);
	// Milestone 147 (decision 0272): a directional cascade beginning beyond an instance range's end (the terrain's
	// foliage, HLOD's instanced proxies) leaves those instances out.
	GLOBAL_DEF("rendering/fellow/shadows/instance_range_cascades", true);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/shadows/directional_cache_guard_texels", PROPERTY_HINT_RANGE, "16,1024,16"), 256);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/shadows/directional_cache_static_frames", PROPERTY_HINT_RANGE, "1,600,1"), 60);
	// Decision 0125: casters moved only by the wind are cached from this directional cascade on (their far shadows keep
	// the pose of the cache's last build); -1: never.
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/shadows/wind_cached_from_cascade", PROPERTY_HINT_RANGE, "-1,3,1"), 2);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/shadows/directional_cache_lod_travel", PROPERTY_HINT_RANGE, "0,50,0.1,suffix:m"), 0.0);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/shadows/directional_cache_texel_lod", PROPERTY_HINT_RANGE, "0,8,0.05"), 1.0);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/shadows/directional_cache_max_rebuilds_per_frame", PROPERTY_HINT_RANGE, "1,16,1"), 1);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/shadows/directional_cache_min_cost_per_texel", PROPERTY_HINT_RANGE, "0,4,0.005"), 0.125);
	GLOBAL_DEF("rendering/fellow/shadows/positional_cache", true); // decision 0373
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/shadows/positional_cache_camera_travel", PROPERTY_HINT_RANGE, "0,50,0.1,suffix:m"), 4.0);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/shadows/positional_cache_debug_mode", PROPERTY_HINT_ENUM, "Normal,Rebuild Every Draw"), 0);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/shadows/positional_update_budget", PROPERTY_HINT_RANGE, "0,256,1"), 0); // decision 0380
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/shadows/positional_update_max_wait", PROPERTY_HINT_RANGE, "1,120,1"), 8);
	GLOBAL_DEF("rendering/fellow/shadows/skip_backfacing_directional", true);
	GLOBAL_DEF("rendering/fellow/shadows/skip_unblended_cascade", true);
	GLOBAL_DEF("rendering/fellow/shadows/skip_backfacing_positional", true);
	GLOBAL_DEF("rendering/fellow/shadows/pcss_blend_band", false);
	GLOBAL_DEF("rendering/fellow/shadows/pcss_directional_penumbra", false);
	GLOBAL_DEF("rendering/fellow/shadows/directional_max_mip", true);
	GLOBAL_DEF("rendering/fellow/shadows/atlas_simulated_time", true); // decision 0071
	GLOBAL_DEF("rendering/fellow/shadows/pcss_filter_early_out", false);
	GLOBAL_DEF("rendering/fellow/shadows/batched_taps", true);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/debug/batched_taps_kinds", PROPERTY_HINT_FLAGS, "Directional,Positional"), 3);
	GLOBAL_DEF("rendering/fellow/shadows/pcss_quad_search", false);
	GLOBAL_DEF("rendering/fellow/shadows/max_mip_visible_region", false);
	GLOBAL_DEF("rendering/fellow/shadows/positional_max_mip", true);
	GLOBAL_DEF("rendering/fellow/shadows/positional_soft_half_taps_temporal", false); // decision 0450 (measured off, then decided)
	GLOBAL_DEF("rendering/fellow/shadows/positional_receiver_plane", true); // decision 0457 (changes the image: self-shadowing gone)
	GLOBAL_DEF("rendering/fellow/shadows/debug_disable_caster_culling", false);
	// Shadow caster contribution culling (decision 0121): casters whose bounding sphere spans fewer than this many texels
	// of a directional shadow cascade are not drawn into it (0: off).
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/shadows/contribution_cull_texels", PROPERTY_HINT_RANGE, "0,64,0.1"), 0.0);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/shadows/directional_cache_debug_mode", PROPERTY_HINT_ENUM, "Normal,Lattice Only (No Cache),Rebuild Every Frame"), 0);
	GLOBAL_DEF("rendering/fellow/geometry/enabled", true);
	GLOBAL_DEF("rendering/fellow/geometry/mesh_clusters", true);
	GLOBAL_DEF("rendering/fellow/geometry/cluster_blended_surfaces", true);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/geometry/cluster_triangles", PROPERTY_HINT_RANGE, "64,65536,1"), 4096);
	GLOBAL_DEF("rendering/fellow/frame/pipeline_fallback", false); // decision 0059 (rejected, off)
	GLOBAL_DEF("rendering/fellow/frame/depth_pipeline_keys", true); // decision 0069
	GLOBAL_DEF("rendering/fellow/frame/clear_new_textures", true); // decision 0070
	GLOBAL_DEF("rendering/fellow/frame/movie_wait_pipelines", true); // decision 0072
	GLOBAL_DEF("rendering/fellow/frame/stable_scene_bits", true); // decision 0161
	// Recorded pipelines (decision 0171): read once, when the renderer starts.
	GLOBAL_DEF_RST("rendering/fellow/pipelines/record", false);
	GLOBAL_DEF_RST("rendering/fellow/pipelines/replay", true);
	GLOBAL_DEF_RST(PropertyInfo(Variant::STRING, "rendering/fellow/pipelines/path", PROPERTY_HINT_FILE, "*.json"), "res://fellow_pipelines.json");
	// Milestone 61: FellowEngine nodes' compute kernels (water, rain, shallow water) kept as SPIR-V in
	// user://fellow_kernel_cache after their first compilation: glslang runs once per machine and build, not per session.
	GLOBAL_DEF("rendering/fellow/frame/kernel_spirv_cache", true);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/frame/async_ss_split", PROPERTY_HINT_ENUM, "Stock,SSIL On Main Queue,SSIL And SSR On Main Queue,Autotune"), 3); // decision 0060 (3 from fellow147)
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/geometry/cluster_front_to_back", PROPERTY_HINT_RANGE, "0,1048576,1"), 0); // decision 0058 (rejected, off)
	GLOBAL_DEF("rendering/fellow/geometry/cluster_lod", false); // decision 0063 (changes the image; off until measured)
	GLOBAL_DEF("rendering/fellow/geometry/cluster_dag", false); // decision 0379 (changes the image, as LOD does)
	GLOBAL_DEF("rendering/fellow/geometry/cluster_dag_cache", true); // decision 0379
	GLOBAL_DEF("rendering/fellow/geometry/cluster_dag_indirect", true); // decision 0381
	GLOBAL_DEF("rendering/fellow/geometry/cluster_dag_parallel", true); // decision 0384 (RTX laptop: the prepare step halved)
	GLOBAL_DEF("rendering/fellow/shadows/directional_depth_fit", false); // decision 0388
	GLOBAL_DEF("rendering/fellow/shadows/virtual/enabled", false); // decision 0396 (changes the image)
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/shadows/virtual/levels", PROPERTY_HINT_RANGE, "1,16,1"), 12);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/shadows/virtual/texel_size", PROPERTY_HINT_RANGE, "0.0005,0.1,0.0005,suffix:m"), 0.002);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/shadows/virtual/pool_size", PROPERTY_HINT_ENUM, "2048:2048,4096:4096,8192:8192,16384:16384"), 4096);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/shadows/virtual/lod_bias", PROPERTY_HINT_RANGE, "-2,4,0.25"), 0.0);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/shadows/virtual/max_new_pages_per_frame", PROPERTY_HINT_RANGE, "1,4096,1"), 512);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/shadows/virtual/coarse_texel_size", PROPERTY_HINT_RANGE, "0,8,0.01,suffix:m"), 0.5); // milestone 258
	GLOBAL_DEF("rendering/fellow/shadows/virtual/replace_cascades", true); // milestone 258
	GLOBAL_DEF("rendering/fellow/shadows/virtual/soft", true); // milestone 259
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/debug/vsm_soft_variant", PROPERTY_HINT_RANGE, "0,15,1"), 0); // milestone 259's experiments (269: bit 3)
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/shadows/virtual/near_band_ratio", PROPERTY_HINT_RANGE, "0,64,0.5"), 8.0); // milestone 260
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/shadows/virtual/near_band_levels", PROPERTY_HINT_RANGE, "0,8,1"), 5); // milestone 260
	GLOBAL_DEF("rendering/fellow/shadows/virtual/mark_transparent", true); // milestone 262
	GLOBAL_DEF("rendering/fellow/shadows/virtual/unasked_static", true); // milestone 263
	GLOBAL_DEF("rendering/fellow/shadows/virtual/soft_half_taps_temporal", true); // milestone 268
	GLOBAL_DEF("rendering/fellow/shadows/virtual/predict_dynamic", true); // milestone 270
	GLOBAL_DEF("rendering/fellow/shadows/virtual/complete_static_pages", true); // milestone 270
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/shadows/virtual/min_caster_texels", PROPERTY_HINT_RANGE, "0,8,0.05"), 1.0); // milestone 264
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/shadows/virtual/soft_search_distance", PROPERTY_HINT_RANGE, "0,200,0.1,suffix:m"), 20.0); // milestone 259
	GLOBAL_DEF("rendering/fellow/shadows/virtual/local_lights", false); // decision 0459 (changes the image)
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/shadows/virtual/local_pool_size", PROPERTY_HINT_ENUM, "2048:2048,4096:4096,8192:8192"), 4096); // decision 0459
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/shadows/virtual/local_dynamic_region", PROPERTY_HINT_ENUM, "1:1,2:2,4:4,8:8,16:16"), 16); // decision 0463
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/geometry/cluster_min_surface_triangles", PROPERTY_HINT_RANGE, "256,1048576,1"), 32768);
	GLOBAL_DEF("rendering/fellow/lights/enabled", true);
	GLOBAL_DEF("rendering/fellow/lights/cluster_depth_slices", true);
	GLOBAL_DEF("rendering/fellow/lights/zero_attenuation_skip", true);
	GLOBAL_DEF("rendering/fellow/lights/cluster_pack_parallel", true);
	GLOBAL_DEF("rendering/fellow/lights/cluster_pack_elements", true);
	GLOBAL_DEF("rendering/fellow/lights/cluster_instanced_draws", true);
	GLOBAL_DEF("rendering/fellow/lights/sphere_light_specular", true); // decision 0453 (changes the image)
	GLOBAL_DEF("rendering/fellow/lights/sun_disk_specular", false); // decision 0455 (changes the image; measured off, then decided)
	GLOBAL_DEF("rendering/fellow/lights/sphere_light_diffuse", true); // decision 0456 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/lights/compatibility_linear_sum", false); // milestone 395, decision 0552 (changes the image)
	GLOBAL_DEF("rendering/fellow/lights/compatibility_projectors", false); // milestone 399, decision 0556 (changes the image)
	GLOBAL_DEF("rendering/fellow/lights/compatibility_area_textures", false); // milestone 400, decision 0557 (changes the image)
	GLOBAL_DEF("rendering/fellow/lights/compatibility_light_function", false); // milestone 401, decision 0558 (changes the image)
	GLOBAL_DEF("rendering/fellow/lights/compatibility_linear_sum_all", false); // milestone 402, decision 0559 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/lights/compatibility_light_grid", false); // milestone 414, decision 0571 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/shadows/compatibility_spot_bias", false); // milestone 415, decision 0572 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/shadows/compatibility_pixel_normal_bias", false); // milestone 432, decision 0590 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/shadows/compatibility_soft_shadows", false); // milestone 422, decision 0580 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/shadows/compatibility_shadow_filter", false); // milestone 423, decision 0581 (changes the image)
	GLOBAL_DEF("rendering/fellow/lights/projectors_in_fog", true); // decision 0468 (changes the image)
	GLOBAL_DEF("rendering/fellow/lights/projectors_in_gi", true); // decision 0469 (changes the image)
	GLOBAL_DEF("rendering/fellow/decal_atlas/dynamic_textures", true); // decision 0471 (light functions: ViewportTexture projectors)
	GLOBAL_DEF("rendering/fellow/area_light_atlas/dynamic_textures", true); // decision 0472 (a screen's picture lighting the room)
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/debug/cluster_verify", PROPERTY_HINT_ENUM, "Off,Verify,Verify With Negative Control"), 0);
	GLOBAL_DEF("rendering/fellow/debug/cluster_keep_depth_words", false);
	GLOBAL_DEF("rendering/fellow/lights/fields_early", true);
	GLOBAL_DEF("rendering/fellow/lights/tile_cull", true); // under autotune: off until measured faster (decision 0049)
	// Diagnostics: light tile culling keeps every candidate (the opaque colour pass's code path, without its effect).
	GLOBAL_DEF("rendering/fellow/debug/tile_cull_passthrough", false);
	// Diagnostics: light tile culling's pass runs, but the opaque colour pass does not read its masks.
	GLOBAL_DEF("rendering/fellow/debug/tile_cull_pass_only", false);
	// Diagnostics: light tile culling split around the async compute part (0 when async compute runs, 1 always, 2 never).
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/debug/tile_cull_split", PROPERTY_HINT_ENUM, "With Async Compute,Always,Never"), 0);
	// Render graph: a memory barrier for a resource used again, with the same usage, after a graph (command buffer)
	// of the same frame that wrote it (async compute and early submission record a frame as several graphs).
	// (2: also a full barrier at the start of each such command buffer on the main queue: diagnostics.)
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/debug/segment_barriers", PROPERTY_HINT_ENUM, "Off,Resources,Resources And Full"), 1);
	GLOBAL_DEF("rendering/fellow/debug/visibility_barriers", true); // decision 0062
	GLOBAL_DEF("rendering/fellow/frame/graph_merge_usages", true); // decision 0445
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/frame/graph_indirect_barriers", PROPERTY_HINT_ENUM, "Off,Indirect Read,Any Read"), 2); // decision 0446
	GLOBAL_DEF("rendering/fellow/frame/graph_frame_barriers", true); // decision 0448
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/lights/hot_fields_buffer", PROPERTY_HINT_ENUM, "Off,Storage Buffer,Uniform Buffer"), 0);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/lights/prefetch_next", PROPERTY_HINT_ENUM, "Off,Range Test Fields,All Hot Fields,Range Test Fields And Words,All Hot Fields And Words"), 0);
	GLOBAL_DEF("rendering/fellow/postfx/ssao_shared_tile", false);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/postfx/glow_blur", PROPERTY_HINT_ENUM, "Stock,Padded,Tiles 16x16"), 2); // decision 0052
	GLOBAL_DEF("rendering/fellow/postfx/ssr_filter_padded", false); // decision 0052: no gain (m10_f151)
	GLOBAL_DEF("rendering/fellow/postfx/screen_copy_mipmaps_on_demand", true); // decision 0123: exact
	GLOBAL_DEF("rendering/fellow/postfx/depth_copy_nearest_mipmaps", true); // decision 0126
	GLOBAL_DEF("rendering/fellow/postfx/tonemap_specialized", true); // decision 0055 (on from fellow138)
	GLOBAL_DEF("rendering/fellow/postfx/fog_specialized", true); // decision 0056 (on from fellow138)
	// Bits: 1 no decals, 2 no reflection probes, 4 no directional lights, 8 no omni lights, 16 no spot lights, 32 no
	// shadowed omni or spot light (63: all; decision 0057, measuring).
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/shading/absent_features_specialized", PROPERTY_HINT_FLAGS, "Decals,Reflection Probes,Directional Lights,Omni Lights,Spot Lights,Positional Shadows"), 63); // decision 0057 (all six on from fellow142)
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/postfx/fog_light_loop", PROPERTY_HINT_ENUM, "Stock,Subgroup,Subgroup 2x2x16,Stock 2x2x16"), 0); // decision 0053 (rejected, off)
	GLOBAL_DEF("rendering/fellow/postfx/ss_coherent_gather", false);
	GLOBAL_DEF("rendering/fellow/postfx/fast_luminance_reduce", true);
	// SSAO/SSIL interleave: the output image's size as the bound (decision 0067; stock leaves the last column unwritten at
	// widths such as 1920).
	GLOBAL_DEF("rendering/fellow/postfx/ss_interleave_exact_bounds", true);
	// SSAO/SSIL depth mipmaps: one store per texel of the last two levels (decision 0067; stock races).
	GLOBAL_DEF("rendering/fellow/postfx/ss_depth_mips_exact", true);
	GLOBAL_DEF("rendering/fellow/postfx/ssr_resolve_shared", false); // decision 0074 (measuring)
	GLOBAL_DEF("rendering/fellow/postfx/ssao_temporal", false);
	GLOBAL_DEF("rendering/fellow/postfx/ssil_temporal", false);
	// SSAO/SSIL gathers: taps whose texture fetches are issued together (decision 0041; 0 or 1 = stock's loop). Start-up.
	GLOBAL_DEF_RST(PropertyInfo(Variant::INT, "rendering/fellow/postfx/ss_tap_batch", PROPERTY_HINT_RANGE, "0,8,1"), 0);
	GLOBAL_DEF("rendering/fellow/postfx/fog_half_rate", false);
	GLOBAL_DEF("rendering/fellow/postfx/verify_luminance_reduce", false);
	GLOBAL_DEF("rendering/fellow/geometry/occlusion_culling", false);
	GLOBAL_DEF("rendering/fellow/geometry/dithered_fade", false); // decision 0256 (changes fading instances' image; off until measured)
	GLOBAL_DEF("rendering/fellow/geometry/multimesh_culling", true);
	GLOBAL_DEF("rendering/fellow/geometry/multimesh_instance_lod", false);
	GLOBAL_DEF("rendering/fellow/geometry/multimesh_cull_vertex_motion", false);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/geometry/multimesh_cull_min_instances", PROPERTY_HINT_RANGE, "1,65536,1"), 64);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/geometry/multimesh_cull_min_indices", PROPERTY_HINT_RANGE, "0,100000000,1"), 300000);
	GLOBAL_DEF("rendering/fellow/geometry/prepass_simple_first", false);
	// Contribution culling (decision 0121): nodes and MultiMesh instances whose bounding sphere covers fewer than this many
	// pixels of the viewport's width are not drawn by the camera (0: off).
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/geometry/contribution_cull_pixels", PROPERTY_HINT_RANGE, "0,64,0.1,suffix:px"), 0.0);
	// MultiMesh instances below the threshold: culled, or thinned (a share kept and grown so their coverage stays).
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/geometry/contribution_cull_instances", PROPERTY_HINT_ENUM, "Cull,Thin"), 1);
	GLOBAL_DEF("rendering/fellow/debug/occlusion_stats", false);
	GLOBAL_DEF("rendering/fellow/debug/wait_pipelines", false); // milestone 136
	GLOBAL_DEF("rendering/fellow/debug/cloud_shadow_same_frame", false); // milestone 142: decision 0133's single map (diagnostics)
	// Milestone 367 (decision 0524): the Mobile renderer's scene shaders in full precision where the device has half
	// (lavapipe's half-precision variants drop the sun's light in some materials). Start-up.
	GLOBAL_DEF_RST("rendering/fellow/debug/mobile_full_precision", false);
	// Milestone 390 (decision 0547): the Compatibility renderer's texture units limited to a web browser's or a phone's
	// (16: a stage's 16, 32 in all; 0: the driver's), to check on a desktop what such a device draws. Start-up.
	GLOBAL_DEF_RST(PropertyInfo(Variant::INT, "rendering/fellow/debug/gl_texture_units", PROPERTY_HINT_RANGE, "0,64,1"), 0);
	// Decision 0270: a frame's fence not signalled within this many seconds is reported (what its submission waits on,
	// the present thread's and transfer workers' state, the Vulkan driver's record of the queue operations) and then waited
	// for as before (0: no report). The Vulkan driver's record of every queue operation, each semaphore wait matched with
	// its signal as it is submitted: start-up.
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/debug/late_fence_report_s", PROPERTY_HINT_RANGE, "0,60,0.1,suffix:s"), 2.0);
	GLOBAL_DEF_RST("rendering/fellow/debug/sync_log", false);
	// Decision 0270: GPU checkpoints (VK_NV_device_diagnostic_checkpoints) before each command of the frame, read by a late
	// fence's report. Start-up.
	GLOBAL_DEF_RST("rendering/fellow/debug/gpu_checkpoints", false);
	// Decision 0270: the render graph's reordering (stock's RENDER_GRAPH_REORDER) and full barriers between its commands
	// (RENDER_GRAPH_FULL_BARRIERS) as diagnostics.
	GLOBAL_DEF("rendering/fellow/debug/graph_reorder", true);
	GLOBAL_DEF("rendering/fellow/debug/graph_full_barriers", false);
	// Decision 0444: a probe of the render graph's barriers (decision 0436's lost GPU): the barriers the graph emits widened
	// (their stages to all commands, their access to any memory) or barriers where it emits none (an execution or a full
	// memory barrier), only in the graph's first group, in groups holding a command of these types, of a label holding
	// this text. Diagnostics.
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/debug/graph_barrier_probe", PROPERTY_HINT_FLAGS, "Stages Widened,Access Widened,Execution Barrier Where None,Memory Barrier Where None,First Group Only,Source Access Widened,Destination Access Widened,Frames Drawn Only,Frames Not Drawn Only,Indirect Groups Only"), 0);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/debug/graph_barrier_probe_types", PROPERTY_HINT_FLAGS, "BLAS Build:2,TLAS Build:4,Buffer Clear:8,Buffer Copy:16,Buffer Get Data:32,Buffer Update:64,Compute List:128,Raytracing List:256,Draw List:512,Texture Clear Color:1024,Texture Clear Depth Stencil:2048,Texture Copy:4096,Texture Get Data:8192,Texture Resolve:16384,Texture Update:32768,Capture Timestamp:65536,Driver Callback:131072"), 0);
	GLOBAL_DEF("rendering/fellow/debug/graph_barrier_probe_label", "");
	GLOBAL_DEF("rendering/fellow/debug/graph_barrier_probe_levels", "");
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/debug/graph_dump", PROPERTY_HINT_RANGE, "0,16,1"), 0);
	GLOBAL_DEF("rendering/fellow/debug/graph_dump_after_idle", false);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/debug/graph_dump_following", PROPERTY_HINT_RANGE, "0,8,1"), 0);
	GLOBAL_DEF("rendering/fellow/debug/graph_dump_label", "");
	// Milestone 152 (decision 0284): the hot workers' gate open in one frame of every this many and closed in the others,
	// whatever the GPU waits; -1: always closed (0: off, the gate follows the waits). Diagnostics.
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/debug/gate_open_every", PROPERTY_HINT_RANGE, "-1,1024,1,suffix:frames"), 0);
	GLOBAL_DEF("rendering/fellow/debug/hitch_sampler", false); // decision 0231: frame steps over the threshold sampled and reported at exit
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/debug/hitch_sampler_ms", PROPERTY_HINT_RANGE, "1,1000,0.1,suffix:ms"), 33.3);
	FellowHitchSampler::register_debugger(); // decision 0238: the editor's debugger can start it
	GLOBAL_DEF("rendering/fellow/debug/multimesh_stats", false);
	// Diagnostics: experiments on the compiled scene shaders (e.g. their register counts with FELLOW_PIPELINE_STATS), bits
	// read at start-up: 1 FELLOW_EXP_DONT_UNROLL (loops bounded by specialization constants not unrolled), 2
	// FELLOW_EXP_UNROLL (unrolled), 4 directional soft shadow cascades in one loop, 8 shadow filter path shares written as
	// the colour (positional; with 16 directional), 32 shadow pyramid windows one level finer, 64 directional PCSS returns
	// lit at once with its code kept (images change), 128 directional PCSS early-out after the blocker search, 256
	// tap batches of 2 instead of 4 (decision 0040; 512 batches of 6), 1024 the directional PCSS loops unrolled
	// (with shadows/batched_taps off), 2048 a blended pixel's two PCSS cascades with their taps fetched together, 4096 no
	// omni/spot lights and 8192 no decals/reflection probes in the colour pass (code kept; images change), 16384 the
	// quad-shared PCSS search only within a small light-space depth range, 32768 omni/spot lights that cannot reach the
	// pixel dropped from each cluster word first, four at a time, 65536 no light_compute() for omni/spot lights, 131072 no
	// omni/spot shadow lookups (code kept; images change), 262144 with 8 light counts as the colour (with 32: lights within
	// range), 524288 omni/spot lights stop after their range test, 1048576 the positional lights' PCF loops in one batch
	// of 8, 2097152 omni/spot shadow fields read after the range test, 4194304 discard as demote to helper (derivatives
	// of quads with discarded invocations defined: for image tests on lavapipe); milestone 312: 8388608 the local virtual
	// maps' lookup left out, 16777216 its loops kept rolled. 0: none (the shipped shaders).
	GLOBAL_DEF_RST(PropertyInfo(Variant::INT, "rendering/fellow/debug/scene_shader_experiments", PROPERTY_HINT_RANGE, "0,33554431,1"), 0);
	// Diagnostics: the light cluster tile's side in pixels (8, 16, 32 = stock, 64), when the render buffers are set up.
	GLOBAL_DEF_RST(PropertyInfo(Variant::INT, "rendering/fellow/debug/cluster_size", PROPERTY_HINT_ENUM, "8:8,16:16,32:32,64:64"), 32);
	GLOBAL_DEF("rendering/fellow/debug/occlusion_cull_approx", false);
	GLOBAL_DEF("rendering/fellow/postfx/taa_camera_motion_vectors", false);
	GLOBAL_DEF("rendering/fellow/shading/blended_alpha_zero_skip", true);
	GLOBAL_DEF("rendering/fellow/shading/gltf_material_extensions", false); // decision 0390
	GLOBAL_DEF("rendering/fellow/shading/micro_shadows", false); // decision 0414
	GLOBAL_DEF("rendering/fellow/shading/sss_real_size", false); // milestone 448, decision 0606 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/shading/compatibility_default_material", false); // milestone 398, decision 0555 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/shading/compatibility_decals", false); // milestone 403, decision 0560 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/shading/compatibility_sky_radiance", false); // milestone 405, decision 0562 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/shading/compatibility_linear_sky", false); // milestone 417, decision 0574 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/shading/compatibility_hdr_screen", false); // milestone 420, decision 0578 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/shading/compatibility_linear_materials", false); // milestone 421, decision 0579 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/shading/compatibility_background_color", false); // milestone 424, decision 0582 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/shading/compatibility_exact_srgb", false); // milestone 425, decision 0583 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/shading/compatibility_sky_debanding", false); // milestone 427, decision 0585 (changes the image)
	GLOBAL_DEF("rendering/fellow/shading/compatibility_linear_blending", false); // milestone 430, decision 0588 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/shading/compatibility_weather_noise", false); // milestone 433, decision 0591 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/lights/mobile_clusters", false); // milestone 435, decision 0593 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/post/mobile_float_buffers", false); // milestone 436, decision 0594 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/post/mobile_gaussian_mips", false); // milestone 437, decision 0595 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/shading/mobile_dfg", false); // milestone 438, decision 0596 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/post/mobile_glow", false); // milestone 441, decision 0599 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/shading/compatibility_linear_probes", false); // milestone 406, decision 0563 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/shading/compatibility_multiscatter", false); // milestone 407, decision 0564 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/shading/compatibility_probe_ambient", false); // milestone 408, decision 0565 (changes the image)
	GLOBAL_DEF_RST("rendering/fellow/shading/adaptive_vrs", false);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/shading/adaptive_vrs_threshold", PROPERTY_HINT_RANGE, "0,0.1,0.0005"), 0.006);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/shading/adaptive_vrs_max_rate", PROPERTY_HINT_ENUM, "2x2,4x4"), 1);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/shading/adaptive_vrs_refresh", PROPERTY_HINT_RANGE, "0,64,1"), 8);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/shading/adaptive_vrs_max_step", PROPERTY_HINT_RANGE, "0,0.5,0.001"), 0.02);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/shading/adaptive_vrs_motion_px", PROPERTY_HINT_RANGE, "0,64,0.5,suffix:px"), 0.0);
	GLOBAL_DEF("rendering/fellow/shading/adaptive_vrs_gloss_guard", true);
	GLOBAL_DEF("rendering/fellow/shading/adaptive_vrs_autotune", true);
	// Render-thread CPU (decisions 0016-0018): on by default since fellow56 (exact: same lists, instance data, draws and
	// commands as stock; measured in City Lab, its draw-heavy variant and the GPU-bound scenes).
	GLOBAL_DEF("rendering/fellow/cpu/enabled", true);
	GLOBAL_DEF("rendering/fellow/cpu/parallel_list_fill", true);
	GLOBAL_DEF("rendering/fellow/cpu/parallel_instance_data", true);
	GLOBAL_DEF("rendering/fellow/cpu/compact_list_sort", true);
	GLOBAL_DEF("rendering/fellow/cpu/parallel_list_sort", true);
	GLOBAL_DEF("rendering/fellow/cpu/parallel_partition", false);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/cpu/parallel_partition_min", PROPERTY_HINT_RANGE, "1024,1048576,1"), 4096);
	GLOBAL_DEF("rendering/fellow/cpu/parallel_recording", true);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/cpu/recording_segments_per_thread", PROPERTY_HINT_RANGE, "1,8,1"), 1);
	GLOBAL_DEF("rendering/fellow/cpu/parallel_cull", true);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/cpu/cull_ranges_per_thread", PROPERTY_HINT_RANGE, "1,16,1"), 1);
	GLOBAL_DEF("rendering/fellow/cpu/prefetch", false);
	GLOBAL_DEF("rendering/fellow/cpu/batched_shadow_lists", true);
	GLOBAL_DEF("rendering/fellow/cpu/shared_shadow_instance_buffer", true);
	GLOBAL_DEF("rendering/fellow/cpu/shared_pass_instance_buffer", true); // decision 0511: the particle colliders' heightfields and SDFGI's regions go on in the frame's secondary list and its mapping, as the shadow cycles (0507)
	GLOBAL_DEF("rendering/fellow/cpu/compact_shadow_instances", true);
	GLOBAL_DEF("rendering/fellow/cpu/verify", false);
	GLOBAL_DEF("rendering/fellow/cpu/debug_instance_scratch", false);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/cpu/instance_buffer_memory", PROPERTY_HINT_ENUM, "Device (Stock),System Memory,System Memory Cached"), 0);
	GLOBAL_DEF("rendering/fellow/cpu/persistent_instances", true);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/cpu/worker_tasks", PROPERTY_HINT_RANGE, "-1,32,1"), -1); // decision 0073 (-1: automatic, 6 on the benchmark machine; 10 before)
	// 30 us from fellow156 (decision 0065; was 300): with 300 a CPU-bound frame's hot workers spin through the whole frame
	// and presentation stalls for a scheduler quantum (City Lab: 16-45 ms frames).
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/cpu/hot_workers_usec", PROPERTY_HINT_RANGE, "0,5000,1,suffix:us"), 30);
	GLOBAL_DEF("rendering/fellow/cpu/hot_workers_gate", true);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/cpu/hot_workers_wait", PROPERTY_HINT_ENUM, "Pause Loop,UMWAIT C0.1,UMWAIT C0.2"), 0);
	GLOBAL_DEF("rendering/fellow/cpu/hot_workers_yield", false); // decision 0065 (experiment: City Lab +7.9 %, spikes left)
	GLOBAL_DEF("rendering/fellow/cpu/hot_workers_idle_priority", false); // decision 0065
	GLOBAL_DEF("rendering/fellow/frame/early_submit", false);
	GLOBAL_DEF("rendering/fellow/frame/present_thread", true);
	GLOBAL_DEF("rendering/fellow/frame/present_image_semaphores", true); // decision 0442: the present thread's presentation waits on its image's own semaphore (false: on the frame's, which its slot signals again while the presentation may still hold it - diagnostics)
	GLOBAL_DEF("rendering/fellow/frame/parallel_shader_create", true); // decision 0061
	GLOBAL_DEF("rendering/fellow/frame/deferred_compute_pipelines", true); // decision 0624
	GLOBAL_DEF("rendering/fellow/frame/compile_waited_pipelines", true); // decision 0625
	GLOBAL_DEF("rendering/fellow/frame/lazy_shader_variants", true); // decision 0061
	GLOBAL_DEF("rendering/fellow/frame/lazy_shader_variants_fill", true); // decision 0176
	GLOBAL_DEF("rendering/fellow/frame/lazy_shader_compile", true); // decision 0501: on a shader cache miss a variant compiled when first asked for, a shader usable once its first is, not after all of its group
	GLOBAL_DEF("rendering/fellow/frame/lazy_shader_variants_masks", true); // decision 0488: a lazy variant's vertex input mask from its bytecode, the variant made by the pipeline compilation that needs it
	GLOBAL_DEF_RST(PropertyInfo(Variant::INT, "rendering/fellow/frame/dynamic_buffer_reserve_mb", PROPERTY_HINT_RANGE, "0,4096,64,suffix:MiB"), 0); // decision 0490: the dynamic buffers' device memory made at startup (Vulkan), not in the frame that first needs it
	GLOBAL_DEF("rendering/fellow/frame/skip_unpresented_viewports", true); // decision 0495: a frame presenting nothing (the render loop disabled, the windows minimized) draws no viewport
	GLOBAL_DEF("rendering/fellow/frame/skip_uncompiled_stand_in", true); // decision 0626
	GLOBAL_DEF("rendering/fellow/frame/skip_uncompiled_draws", false); // decision 0500: a draw whose ubershader is not compiled yet left out of the frame (it appears when it is), not waited for; the surfaces' ubershaders asked for as a scene loads held and compiled a few at a time, a draw's first
	GLOBAL_DEF("rendering/fellow/frame/submit_thread", true);
	GLOBAL_DEF("rendering/fellow/frame/parallel_replay", true);
	GLOBAL_DEF("rendering/fellow/frame/replay_recorded_segments", true); // decision 0283 (rejected; diagnostics for 0270)
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/frame/replay_max_segments", PROPERTY_HINT_RANGE, "2,64,1"), 12);
	GLOBAL_DEF("rendering/fellow/autotune/enabled", true);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/autotune/block_frames", PROPERTY_HINT_RANGE, "8,120,1"), 16);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/autotune/min_gain_percent", PROPERTY_HINT_RANGE, "0,10,0.1"), 0.5);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/autotune/interval_frames", PROPERTY_HINT_RANGE, "20,100000,1"), 600);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/autotune/max_interval_sec", PROPERTY_HINT_RANGE, "1,600,0.1,suffix:s"), 30.0);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/autotune/max_duty_percent", PROPERTY_HINT_RANGE, "1,100,1"), 20.0);
	GLOBAL_DEF("rendering/fellow/autotune/skip_creation_frames", true); // decision 0064
	GLOBAL_DEF("rendering/fellow/autotune/continue_undecided", true); // decision 0064
	GLOBAL_DEF("rendering/fellow/autotune/prepare_pipelines", true); // decision 0068
	GLOBAL_DEF("rendering/fellow/autotune/prepare_low_priority", true); // decision 0489: the prepared pipelines compiled at low priority (never every worker thread)
	GLOBAL_DEF("rendering/fellow/frame/replay_frame_plan", false);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/frame/replay_plan_min_draws", PROPERTY_HINT_RANGE, "1,4096,1"), 16);
	GLOBAL_DEF_RST("rendering/fellow/frame/separate_present_queue", false);
	// 0 off, 1 on, 2 on NVIDIA GPUs (decision 0015; read when the device is created, so only a value set in project.godot or
	// override.cfg counts, and 2 when there is none).
	// Off by default since milestone 120 (decision 0241): on NVIDIA's Windows driver the main queue waits 13-18 ms at the
	// join about once in two to five minutes, for 1-4 % of GPU time in three of four scenes.
	GLOBAL_DEF_RST(PropertyInfo(Variant::INT, "rendering/fellow/frame/async_compute", PROPERTY_HINT_ENUM, "Off,On,NVIDIA GPUs"), 0);
	// The pipeline cache file is ignored at start-up (and replaced by the next save) when larger than this: stock lets
	// it grow without bound, and at 2 GiB its checksum's length overflows and the save crashes (decision 0050).
	GLOBAL_DEF_RST(PropertyInfo(Variant::INT, "rendering/fellow/frame/pipeline_cache_max_mb", PROPERTY_HINT_RANGE, "64,2000,1,suffix:MiB"), 1024);
	GLOBAL_DEF_RST(PropertyInfo(Variant::INT, "rendering/fellow/frame/pipeline_cache_exclusive", PROPERTY_HINT_ENUM, "Off,On,Intel GPUs"), 2);
	GLOBAL_DEF_RST(PropertyInfo(Variant::INT, "rendering/fellow/frame/async_compute_family", PROPERTY_HINT_ENUM, "Dedicated Compute Family,Main Family,Main Queue (Split Only)"), 0);
	// FSR 3.1 upscaler (milestone 47, decision 0148, renderer_rd/effects/fsr3.h): a viewport in the FSR 2 scaling mode runs
	// AMD's FidelityFX Super Resolution 3.1 upscaler instead of stock's 2.2. Read every frame (a new context, a new history).
	// On by default from milestone 49: on the RTX it costs what FSR 2.2 costs (within 1 %), and it is better in motion.
	GLOBAL_DEF("rendering/fellow/upscaling/fsr3", true);
	// Half precision in the passes that have it (where the GPU supports it; not in the accumulation on NVIDIA).
	GLOBAL_DEF_RST("rendering/fellow/upscaling/fsr3_half_precision", true);
	// The SDK's tunables (ffxFsr3UpscalerSetConstant): 0 velocity factor steadies bright pixels; a larger reactiveness or
	// shading change scale reacts faster; less accumulation added a frame ghosts less where the history is rejected;
	// the accumulation a disoccluded pixel starts from.
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/upscaling/fsr3_velocity_factor", PROPERTY_HINT_RANGE, "0,1,0.01"), 1.0);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/upscaling/fsr3_reactiveness_scale", PROPERTY_HINT_RANGE, "0,10,0.01"), 1.0);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/upscaling/fsr3_shading_change_scale", PROPERTY_HINT_RANGE, "0,10,0.01"), 1.0);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/upscaling/fsr3_accumulation_added_per_frame", PROPERTY_HINT_RANGE, "0,1,0.001"), 1.0 / 3.0);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/upscaling/fsr3_min_disocclusion_accumulation", PROPERTY_HINT_RANGE, "-1,1,0.001"), -1.0 / 3.0);
	// The SDK's debug view over the output (dilated motion vectors, depth, reactive masks, the history).
	GLOBAL_DEF("rendering/fellow/upscaling/fsr3_debug_view", false);

	// Texture streaming (milestone 45, servers/rendering/fellow_texture_streaming.h). Off: textures load whole, as stock.
	GLOBAL_DEF_RST("rendering/fellow/streaming/textures", false);
	// Mips at or below this size (the larger side) are always resident; smaller textures are not streamed.
	GLOBAL_DEF_RST(PropertyInfo(Variant::INT, "rendering/fellow/streaming/texture_resident_size", PROPERTY_HINT_RANGE, "16,4096,1,suffix:px"), 128);
	// The streamed textures' memory (0: no limit); over it every streamed texture is coarsened by the same bias.
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/streaming/texture_budget_mb", PROPERTY_HINT_RANGE, "0,65536,1,suffix:MiB"), 0);
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/streaming/texture_budget_auto", PROPERTY_HINT_RANGE, "0,1,0.01"), 0.0); // decision 0240
	// Added to the estimated level (negative: finer, a margin; positive: coarser). -1: the estimate is the finest level
	// along the UV mapping's largest stretch; a GPU's level, the larger of the screen axes' derivatives, can be half a
	// level finer when that stretch is diagonal on screen, and half a level more where the derivatives' lengths are
	// approximated (Vulkan allows it). At -0.5 lavapipe showed 1-level differences on 0.3 % of one view; at -1 none.
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/streaming/texture_lod_bias", PROPERTY_HINT_RANGE, "-4,4,0.05"), -1.0);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/streaming/texture_instances_per_frame", PROPERTY_HINT_RANGE, "64,1000000,1"), 2048);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/streaming/texture_max_jobs", PROPERTY_HINT_RANGE, "1,64,1"), 4);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/streaming/texture_upload_mb_per_frame", PROPERTY_HINT_RANGE, "1,4096,1,suffix:MiB"), 64);
	// A texture needing fewer mips keeps them this long before they are released (unless over the budget).
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/streaming/texture_release_hold_s", PROPERTY_HINT_RANGE, "0,600,0.1,suffix:s"), 2.0);
	// A streamed texture no instance uses any more keeps its mips this long, then falls back to its resident tail.
	GLOBAL_DEF(PropertyInfo(Variant::FLOAT, "rendering/fellow/streaming/texture_unreferenced_hold_s", PROPERTY_HINT_RANGE, "0,600,0.1,suffix:s"), 5.0);
	// RenderingServer.fellow_get_texture_streaming_info() also lists every streamed texture (path, levels, bytes).
	GLOBAL_DEF("rendering/fellow/streaming/texture_info_details", false);
	// FellowTerrain3D's edits upload the texels they changed (and the mips over them) instead of whole textures.
	GLOBAL_DEF("rendering/fellow/streaming/terrain_region_uploads", true);
	// FellowTerrain3D's virtual texture (milestone 70): the atlas every terrain's pages share (texels along a side: two
	// RGBA8 textures), and the pages baked a frame across the terrains.
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/terrain/virtual_texture_atlas_size", PROPERTY_HINT_RANGE, "544,16320,136,suffix:texels"), 4080);
	GLOBAL_DEF(PropertyInfo(Variant::INT, "rendering/fellow/terrain/virtual_texture_pages_per_frame", PROPERTY_HINT_RANGE, "1,1024,1"), 16);
	// Milestone 71: every FellowTerrain3D drawn from a virtual texture, as if its virtual_texture were on (comparing a project
	// with and without them; read when a terrain enters the tree).
	GLOBAL_DEF("rendering/fellow/terrain/virtual_texture_all", false);
}

// Hot workers' gate (render thread only): exponential averages of the fence wait and the frame interval; the gate
// closes when the waits exceed 10 % of the frame and opens again below 3 % (hysteresis: a frame that just turned
// CPU-bound by going hot does not flip back and forth).
static double fellow_gate_wait_avg = 0.0;
static double fellow_gate_frame_avg = 0.0;
static std::atomic<bool> fellow_gate_open{ true };
// Decision 0284 (render thread only): the gate's recent history for a late fence's report. Bit i of the history: the
// gate open (or cpu/hot_workers_gate off) in the frame reported i frames ago.
static uint64_t fellow_gate_frames = 0;
static uint64_t fellow_gate_history = 0;
static uint64_t fellow_gate_opens = 0;
static uint64_t fellow_gate_last_open = 0; // frames reported when it was last open (0: never)

// Milestone 113 (decision 0222): the streamed texture swap's flags (render thread).
bool &Fellow::texture_stream_swap_active() {
	static thread_local bool active = false;
	return active;
}

bool &Fellow::material_change_is_texture_swap() {
	static thread_local bool swap = false;
	return swap;
}

bool &Fellow::material_change_is_gi_only() {
	static thread_local bool gi_only = false;
	return gi_only;
}

bool Fellow::raytracing_active() {
	// Decided once: the mesh buffers created from then on carry the acceleration structure input usage or not.
	static std::atomic<int> state{ -1 };
	int s = state.load(std::memory_order_acquire);
	if (s >= 0) {
		return s == 1;
	}
	RenderingDevice *rd = RenderingDevice::get_singleton();
	if (rd == nullptr) {
		return false; // not decided before the device exists
	}
	const bool requested = raytracing_requested();
	const bool supported = rd->has_feature(RD::SUPPORTS_RAY_QUERY) && rd->has_feature(RD::SUPPORTS_BUFFER_DEVICE_ADDRESS);
	if (requested && !supported) {
		WARN_PRINT("FellowEngine: rendering/fellow/raytracing/enabled is set, but this device has no ray query support; ray-traced effects are off.");
	}
	s = (requested && supported) ? 1 : 0;
	state.store(s, std::memory_order_release);
	if (s == 1) {
		print_verbose("FellowEngine: ray tracing on (ray queries).");
	}
	return s == 1;
}

static std::atomic<bool> fellow_editor_animate{ true };

void Fellow::set_editor_animate(bool p_animate) {
	fellow_editor_animate.store(p_animate, std::memory_order_relaxed);
}

bool Fellow::is_editor_animate() {
	return fellow_editor_animate.load(std::memory_order_relaxed);
}

void Fellow::request_redraw() {
	RenderingServerDefault::redraw_request();
}

bool Fellow::cpu_hot_workers_gate_open() {
	return fellow_gate_open.load(std::memory_order_relaxed);
}

void Fellow::frame_gpu_wait_report(uint64_t p_wait_usec, uint64_t p_frame_usec) {
	stats().rd_fence_wait_usec.add(p_wait_usec);
	const double a = 1.0 / 16.0;
	fellow_gate_wait_avg += (double(p_wait_usec) - fellow_gate_wait_avg) * a;
	fellow_gate_frame_avg += (double(MIN(p_frame_usec, uint64_t(1000000))) - fellow_gate_frame_avg) * a;
	const bool open = fellow_gate_open.load(std::memory_order_relaxed);
	if (open && fellow_gate_wait_avg > 0.10 * fellow_gate_frame_avg) {
		fellow_gate_open.store(false, std::memory_order_relaxed);
	} else if (!open && fellow_gate_wait_avg < 0.03 * fellow_gate_frame_avg) {
		fellow_gate_open.store(true, std::memory_order_relaxed);
	}
	const int every = GLOBAL_GET_CACHED(int, "rendering/fellow/debug/gate_open_every");
	if (every != 0) {
		fellow_gate_open.store(every > 0 && fellow_gate_frames % uint64_t(every) == 0, std::memory_order_relaxed);
	}
	if (!fellow_gate_open.load(std::memory_order_relaxed)) {
		stats().cpu_hot_gate_closed_frames.increment();
	}
	const bool effective = !GLOBAL_GET_CACHED(bool, "rendering/fellow/cpu/hot_workers_gate") || fellow_gate_open.load(std::memory_order_relaxed);
	if (effective && (fellow_gate_frames == 0 || !(fellow_gate_history & 1))) {
		fellow_gate_opens++;
	}
	fellow_gate_history = (fellow_gate_history << 1) | (effective ? 1 : 0);
	fellow_gate_frames++;
	if (effective) {
		fellow_gate_last_open = fellow_gate_frames;
	}
}

String Fellow::frame_gate_describe() {
	// Oldest first: 'o' open, '.' closed; the last character is the frame begun last.
	const uint32_t shown = uint32_t(MIN(fellow_gate_frames, uint64_t(64)));
	String bits;
	uint32_t open = 0;
	for (int i = int(shown) - 1; i >= 0; i--) {
		const bool o = (fellow_gate_history >> i) & 1;
		open += o ? 1 : 0;
		bits += o ? "o" : ".";
	}
	const int every = GLOBAL_GET_CACHED(int, "rendering/fellow/debug/gate_open_every");
	return vformat("Hot workers' gate (cpu/hot_workers_gate %s%s): open in %d of the last %d frames, oldest first [%s]; opened %d times in %d frames; %s.",
			GLOBAL_GET_CACHED(bool, "rendering/fellow/cpu/hot_workers_gate") ? "on" : "off", every != 0 ? vformat(", debug/gate_open_every %d", every) : String(),
			open, shown, bits, fellow_gate_opens, fellow_gate_frames,
			fellow_gate_last_open == 0 ? String("never open") : (fellow_gate_last_open == fellow_gate_frames ? String("open now") : vformat("last open %d frames ago", fellow_gate_frames - fellow_gate_last_open)));
}

uint64_t Fellow::shadow_atlas_tick_msec() {
	const int fps = Engine::get_singleton()->fellow_get_fixed_fps();
	if (fps > 0 && shadows_enabled() && GLOBAL_GET_CACHED(bool, "rendering/fellow/shadows/atlas_simulated_time") && RSG::rasterizer) {
		return RSG::rasterizer->get_frame_number() * 1000 / uint64_t(fps);
	}
	return OS::get_singleton()->get_ticks_msec();
}

bool Fellow::frame_movie_wait_pipelines() {
	static const bool writing_movie = !Engine::get_singleton()->get_write_movie_path().is_empty();
	// (Milestone 136: debug/wait_pipelines, with FellowEngine off too — a test's pictures, not the game's frame.)
	return (writing_movie && enabled() && GLOBAL_GET_CACHED(bool, "rendering/fellow/frame/movie_wait_pipelines")) || GLOBAL_GET_CACHED(bool, "rendering/fellow/debug/wait_pipelines");
}

bool Fellow::frame_stable_scene_bits() {
	return enabled() && GLOBAL_GET_CACHED(bool, "rendering/fellow/frame/stable_scene_bits");
}

int Fellow::cpu_worker_tasks_auto() {
	static const int tasks = CLAMP(OS::get_singleton()->get_processor_count() / 2 - 2, 1, 6);
	return tasks;
}

Fellow::Stats &Fellow::stats() {
	static Stats s;
	return s;
}

// Decision 0500 (declared where they are counted: pipeline_hash_map_rd.h, render_forward_clustered.cpp).
namespace Fellow {
SafeNumeric<int32_t> pipelines_compiling;
SafeNumeric<int32_t> pipelines_held;
SafeFlag quitting; // decision 0622
SafeNumeric<uint64_t> pipeline_skipped_draws;
SafeNumeric<uint64_t> pipeline_stand_in_draws; // decision 0626
SafeNumeric<uint64_t> pipeline_plain_draws; // decision 0627
} // namespace Fellow

Fellow::PositionalShadowCacheStats &Fellow::positional_shadow_cache_stats() {
	static PositionalShadowCacheStats s;
	return s;
}

Fellow::ClusterDagStats &Fellow::cluster_dag_stats() {
	static ClusterDagStats s;
	return s;
}

FellowMeshopt::BuildMeshletsBound FellowMeshopt::build_meshlets_bound = nullptr;
FellowMeshopt::BuildMeshlets FellowMeshopt::build_meshlets = nullptr;
FellowMeshopt::PartitionClusters FellowMeshopt::partition_clusters = nullptr;
FellowMeshopt::Simplify FellowMeshopt::simplify = nullptr;
FellowMeshopt::SimplifyWithAttributes FellowMeshopt::simplify_with_attributes = nullptr;

Fellow::CostScope::CostScope(SafeNumeric<uint64_t> &p_usec, SafeNumeric<uint64_t> &p_count) :
		usec(p_usec), from(OS::get_singleton()->get_ticks_usec()) {
	p_count.increment();
}

Fellow::CostScope::~CostScope() {
	usec.add(OS::get_singleton()->get_ticks_usec() - from);
}

Dictionary Fellow::get_stats_dictionary() {
	Stats &s = stats();
	Dictionary d;
	d["shadow_cache_cascades_stock"] = s.shadow_cache_cascades_stock.get();
	d["shadow_cache_cascades_fallback"] = s.shadow_cache_cascades_fallback.get();
	d["shadow_cache_cascades_cached"] = s.shadow_cache_cascades_cached.get();
	d["shadow_cache_cascades_rebuilt"] = s.shadow_cache_cascades_rebuilt.get();
	d["shadow_cache_rebuilds_forced"] = s.shadow_cache_rebuilds_forced.get();
	d["shadow_cache_rebuilds_proactive"] = s.shadow_cache_rebuilds_proactive.get();
	d["shadow_cache_rebuilds_promotion"] = s.shadow_cache_rebuilds_promotion.get();
	d["shadow_cache_invalidations"] = s.shadow_cache_invalidations.get();
	d["shadow_cache_dynamic_casters"] = s.shadow_cache_dynamic_casters.get();
	d["shadow_cache_rebuild_casters"] = s.shadow_cache_rebuild_casters.get();
	d["shadow_cache_frames"] = s.shadow_cache_frames.get();
	d["shadow_cache_copies_skipped"] = s.shadow_cache_copies_skipped.get();
	d["shadow_cache_cascades_uneconomic"] = s.shadow_cache_cascades_uneconomic.get();
	d["shadow_cache_cascades_unstable"] = s.shadow_cache_cascades_unstable.get();
	{
		const PositionalShadowCacheStats &ps = positional_shadow_cache_stats(); // decision 0373
		d["shadow_pos_cache_faces_cached"] = ps.faces_cached.get();
		d["shadow_pos_cache_faces_rebuilt"] = ps.faces_rebuilt.get();
		d["shadow_pos_cache_invalidations"] = ps.invalidations.get();
		d["shadow_pos_cache_promotions"] = ps.promotions.get();
		d["shadow_pos_cache_camera_rebuilds"] = ps.camera_rebuilds.get();
		d["shadow_pos_cache_static_casters"] = ps.static_casters.get();
		d["shadow_pos_cache_dynamic_casters"] = ps.dynamic_casters.get();
		d["shadow_pos_budget_drawn"] = ps.budget_drawn.get(); // decision 0380
		d["shadow_pos_budget_deferred"] = ps.budget_deferred.get();
		d["shadow_pos_budget_forced"] = ps.budget_forced.get();
		d["shadow_pos_budget_new_place"] = ps.budget_new_place.get();
	}
	{
		const ClusterDagStats &cs = cluster_dag_stats(); // decision 0379
		d["geometry_cluster_dag_surfaces"] = cs.surfaces.get();
		d["geometry_cluster_dag_build_usec"] = cs.build_usec.get();
		d["geometry_cluster_dag_clusters"] = cs.clusters.get();
		d["geometry_cluster_dag_index_bytes"] = cs.index_bytes.get();
		d["geometry_cluster_dag_walks"] = cs.walks.get();
		d["geometry_cluster_dag_clusters_drawn"] = cs.clusters_drawn.get();
		d["geometry_cluster_dag_triangles_drawn"] = cs.triangles_drawn.get();
		d["geometry_cluster_dag_draws"] = cs.draws.get();
		d["geometry_cluster_dag_indirect_draws"] = cs.indirect_draws.get();
		d["geometry_cluster_dag_run_instances"] = cs.run_instances.get();
		d["geometry_cluster_dag_walk_usec"] = cs.walk_usec.get();
		d["shadows_depth_fit_renders"] = Fellow::depth_fit_stats().fitted_renders.get(); // decision 0388
		d["shadows_depth_fit_near_mm"] = Fellow::depth_fit_stats().last_near_mm.get();
		d["shadows_depth_fit_far_mm"] = Fellow::depth_fit_stats().last_far_mm.get();
		d["sdfgi_follow_changes"] = Fellow::sdfgi_follow_stats().changes.get(); // decision 0397
		d["sdfgi_follow_refreshes"] = Fellow::sdfgi_follow_stats().refreshes.get();
		d["sdfgi_cascades_deferred"] = Fellow::sdfgi_follow_stats().cascades_deferred.get(); // decision 0485
		d["shadows_virtual_resident_pages"] = Fellow::vsm_stats().resident.get(); // decision 0396
		d["shadows_virtual_drawn_pages"] = Fellow::vsm_stats().drawn.get();
		d["shadows_virtual_passes"] = Fellow::vsm_stats().passes.get();
		d["shadows_virtual_requested_pages"] = Fellow::vsm_stats().requested.get();
		d["shadows_virtual_update_usec"] = Fellow::vsm_stats().update_usec.get();
		d["shadows_virtual_coarse_pages"] = Fellow::vsm_stats().coarse.get(); // milestone 258
		d["shadows_virtual_cascades_skipped"] = Fellow::vsm_stats().cascades_skipped.get();
		d["shadows_virtual_band_pages"] = Fellow::vsm_stats().band.get(); // milestone 260
		d["shadows_virtual_scan_usec"] = Fellow::vsm_stats().scan_usec.get(); // milestone 263
		d["shadows_virtual_movers"] = Fellow::vsm_stats().movers.get();
		d["shadows_virtual_movers_gone"] = Fellow::vsm_stats().movers_gone.get();
		d["shadows_virtual_static_events"] = Fellow::vsm_stats().static_events.get();
		d["shadows_virtual_drawn_new"] = Fellow::vsm_stats().drawn_new.get();
		d["shadows_virtual_drawn_static"] = Fellow::vsm_stats().drawn_static.get();
		d["shadows_virtual_drawn_static_fine"] = Fellow::vsm_stats().drawn_static_fine.get();
		d["shadows_virtual_drawn_static_mid"] = Fellow::vsm_stats().drawn_static_mid.get();
		d["shadows_virtual_drawn_static_coarse"] = Fellow::vsm_stats().drawn_static_coarse.get();
		d["shadows_virtual_drawn_dyn_fine"] = Fellow::vsm_stats().drawn_dyn_fine.get();
		d["shadows_virtual_drawn_dyn_mid"] = Fellow::vsm_stats().drawn_dyn_mid.get();
		d["shadows_virtual_drawn_dyn_coarse"] = Fellow::vsm_stats().drawn_dyn_coarse.get();
		d["shadows_virtual_static_draws"] = Fellow::vsm_stats().static_draws.get();
		d["shadows_virtual_dynamic_draws"] = Fellow::vsm_stats().dynamic_draws.get();
		d["shadows_virtual_dynamic_draws_fine"] = Fellow::vsm_stats().dynamic_draws_fine.get();
		d["shadows_virtual_static_draws_coarse"] = Fellow::vsm_stats().static_draws_coarse.get();
		d["shadows_virtual_instances"] = Fellow::vsm_stats().instances.get();
		d["shadows_virtual_candidates"] = Fellow::vsm_stats().candidates.get();
		d["shadows_virtual_predicted_casters"] = Fellow::vsm_stats().predicted_casters.get(); // milestone 270
		d["shadows_virtual_predicted_pages"] = Fellow::vsm_stats().predicted_pages.get();
		d["shadows_virtual_local_maps"] = Fellow::vsm_local_stats().maps.get(); // decision 0459
		d["shadows_virtual_local_resident_pages"] = Fellow::vsm_local_stats().resident.get();
		d["shadows_virtual_local_drawn_pages"] = Fellow::vsm_local_stats().drawn.get();
		d["shadows_virtual_local_passes"] = Fellow::vsm_local_stats().passes.get();
		d["shadows_virtual_local_requested_pages"] = Fellow::vsm_local_stats().requested.get();
		d["shadows_virtual_local_draws"] = Fellow::vsm_local_stats().draws.get();
		d["shadows_virtual_local_update_usec"] = Fellow::vsm_local_stats().update_usec.get();
		d["shadows_virtual_local_drawn_static"] = Fellow::vsm_local_stats().drawn_static.get(); // decision 0463
		d["shadows_virtual_local_remade"] = Fellow::vsm_local_stats().remade.get();
		d["shadows_virtual_local_static_draws"] = Fellow::vsm_local_stats().static_draws.get();
		d["shadows_virtual_local_dynamic_draws"] = Fellow::vsm_local_stats().dynamic_draws.get();
		d["shadows_virtual_local_movers"] = Fellow::vsm_local_stats().movers.get();
		d["geometry_cluster_dag_prepare_usec"] = cs.prepare_usec.get(); // decision 0384
		d["geometry_cluster_dag_parallel_walks"] = cs.parallel_walks.get();
		d["geometry_cluster_dag_cache_hits"] = cs.cache_hits.get();
		d["geometry_cluster_dag_cache_writes"] = cs.cache_writes.get();
	}
	d["geometry_cluster_surfaces"] = s.geometry_cluster_surfaces.get();
	d["geometry_cluster_surfaces_active"] = s.geometry_cluster_surfaces_active.get();
	d["physics_ticks"] = s.physics_ticks.get();
	d["physics_sync_usec"] = s.physics_sync_usec.get();
	d["physics_process_usec"] = s.physics_process_usec.get();
	d["physics_step_usec"] = s.physics_step_usec.get();
	d["physics_end_usec"] = s.physics_end_usec.get();
	d["main_frames"] = s.main_frames.get();
	d["main_process_usec"] = s.main_process_usec.get();
	d["main_draw_usec"] = s.main_draw_usec.get();
	d["main_sync_usec"] = s.main_sync_usec.get();
	d["rs_queue_flush_usec"] = s.rs_queue_flush_usec.get();
	d["rs_queue_flush_commands"] = s.rs_queue_flush_commands.get();
	d["draw_begin_frame_usec"] = s.draw_begin_frame_usec.get();
	d["draw_setup_usec"] = s.draw_setup_usec.get();
	d["material_uniform_sets_created"] = s.material_uniform_sets_created.get(); // decision 0269
	d["sync_log_anomalies"] = s.sync_log_anomalies.get(); // decision 0270
	d["late_fences"] = s.late_fences.get(); // decision 0270
	d["shadow_range_skips"] = s.shadow_range_skips.get(); // milestone 147
	d["draw_particles_probes_usec"] = s.draw_particles_probes_usec.get();
	d["draw_viewports_usec"] = s.draw_viewports_usec.get();
	d["draw_end_frame_usec"] = s.draw_end_frame_usec.get();
	d["draw_post_usec"] = s.draw_post_usec.get();
	d["pipeline_cache_bytes"] = s.pipeline_cache_bytes.get();
	{
		static const char *godot_phases[6] = { "integrate_forces", "broadphase", "islands", "setup", "solve", "integrate_velocities" };
		for (int i = 0; i < 6; i++) {
			d[String("physics_godot_") + godot_phases[i] + "_usec"] = s.physics_godot_usec[i].get();
		}
		static const char *bp_phases[3] = { "bp_optimize", "bp_cull", "bp_pairs" };
		for (int i = 0; i < 3; i++) {
			d[String("physics_godot_") + bp_phases[i] + "_usec"] = s.physics_godot_bp_usec[i].get();
		}
		static const char *jolt_phases[3] = { "pre_step", "update", "post_step" };
		for (int i = 0; i < 3; i++) {
			d[String("physics_jolt_") + jolt_phases[i] + "_usec"] = s.physics_jolt_usec[i].get();
		}
	}
	if (RenderingDevice *rd = RenderingDevice::get_singleton()) {
		// Video memory as the driver counts it (every heap) split: the device's own heaps, and of the host's the transfer
		// workers' staging buffers (kept at the largest upload's power of two, milestone 113).
		uint32_t workers = 0;
		d["memory_device_local_bytes"] = rd->fellow_device_local_memory_used();
		d["memory_total_bytes"] = rd->get_memory_usage(RenderingDevice::MEMORY_TOTAL);
		d["transfer_staging_bytes"] = rd->fellow_transfer_staging_bytes(&workers);
		d["transfer_workers"] = workers;
		// Decision 0240: the operating system's budget for the device's own heaps and the process's usage of them.
		uint64_t budget = 0;
		uint64_t usage = 0;
		d["memory_budget_from_driver"] = rd->fellow_memory_budget(budget, usage);
		d["memory_budget_bytes"] = budget;
		d["memory_budget_usage_bytes"] = usage;
	}
	d["transfer_staging_grows"] = s.transfer_staging_grows.get();
	d["transfer_staging_trims"] = s.transfer_staging_trims.get();
	d["transfer_submit_waits"] = s.transfer_submit_waits.get();
	d["transfer_submit_wait_usec"] = s.transfer_submit_wait_usec.get();
	d["transfer_submit_skips"] = s.transfer_submit_skips.get();
	d["transfer_own_submits"] = s.transfer_own_submits.get();
	d["transfer_render_acquires"] = s.transfer_render_acquires.get();
	d["transfer_render_acquire_usec"] = s.transfer_render_acquire_usec.get();
	d["transfer_render_acquire_slow"] = s.transfer_render_acquire_slow.get();
	d["transfer_frame_large_submits"] = s.transfer_frame_large_submits.get();
	d["transfer_frame_large_bytes"] = s.transfer_frame_large_bytes.get();
	d["hitches"] = FellowHitchSampler::get_hitch_count(); // decision 0231
	d["hitch_samples"] = FellowHitchSampler::get_sample_count();
	d["gpu_hitches"] = FellowHitchSampler::get_gpu_hitch_count(); // decision 0237
	// Milestone 117: the driver's device memory allocations and frees (Vulkan's vkAllocateMemory(), vkFreeMemory()).
	d["memory_allocations"] = FellowMemoryCounters::allocations.get();
	d["memory_allocation_bytes"] = FellowMemoryCounters::allocation_bytes.get();
	d["memory_allocation_usec"] = FellowMemoryCounters::allocation_usec.get();
	d["memory_allocation_max_usec"] = FellowMemoryCounters::allocation_max_usec.get();
	d["memory_frees"] = FellowMemoryCounters::frees.get();
	d["memory_free_bytes"] = FellowMemoryCounters::free_bytes.get();
	d["memory_free_usec"] = FellowMemoryCounters::free_usec.get();
	d["physics_godot_pairs_made"] = s.physics_godot_pairs_made.get();
	d["physics_godot_pairs_freed"] = s.physics_godot_pairs_freed.get();
	d["physics_motion_cache_calls"] = s.physics_motion_cache_calls.get();
	d["physics_motion_cache_hits"] = s.physics_motion_cache_hits.get();
	d["physics_verify_faces"] = s.physics_verify_faces.get();
	d["physics_verify_mismatches"] = s.physics_verify_mismatches.get();
	d["raytracing_instances"] = s.raytracing_instances.get();
	d["raytracing_multimesh_instances"] = s.raytracing_multimesh_instances.get();
	d["raytracing_blas_builds"] = s.raytracing_blas_builds.get();
	d["raytracing_albedo_textures"] = s.raytracing_albedo_textures.get();
	d["raytracing_build_usec"] = s.raytracing_build_usec.get();
	d["raytracing_tlas_usec"] = s.raytracing_tlas_usec.get();
	d["geometry_cluster_surfaces_dropped"] = s.geometry_cluster_surfaces_dropped.get();
	d["geometry_cluster_blended_after_activation"] = s.geometry_cluster_blended_after_activation.get();
	d["geometry_cluster_build_usec"] = s.geometry_cluster_build_usec.get();
	d["geometry_cluster_draws"] = s.geometry_cluster_draws.get();
	d["pipeline_fallback_draws"] = s.pipeline_fallback_draws.get();
	d["pipeline_ubershader_draws"] = s.pipeline_ubershader_draws.get();
	d["pipeline_skipped_draws"] = Fellow::pipeline_skipped_draws.get(); // decision 0500
	d["pipeline_stand_in_draws"] = Fellow::pipeline_stand_in_draws.get(); // decision 0626
	d["pipeline_plain_draws"] = Fellow::pipeline_plain_draws.get(); // decision 0627
	d["pipelines_compiling"] = Fellow::pipelines_compiling.get(); // decision 0500: queued or running now
	d["pipelines_held"] = Fellow::pipelines_held.get(); // decision 0500: held to be submitted a few at a time
	d["pipelines_recorded"] = s.pipelines_recorded.get();
	d["pipelines_replayed"] = s.pipelines_replayed.get();
	d["cost_shader_start_usec"] = s.cost_shader_start_usec.get();
	d["cost_shader_starts"] = s.cost_shader_starts.get();
	d["cost_shader_wait_usec"] = s.cost_shader_wait_usec.get();
	d["cost_shader_waits"] = s.cost_shader_waits.get();
	d["cost_shader_variant_usec"] = s.cost_shader_variant_usec.get();
	d["cost_shader_variants"] = s.cost_shader_variants.get();
	d["cost_shader_cache_loads"] = s.cost_shader_cache_loads.get();
	d["cost_shader_lazy_creates"] = s.cost_shader_lazy_creates.get();
	d["cost_shader_lazy_masks"] = s.cost_shader_lazy_masks.get(); // decision 0488
	d["cost_shader_background_creates"] = s.cost_shader_background_creates.get();
	d["cost_shader_create_usec"] = s.cost_shader_create_usec.get();
	d["cost_shader_creates"] = s.cost_shader_creates.get();
	d["cost_pipeline_sync_usec"] = s.cost_pipeline_sync_usec.get();
	d["cost_pipelines_sync"] = s.cost_pipelines_sync.get();
	d["cost_pipeline_async_usec"] = s.cost_pipeline_async_usec.get();
	d["cost_pipelines_async"] = s.cost_pipelines_async.get();
	d["cost_pipeline_wait_usec"] = s.cost_pipeline_wait_usec.get();
	d["cost_pipeline_waits"] = s.cost_pipeline_waits.get();
	d["cost_readback_usec"] = s.cost_readback_usec.get();
	d["cost_readbacks"] = s.cost_readbacks.get();
	d["cost_glsl_compile_usec"] = s.cost_glsl_compile_usec.get();
	d["cost_glsl_compiles"] = s.cost_glsl_compiles.get();
	d["cost_glsl_cached_usec"] = s.cost_glsl_cached_usec.get();
	d["cost_glsl_cached"] = s.cost_glsl_cached.get();
	d["cost_texture_create_usec"] = s.cost_texture_create_usec.get();
	d["cost_texture_creates"] = s.cost_texture_creates.get();
	d["cost_buffer_init_usec"] = s.cost_buffer_init_usec.get();
	d["cost_buffer_inits"] = s.cost_buffer_inits.get();
	d["cost_buffer_init_bytes"] = s.cost_buffer_init_bytes.get();
	d["cost_mesh_surface_usec"] = s.cost_mesh_surface_usec.get();
	d["cost_mesh_surfaces"] = s.cost_mesh_surfaces.get();
	d["cost_multimesh_buffer_usec"] = s.cost_multimesh_buffer_usec.get();
	d["cost_multimesh_buffers"] = s.cost_multimesh_buffers.get();
	d["terrain_vt_pages_baked"] = s.terrain_vt_pages_baked.get();
	d["terrain_vt_dispatch_usec"] = s.terrain_vt_dispatch_usec.get();
	d["terrain_vt_update_usec"] = s.terrain_vt_update_usec.get();
	d["terrain_vt_setup_usec"] = s.terrain_vt_setup_usec.get();
	d["geometry_cluster_triangles_drawn"] = s.geometry_cluster_triangles_drawn.get();
	d["geometry_cluster_triangles_culled"] = s.geometry_cluster_triangles_culled.get();
	d["geometry_cluster_lod_coarser_ranges"] = s.geometry_cluster_lod_coarser_ranges.get();
	d["geometry_cluster_lod_reused"] = s.geometry_cluster_lod_reused.get();
	d["frame_early_submits"] = s.frame_early_submits.get();
	d["frame_async_uses"] = s.frame_async_uses.get();
	d["frame_async_conflicts"] = s.frame_async_conflicts.get();
	d["frame_async_transfers"] = s.frame_async_transfers.get();
	d["postfx_coherent_gathers"] = s.postfx_coherent_gathers.get();
	d["postfx_last_frame_direct"] = s.postfx_last_frame_direct.get();
	d["lights_tile_cull_frames"] = s.lights_tile_cull_frames.get();
	d["lights_tile_cull_split_frames"] = s.lights_tile_cull_split_frames.get();
	d["lights_cluster_draws"] = s.lights_cluster_draws.get();
	d["lights_cluster_elements"] = s.lights_cluster_elements.get();
	d["lights_cluster_verify_words"] = s.lights_cluster_verify_words.get();
	d["lights_cluster_verify_mismatches"] = s.lights_cluster_verify_mismatches.get();
	d["postfx_luminance_verify_texels"] = s.postfx_luminance_verify_texels.get();
	d["postfx_luminance_verify_mismatches"] = s.postfx_luminance_verify_mismatches.get();
	d["postfx_ssao_temporal_frames"] = s.postfx_ssao_temporal_frames.get();
	d["postfx_ssil_temporal_frames"] = s.postfx_ssil_temporal_frames.get();
	d["postfx_taa_direct_frames"] = s.postfx_taa_direct_frames.get();
	d["occlusion_tested"] = s.occlusion_tested.get();
	d["occlusion_weight"] = s.occlusion_weight.get();
	d["occlusion_hidden"] = s.occlusion_hidden.get();
	d["occlusion_hidden_weight"] = s.occlusion_hidden_weight.get();
	d["occlusion_culled"] = s.occlusion_culled.get();
	d["occlusion_cull_passes"] = s.occlusion_cull_passes.get();
	d["occlusion_cull_runs"] = s.occlusion_cull_runs.get();
	d["occlusion_cull_elements"] = s.occlusion_cull_elements.get();
	d["occlusion_cull_hidden"] = s.occlusion_cull_hidden.get();
	d["occlusion_cull_indices"] = s.occlusion_cull_indices.get();
	d["occlusion_cull_hidden_indices"] = s.occlusion_cull_hidden_indices.get();
	d["occlusion_cull_indirect_draws"] = s.occlusion_cull_indirect_draws.get();
	d["occlusion_cull_slot_uploads"] = s.occlusion_cull_slot_uploads.get();
	d["geometry_multimesh_cull_passes"] = s.geometry_multimesh_cull_passes.get();
	d["geometry_multimesh_cull_jobs"] = s.geometry_multimesh_cull_jobs.get();
	d["geometry_multimesh_cull_draws"] = s.geometry_multimesh_cull_draws.get();
	d["geometry_multimesh_instances_tested"] = s.geometry_multimesh_instances_tested.get();
	d["geometry_multimesh_instances_visible"] = s.geometry_multimesh_instances_visible.get();
	d["geometry_multimesh_instances_coarse"] = s.geometry_multimesh_instances_coarse.get();
	d["geometry_multimesh_instances_small"] = s.geometry_multimesh_instances_small.get();
	d["geometry_contribution_culled"] = s.geometry_contribution_culled.get();
	d["shadow_contribution_culled"] = s.shadow_contribution_culled.get();
	d["geometry_multimesh_jobs_inside"] = s.geometry_multimesh_jobs_inside.get();
	d["geometry_mobile_range_draws"] = s.geometry_mobile_range_draws.get();
	d["geometry_mobile_range_skips"] = s.geometry_mobile_range_skips.get();
	d["geometry_multimesh_sets_small"] = s.geometry_multimesh_sets_small.get();
	d["geometry_multimesh_pool_copies"] = s.geometry_multimesh_pool_copies.get();
	d["geometry_multimesh_pool_grows"] = s.geometry_multimesh_pool_grows.get();
	d["vrs_frames"] = s.vrs_frames.get();
	d["vrs_tiles"] = s.vrs_tiles.get();
	d["vrs_tiles_coarse"] = s.vrs_tiles_coarse.get();
	d["vrs_pixels"] = s.vrs_pixels.get();
	d["vrs_fragments"] = s.vrs_fragments.get();
	d["cpu_persistent_elements"] = s.cpu_persistent_elements.get();
	d["cpu_persistent_uploads"] = s.cpu_persistent_uploads.get();
	d["cpu_persistent_maps"] = s.cpu_persistent_maps.get();
	d["cpu_persistent_catchup"] = s.cpu_persistent_catchup.get();
	d["shadow_pyramid_builds"] = s.shadow_pyramid_builds.get();
	d["shadow_pyramid_texels"] = s.shadow_pyramid_texels.get();
	d["shadow_pyramid_texels_needed"] = s.shadow_pyramid_texels_needed.get();
	d["cpu_shadow_batches"] = s.cpu_shadow_batches.get();
	d["cpu_shadow_batch_passes"] = s.cpu_shadow_batch_passes.get();
	d["cpu_shadow_batch_fallbacks"] = s.cpu_shadow_batch_fallbacks.get();
	d["cpu_shadow_cycles_appended"] = s.cpu_shadow_cycles_appended.get();
	d["cpu_passes_appended"] = s.cpu_passes_appended.get(); // decision 0511
	d["cpu_verify_checks"] = s.cpu_verify_checks.get();
	d["cpu_verify_mismatches"] = s.cpu_verify_mismatches.get();
	d["cpu_loops"] = s.cpu_loops.get();
	d["cpu_loop_chunks"] = s.cpu_loop_chunks.get();
	d["cpu_helper_chunks"] = s.cpu_helper_chunks.get();
	d["rd_frames"] = s.rd_frames.get();
	d["rd_graph_end_usec"] = s.rd_graph_end_usec.get();
	d["rd_execute_usec"] = s.rd_execute_usec.get();
	d["rd_fence_wait_usec"] = s.rd_fence_wait_usec.get();
	d["rd_vk_submit_usec"] = s.rd_vk_submit_usec.get();
	d["rd_free_pending_usec"] = s.rd_free_pending_usec.get();
	d["rd_free_pendings"] = s.rd_free_pendings.get();
	d["rd_vk_present_usec"] = s.rd_vk_present_usec.get();
	d["rd_vk_presents"] = s.rd_vk_presents.get();
	d["rd_vk_present_relays"] = s.rd_vk_present_relays.get();
	d["frame_present_thread_uses"] = s.frame_present_thread_uses.get();
	d["frame_present_thread_wait_usec"] = s.frame_present_thread_wait_usec.get();
	d["frame_replay_lists"] = s.frame_replay_lists.get();
	d["frame_replay_segments"] = s.frame_replay_segments.get();
	d["rd_graph_commands"] = s.rd_graph_commands.get();
	d["rd_graph_sort_nsec"] = s.rd_graph_sort_nsec.get();
	d["rd_graph_barriers_nsec"] = s.rd_graph_barriers_nsec.get();
	d["rd_graph_segment_hazards"] = s.rd_graph_segment_hazards.get();
	d["rd_graph_visibility_barriers"] = s.rd_graph_visibility_barriers.get();
	d["rd_graph_usage_conflicts"] = s.rd_graph_usage_conflicts.get();
	d["rd_graph_indirect_barriers"] = s.rd_graph_indirect_barriers.get();
	d["rd_graph_frame_barriers"] = s.rd_graph_frame_barriers.get();
	d["rd_segment_full_barriers"] = s.rd_segment_full_barriers.get();
	d["rd_graph_draw_nsec"] = s.rd_graph_draw_nsec.get();
	d["rd_graph_draw_lists"] = s.rd_graph_draw_lists.get();
	d["rd_graph_draw_bytes"] = s.rd_graph_draw_bytes.get();
	d["cpu_hot_gate_closed_frames"] = s.cpu_hot_gate_closed_frames.get();
	d["frame_submit_jobs"] = s.frame_submit_jobs.get();
	d["rd_async_end_usec"] = s.rd_async_end_usec.get();
	d["rd_async_submit_usec"] = s.rd_async_submit_usec.get();
	d["cpu_record_lists"] = s.cpu_record_lists.get();
	d["cpu_record_segments"] = s.cpu_record_segments.get();
	d["cpu_record_fallbacks"] = s.cpu_record_fallbacks.get();
	d["frame_replay_recorded_lists"] = s.frame_replay_recorded_lists.get();
	d["frame_plan_lists"] = s.frame_plan_lists.get();
	d["frame_plan_segments"] = s.frame_plan_segments.get();
	d["frame_plan_wait_nsec"] = s.frame_plan_wait_nsec.get();
	d["autotune_evals"] = s.autotune_evals.get();
	d["autotune_flips"] = s.autotune_flips.get();
	d["autotune_early"] = s.autotune_early.get();
	d["autotune_rechecks"] = s.autotune_rechecks.get();
	d["autotune_off_frames"] = s.autotune_off_frames.get();
	d["autotune_tainted_frames"] = s.autotune_tainted_frames.get();
	d["autotune_prepare_frames"] = s.autotune_prepare_frames.get();
	d["autotune_prepare_requests"] = s.autotune_prepare_requests.get();
	d["autotune_prepare_timeouts"] = s.autotune_prepare_timeouts.get();
	d["frame_textures_cleared"] = s.frame_textures_cleared.get();
	d["frame_textures_cleared_bytes"] = s.frame_textures_cleared_bytes.get();
	d["cpu_hot_waits"] = s.cpu_hot_waits.get();
	d["cpu_hot_yields"] = s.cpu_hot_yields.get();
	d["cpu_hot_lowered"] = s.cpu_hot_lowered.get();
	d["cpu_waitpkg"] = fellow_waitpkg_supported() ? 1 : 0;
	return d;
}
