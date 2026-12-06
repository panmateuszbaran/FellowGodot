extends Node
## FellowBench entry point. Behaviour is driven by user CLI args (after "--"):
##   --scene=<pbr|sponza|bistro_exterior|bistro_interior|fluid|stress|lights|blend>
##   --mode=<perf|capture|temporal|reference|list|geodump>
##   --out=<dir>              output directory (created if needed)
##   --tag=<label>            free label stored in results (e.g. stock, fellow)
##   --run=<n>                run index (stored in results)
##   --warmup=<s>             perf warmup seconds (default 10; at least one full flythrough pass)
##   --measure=<s>            perf measurement seconds (default 30; whole flythrough passes only)
##   --percam=<frames>        perf: additionally measure each fixed camera statically for N frames (0 = off)
##   --preset=<name>          graphics preset (bench/presets.gd), default "high"
##   --set=<k=v,...>          explicit preset overrides (exported to results)
##   --fellow=<k=v,...>       FellowEngine toggles under rendering/fellow/* (no-op on stock)
##   --render_size=<WxH>      render at that size whatever the window's (stretched into it): 4K on a smaller screen
##   --cameras=<a,b>          restrict capture/reference to these fixed cameras
##   --seqs=<a,b>             restrict temporal sequences
##   --settle=<frames>        frames rendered before a still capture (default 96, fills TAA history)
##   --debug_draw=<n>         capture: the viewport's debug draw (16 SDFGI's voxel light, 17 its probes; milestone 331)
##   --pipeline_settle=<n>    temporal: before each sequence, render its first pose until n consecutive frames compile
##                            no pipeline (default 0: off; at most 20 s). The ubershader draws while a specialized
##                            pipeline compiles, so a sequence started earlier can depend on the compile threads' timing.
##   --temporal_warm=1        temporal: run each sequence once (pre-roll and frames, nothing saved) before the captured
##                            run, so that the pipelines its frames need (new lights or materials coming into view) are
##                            compiled before it, not while it is drawn with the ubershader
##   --hdr=1                  capture: also write linear pre-tonemap EXR (linear tonemapper, no glow, HDR 2D)
##   --sky=atmosphere         the scene's sky from FellowEngine's atmosphere tables (bench/fellow_atmosphere_sky.gdshader)
##   --sun_elevation=<deg>    the scene's sun at this elevation (its azimuth kept); --sun_azimuth=<deg>, --sun_energy=<x>,
##                            --sun_color=r,g,b (showcase captures)
##   --add_camera=<n>@p@t[@fov[@time]]  extra fixed cameras (positions x,y,z; ';' separates several; time: the scene's
##                            time at the capture, s)
##   --add_seq=<n>@frames@start@p0@t0@p1@t1[@fov]  an extra temporal sequence (';' separates several; --seq_every=<k>:
##                            save every k-th frame)
##   --weather_wind=<m/s>     a FellowWind3D (--weather_wind_dir=<deg>, --weather_gustiness=<0-1>); --weather_rain=<0-1>
##                            a FellowRain3D (--weather_puddles); --weather_snow=<0-1> snowing (--weather_snow_cover=<0-1>,
##                            --weather_snow_flakes=<n>, --weather_snow_area=<m>, --weather_snow_sparkle=<0-1>)
##   --weather_snow_footprints=<x,z;x,z;..[|..]>  footprints along polylines in the snow (decision 0130);
##                            --weather_snow_ruts=<x,z;x,z;..[|..]> a cart's wheel ruts (to the ground)
##   --weather_lightning=<n/min>  a FellowLightning3D (--weather_lightning_flash=<k>: captures strike k frames before each
##                            save, in view; --weather_lightning_frames=<f,..>: sequences strike at these frames)
##   --weather=<clear|cloudy|overcast|rain|storm|snow|blizzard>  a FellowWeather3D (decision 0132) in that weather, the
##                            ground settled to it; it drives the --weather_* nodes above and creates those it lacks.
##                            --weather_cycle=<w>@<frame>[@<s>];..  temporal sequences turn to weather w at that frame,
##                            over s seconds (3); --weather_ground_speed=<k> (1), --weather_fog_color=r,g,b,
##                            --weather_controls=<flags> (255), --weather_times=<wet,dry,snow,melt> (s),
##                            --weather_rainbow=<k> (1: the rain's rainbow, decision 0134), --weather_shafts=<k> (1: rain
##                            shafts under the clouds, decision 0135), --weather_coverage=<0-1> (a custom coverage),
##                            --weather_temperature=<C> (a custom temperature; below 0 ice and frost, decision 0136),
##                            --weather_ground=<wet,snow,freeze,frost[,slush]> (the rain node's ground at the start),
##                            (these lists also take ':' between their values: run_benchmarks' --builds splits at commas)
##                            --weather_drops=<n> (the rain node's drops; 0: none drawn — the camera in a dry gap),
##                            --weather_showers=<0-1> (1: it rains at the camera only under the clouds' dense parts,
##                            decision 0137), --weather_patches=<0-1> (the ground's wetting and drying in patches, 1,
##                            decision 0138), --weather_wind_driven=<0-1> (the shelter follows the slanted rain, 1,
##                            decision 0139), --weather_streaks=<m> (the drops' own width: thin streaks, decision
##                            0141)
##   --dirt_map=1             a procedural lens dirt texture as the environment's glow map (strength 0)
##   --jitter=<n>             reference: sub-pixel jittered renders per output frame (default 16)
##   --ablate=<a+b>           sizing only (items separated by + or ,): hide omni / spot / sun lights, probes, decals, or pos_shadows (see _ablate)
##   --profile=1              perf: collect per-pass GPU timestamps (run godot with --gpu-profile). Changes GPU
##                            scheduling (timestamps are barriers) -> reported separately from normal perf runs.
## Run with:  godot --path benchmarks/project --fixed-fps 60 --disable-vsync --resolution 1920x1080 --position 0,0 -- --scene=pbr --mode=perf --out=...

const Presets = preload("res://bench/presets.gd")
const Metrics = preload("res://bench/metrics.gd")
const SCENES := {
	"pbr": "res://scenes/pbr_lab.gd",
	"sponza": "res://scenes/sponza.gd",
	"bistro_exterior": "res://scenes/bistro.gd",
	"bistro_interior": "res://scenes/bistro.gd",
	"fluid": "res://scenes/fluid_lab.gd",
	"stress": "res://scenes/stress_lab.gd",
	"lights": "res://scenes/lights_lab.gd",
	"blend": "res://scenes/blend_lab.gd",
	"city": "res://scenes/city_lab.gd",
	"foliage": "res://scenes/foliage_lab.gd",
	"crowd": "res://scenes/crowd_lab.gd",
	"particles": "res://scenes/particles_lab.gd",
	"physics": "res://scenes/physics_lab.gd",
	"fire": "res://scenes/fire_lab.gd",
	"burn": "res://scenes/burn_lab.gd",
	"water": "res://scenes/water_lab.gd",
	"rain": "res://scenes/rain_lab.gd",
	"wind": "res://scenes/wind_lab.gd",
	"motion": "res://scenes/motion_lab.gd",
	"matching": "res://scenes/matching_lab.gd",
	"streaming": "res://scenes/streaming_lab.gd",
	"world": "res://scenes/world_lab.gd",
	"slice": "res://scenes/slice_lab.gd",
	"frontier": "res://scenes/frontier_lab.gd",
	"gi": "res://scenes/gi_lab.gd",
	"gi_arcade": "res://scenes/gi_arcade.gd",
	"gi_rooms": "res://scenes/gi_rooms.gd", # milestone 328: small rooms and thin walls
}
const DT := 1.0 / 60.0

var args := {}
var scene  # scene_base.gd instance
var preset := {}
var fellow := {}
var result := {}
var out_dir := ""
var vp: Viewport
var frame_counter := 0
var t_start_usec := 0
var watchdog_s := 1800.0
var finished := false
var lightning  # FellowLightning3D (--weather_lightning)
var snow_node  # FellowRain3D snowing (--weather_snow)
var weather_node  # FellowWeather3D (--weather)
var weather_ground := []  # its rain node's wetness and snow at the start
const WEATHERS := ["clear", "cloudy", "overcast", "rain", "storm", "snow", "blizzard"]


var pace_usec := 0 # --max_fps with --fixed-fps (where Engine.max_fps does nothing): the main thread waits here
var pace_next := 0


func _process(_delta: float) -> void:
	if not finished and (Time.get_ticks_usec() - t_start_usec) / 1e6 > watchdog_s:
		finished = true
		_fail("watchdog timeout after %.0f s (wall clock)" % watchdog_s)
	if pace_usec > 0:
		var now := Time.get_ticks_usec()
		if pace_next > now:
			while Time.get_ticks_usec() < pace_next:
				pass
			pace_next += pace_usec
		else:
			pace_next = now + pace_usec


func _ready() -> void:
	t_start_usec = Time.get_ticks_usec()
	args = _parse_args(OS.get_cmdline_user_args())
	# Watchdog (wall-clock): never hang a benchmark session. SceneTree timers are not usable for this because
	# --fixed-fps advances game time by 1/60 s per frame regardless of real time.
	watchdog_s = float(args.get("watchdog", "1800"))
	vp = get_viewport()
	# --render_size=WxH (milestone 111): render the frame at that size whatever the window's (the root viewport's content
	# scale in viewport mode, shown stretched into the window): output sizes larger than the screen, such as 3840 x 2160
	# on a 2560 x 1600 laptop. The viewport then reports that size, which the run's --res must match.
	var render_size := _parse_res(args.get("render_size", ""))
	if render_size != Vector2i.ZERO:
		var win := vp as Window
		win.content_scale_mode = Window.CONTENT_SCALE_MODE_VIEWPORT
		win.content_scale_aspect = Window.CONTENT_SCALE_ASPECT_IGNORE
		win.content_scale_size = render_size
	# Benchmark rules: no vsync, no FPS cap (both are also set in project.godot / CLI). --vsync=mailbox (milestone 117,
	# diagnostics): the mailbox presentation mode instead (no wait for the display either, the newest frame shown).
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_MAILBOX if args.get("vsync", "") == "mailbox" else DisplayServer.VSYNC_DISABLED)
	# --max_fps=N: a frame rate cap for diagnostics only (presentation at a given rate); never in a measurement. The
	# runner passes --fixed-fps, with which the engine's own cap does nothing: the main thread waits in _process().
	Engine.max_fps = 0
	var cap_fps := int(args.get("max_fps", "0"))
	pace_usec = 1000000 / cap_fps if cap_fps > 0 else 0
	out_dir = args.get("out", OS.get_user_data_dir().path_join("results"))
	DirAccess.make_dir_recursive_absolute(out_dir)
	var scene_key: String = args.get("scene", "pbr")
	if not SCENES.has(scene_key):
		_fail("unknown scene " + scene_key)
		return
	result = {
		"schema": 1,
		"scene": scene_key,
		"mode": args.get("mode", "perf"),
		"tag": args.get("tag", ""),
		"run": int(args.get("run", "0")),
		"cmdline_user_args": Array(OS.get_cmdline_user_args()),
		"cmdline_args": Array(OS.get_cmdline_args()),
		"engine": Engine.get_version_info(),
		"engine_build": {"debug_build": OS.is_debug_build(), "has_editor": OS.has_feature("editor"), "template_release": OS.has_feature("template_release")},
		"adapter": {
			"name": RenderingServer.get_video_adapter_name(),
			"vendor": RenderingServer.get_video_adapter_vendor(),
			"api_version": RenderingServer.get_video_adapter_api_version(),
			"type": RenderingServer.get_video_adapter_type(),
			"driver": OS.get_video_adapter_driver_info(),
			"rendering_driver": RenderingServer.get_current_rendering_driver_name(),
			"rendering_method": RenderingServer.get_current_rendering_method(),
		},
		"os": {"name": OS.get_name(), "version": OS.get_version(), "cpu": OS.get_processor_name(), "cpu_count": OS.get_processor_count()},
	}
	fellow = Presets.apply_fellow(args.get("fellow", ""))
	result["fellow"] = fellow

	_log("building scene " + scene_key)
	var scr = load(SCENES[scene_key])
	if scr == null or not scr.can_instantiate():
		_fail("scene script failed to load: " + SCENES[scene_key])
		return
	scene = scr.new()
	scene.name = "BenchScene"
	add_child(scene)
	var t_build := Time.get_ticks_usec()
	await scene.build(args.merged({"scene": scene_key}))
	if scene.load_error != "":
		_fail(scene.load_error)
		return
	_log("scene built in %.0f ms" % ((Time.get_ticks_usec() - t_build) / 1000.0))
	result["scene_built_ms"] = (Time.get_ticks_usec() - t_build) / 1000.0
	var fs_built := _fellow_stats()
	if not fs_built.is_empty():
		result["fellow_stats_scene_built"] = fs_built
	if args.has("ablate"):
		result["ablate"] = _ablate(str(args["ablate"]).replace("+", ",").split(",", false))
		_log("ablate: " + str(result["ablate"]))
	preset = Presets.build(args.get("preset", "high"), Presets.parse_overrides(args.get("set", "")))
	Presets.apply(preset, vp, scene.env, scene.cam_attr)
	# --sky=atmosphere: the scene's sky drawn by bench/fellow_atmosphere_sky.gdshader, from the tables FellowEngine computes
	# with rendering/fellow/post/atmosphere/enabled (decision 0108; black on stock).
	if args.get("sky", "") == "atmosphere" and scene.env and scene.env.sky:
		var sky_mat := ShaderMaterial.new()
		sky_mat.shader = load("res://bench/fellow_atmosphere_sky.gdshader")
		scene.env.sky.sky_material = sky_mat
		result["sky"] = "atmosphere"
	# --dirt_map=1: a procedural lens dirt texture (soft specks and smudges) as the environment's glow map, at strength 0
	# (no effect on stock's glow); FellowEngine's rendering/fellow/post/bloom/lens_dirt adds it where the glow is (0111).
	if args.get("dirt_map", "0") == "1" and scene.env:
		scene.env.glow_map = _make_dirt_map()
		scene.env.glow_map_strength = 0.0
		result["dirt_map"] = true
	# --add_camera=<name>@px,py,pz@tx,ty,tz[@fov][;...]: extra fixed cameras (e.g. looking at the sky).
	for cam_spec in str(args.get("add_camera", "")).split(";", false):
		var cam_parts := cam_spec.split("@")
		if cam_parts.size() >= 3:
			var cp := cam_parts[1].split_floats(",")
			var ct := cam_parts[2].split_floats(",")
			scene.fixed_cameras[cam_parts[0]] = {"pos": Vector3(cp[0], cp[1], cp[2]), "target": Vector3(ct[0], ct[1], ct[2]), "fov": float(cam_parts[3]) if cam_parts.size() > 3 else 60.0, "time": float(cam_parts[4]) if cam_parts.size() > 4 else 0.0}
	# --add_seq=<n>@frames@start@p0@t0@p1@t1[@fov][;...]: an extra temporal sequence, the camera moving from p0 looking at
	# t0 to p1 looking at t1 over its frames from the scene time start (showcase loops; --seq_every=<k> saves every
	# k-th frame).
	for seq_spec in str(args.get("add_seq", "")).split(";", false):
		var sp := seq_spec.split("@")
		if sp.size() >= 7:
			var nfr := int(sp[1])
			var p0 := sp[3].split_floats(",")
			var t0 := sp[4].split_floats(",")
			var p1 := sp[5].split_floats(",")
			var t1 := sp[6].split_floats(",")
			var sfov := float(sp[7]) if sp.size() > 7 else 60.0
			var spath = load("res://bench/camera_path.gd").from_array([[0.0, Vector3(p0[0], p0[1], p0[2]), Vector3(t0[0], t0[1], t0[2]), sfov], [nfr * DT, Vector3(p1[0], p1[1], p1[2]), Vector3(t1[0], t1[1], t1[2]), sfov]])
			scene.temporal_seqs[sp[0]] = {"start": float(sp[2]), "frames": nfr, "purpose": "showcase", "path": spath}
	# --sun_elevation=<degrees>, --sun_azimuth=<degrees>: the scene's sun (its `sun` member, else its "BenchSun") at this
	# elevation / azimuth (the other kept); --sun_energy=<x>, --sun_color=<r,g,b>: its energy and colour (showcases).
	var bench_sun: DirectionalLight3D = null
	if "sun" in scene and scene.sun is DirectionalLight3D:
		bench_sun = scene.sun
	else:
		bench_sun = scene.find_child("BenchSun", true, false) as DirectionalLight3D
	if bench_sun and (args.has("sun_elevation") or args.has("sun_azimuth")):
		var fwd: Vector3 = -bench_sun.global_transform.basis.z
		var az := deg_to_rad(float(args["sun_azimuth"])) if args.has("sun_azimuth") else atan2(fwd.x, fwd.z)
		var e := deg_to_rad(float(args["sun_elevation"])) if args.has("sun_elevation") else asin(clampf(-fwd.y, -1.0, 1.0))
		var nf := Vector3(cos(e) * sin(az), -sin(e), cos(e) * cos(az))
		bench_sun.global_transform.basis = Basis.looking_at(nf, Vector3.UP if abs(nf.y) < 0.999 else Vector3.FORWARD)
		result["sun_elevation"] = rad_to_deg(e)
		result["sun_azimuth"] = rad_to_deg(az)
	if bench_sun and args.has("sun_energy"):
		bench_sun.light_energy = float(args["sun_energy"])
		result["sun_energy"] = bench_sun.light_energy
	if bench_sun and args.has("sun_color"):
		var sc := str(args["sun_color"]).split_floats(",")
		if sc.size() >= 3:
			bench_sun.light_color = Color(sc[0], sc[1], sc[2])
			result["sun_color"] = [sc[0], sc[1], sc[2]]
	# --weather_wind=<m/s>: a FellowWind3D in any scene (blowing towards --weather_wind_dir degrees, 0 = +X, 90 = +Z;
	# gusts --weather_gustiness); the labs hand it to their water and gas (wind_from_scene, decision 0127).
	if args.has("weather_wind") and ClassDB.class_exists("FellowWind3D"):
		var wn = ClassDB.instantiate("FellowWind3D")
		wn.name = "SceneWind"
		wn.speed = float(args["weather_wind"])
		wn.gustiness = float(args.get("weather_gustiness", "0.6"))
		var wa := deg_to_rad(float(args.get("weather_wind_dir", "40")))
		wn.basis = Basis.looking_at(Vector3(cos(wa), 0.0, sin(wa)), Vector3.UP)
		scene.add_child(wn)
		result["weather_wind"] = [wn.speed, wn.gustiness, float(args.get("weather_wind_dir", "40"))]
	# --weather_rain=<0-1>: a FellowRain3D in any scene (showcases; Rain Lab has its own): raining that much, the scene
	# wet, puddles (--weather_puddles, 0.6).
	if args.has("weather_rain") and ClassDB.class_exists("FellowRain3D"):
		var r = ClassDB.instantiate("FellowRain3D")
		r.name = "ShowcaseRain"
		r.rain = float(args["weather_rain"])
		r.wetness = 1.0
		r.puddles = float(args.get("weather_puddles", "0.6"))
		r.max_drops = 24000
		r.wind = Vector3(0.8, 0.0, 0.4)
		scene.add_child(r)
		result["weather_rain"] = r.rain
	# --weather_snow=<0-1>: snowing that much (FellowRain3D's snow mode, decision 0128), the ground covered
	# (--weather_snow_cover, 1), --weather_snow_flakes (60000) in a box of --weather_snow_area (30 m).
	if args.has("weather_snow") and ClassDB.class_exists("FellowRain3D"):
		var sn = ClassDB.instantiate("FellowRain3D")
		sn.name = "ShowcaseSnow"
		sn.precipitation = 1
		sn.rain = float(args["weather_snow"])
		sn.wetness = 0.0
		sn.snow = float(args.get("weather_snow_cover", "1.0"))
		sn.snow_sparkle = float(args.get("weather_snow_sparkle", "1.0"))
		sn.max_drops = int(args.get("weather_snow_flakes", "60000"))
		sn.area = float(args.get("weather_snow_area", "30"))
		sn.wind = Vector3(0.6, 0.0, 0.3)
		sn.snow_depth = float(args.get("weather_snow_depth", "0.08"))
		scene.add_child(sn)
		snow_node = sn
		result["weather_snow"] = [sn.rain, sn.snow, sn.max_drops, sn.area]
	# --weather_lightning=<strikes per minute>: a FellowLightning3D (decision 0129) striking at random (0: only when
	# asked); --weather_lightning_flash=<k>: captures strike k frames before each save, in the camera's view
	# (--weather_lightning_distance=<m>, 1200; --weather_lightning_turn=<deg>, 15: how far right of the view's centre);
	# --weather_lightning_frames=<f,f,...>: temporal sequences strike at these frames.
	if args.has("weather_lightning") and ClassDB.class_exists("FellowLightning3D"):
		lightning = ClassDB.instantiate("FellowLightning3D")
		lightning.name = "ShowcaseLightning"
		lightning.strikes_per_minute = float(args["weather_lightning"])
		lightning.energy = float(args.get("weather_lightning_energy", "6"))
		scene.add_child(lightning)
		result["weather_lightning"] = lightning.strikes_per_minute
	# --weather=<name>: a FellowWeather3D (decision 0132) in that weather at once, the ground settled to it. It drives
	# the nodes above (and a lab's own) and creates the ones it lacks. --weather_cycle: see _run_temporal().
	if args.has("weather") and ClassDB.class_exists("FellowWeather3D"):
		weather_node = ClassDB.instantiate("FellowWeather3D")
		weather_node.name = "ShowcaseWeather"
		weather_node.weather = maxi(WEATHERS.find(str(args["weather"])), 0)
		weather_node.ground_speed = float(args.get("weather_ground_speed", "1"))
		weather_node.controls = int(args.get("weather_controls", "255"))
		# --weather_coverage=<0-1>: the weather's own cloud coverage (a custom weather: showers under broken clouds).
		_weather_custom()
		# A cycle: the nodes it will need from the start (none created, and compiled, during a sequence).
		# A ground given (--weather_ground): the rain node too, though nothing falls (a clear weather above freezing
		# would not create it).
		weather_node.prepare_nodes = args.has("weather_cycle") or args.has("weather_ground")
		if args.has("weather_fog_color"):
			var fc := str(args["weather_fog_color"]).replace(":", ",").split_floats(",")
			if fc.size() >= 3:
				weather_node.fog_color = Color(fc[0], fc[1], fc[2])
		scene.add_child(weather_node)
		if weather_node.get_lightning_node() and lightning == null:
			lightning = weather_node.get_lightning_node()
		# --weather_times=<wet,dry,snow,melt>: the rain node's wetting, drying, snowing and melting times (s; time-lapses).
		var wtimes := str(args.get("weather_times", "")).replace(":", ",").split_floats(",")
		var wrn = weather_node.get_rain_node()
		if wrn and wtimes.size() >= 4:
			wrn.wetting_time = wtimes[0]
			wrn.drying_time = wtimes[1]
			wrn.snowing_time = wtimes[2]
			wrn.melting_time = wtimes[3]
		if wrn and args.has("weather_ground"):
			var wg := str(args["weather_ground"]).replace(":", ",").split_floats(",")
			if wg.size() >= 4:
				wrn.wetness = wg[0]
				wrn.snow = wg[1]
				wrn.freeze = wg[2]
				wrn.frost = wg[3]
			if wg.size() >= 5:
				wrn.slush = wg[4]
		if wrn and args.has("weather_drops"):
			var nd := int(args["weather_drops"])
			wrn.max_drops = maxi(nd, 1)
			if nd <= 0:
				wrn.drop_color.a = 0.0
		if wrn:
			weather_ground = [wrn.wetness, wrn.snow, wrn.freeze, wrn.frost, wrn.slush]
			result["weather_ground"] = weather_ground
		# --weather_rainbow=<k>: the rain node's rainbow (decision 0134; 0: none); --weather_shafts=<k>: its rain shafts
		# under the clouds (decision 0135).
		if wrn and args.has("weather_rainbow"):
			wrn.rainbow = float(args["weather_rainbow"])
		if wrn and args.has("weather_shafts"):
			wrn.shafts = float(args["weather_shafts"])
		if wrn and args.has("weather_showers"):
			wrn.showers = float(args["weather_showers"])
		if wrn and args.has("weather_patches"):
			wrn.drying_patches = float(args["weather_patches"])
		if wrn and args.has("weather_wind_driven"):
			wrn.wind_driven = float(args["weather_wind_driven"])
		if wrn and args.has("weather_streaks"):
			wrn.streak_width = float(args["weather_streaks"])
		result["weather"] = [WEATHERS[weather_node.weather] if weather_node.weather < WEATHERS.size() else "custom", weather_node.ground_speed, weather_node.controls]
	RenderingServer.viewport_set_measure_render_time(vp.get_viewport_rid(), true)
	await get_tree().process_frame
	await _post_draw()
	result["load_time_ms"] = (Time.get_ticks_usec() - t_build) / 1000.0
	result["startup_to_first_frame_ms"] = (Time.get_ticks_usec() - t_start_usec) / 1000.0
	var fs_first := _fellow_stats()
	if not fs_first.is_empty():
		# Process totals after the first frame (the cost_* counters: where loading spent its time).
		result["fellow_stats_first_frame"] = fs_first
	result["preset"] = preset
	result["effective_settings"] = Presets.effective(vp, scene.env, scene.cam_attr)
	result["scene_desc"] = scene.describe()
	var want := _parse_res(args.get("res", ""))
	var got := Vector2i(vp.get_visible_rect().size)
	result["resolution"] = [got.x, got.y]
	if want != Vector2i.ZERO and want != got:
		result["valid"] = false
		result["invalid_reason"] = "viewport size %s != requested %s" % [got, want]
	else:
		result["valid"] = true

	_log("starting mode " + str(result["mode"]))
	match result["mode"]:
		"perf":
			await _run_perf()
		"capture":
			await _run_capture()
		"repeat":
			await _run_repeat()
		"temporal":
			await _run_temporal(false)
		"reference":
			await _run_reference()
		"physics":
			await _run_physics()
		"soak":
			await _run_soak()
		"list":
			pass
		"geodump":
			_run_geodump()
		_:
			_fail("unknown mode " + str(result["mode"]))
			return
	_finish()


# ---------------------------------------------------------------- perf

func _pipeline_compilations() -> Dictionary:
	return {
		"canvas": RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_PIPELINE_COMPILATIONS_CANVAS),
		"mesh": RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_PIPELINE_COMPILATIONS_MESH),
		"surface": RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_PIPELINE_COMPILATIONS_SURFACE),
		"draw": RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_PIPELINE_COMPILATIONS_DRAW),
		"specialization": RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_PIPELINE_COMPILATIONS_SPECIALIZATION),
	}


## FellowEngine texture streaming (milestone 45): its state; empty on stock Godot or when nothing is streamed.
func _texture_streaming_info() -> Dictionary:
	if not RenderingServer.has_method("fellow_get_texture_streaming_info"):
		return {}
	var d: Dictionary = RenderingServer.call("fellow_get_texture_streaming_info")
	if d.is_empty() or int(d.get("textures", 0)) == 0:
		return {}
	return d


## FellowEngine world streaming (milestone 46): waits until the scene's FellowWorldStreamer3D (its `streamer`) has
## every cell in range in the tree (at most --streaming_wait frames, or --streaming_wait_s seconds, 20, where those
## frames pass sooner). Nothing without one.
func _wait_world_streaming() -> void:
	var st = scene.get("streamer") if "streamer" in scene else null
	# A scene with several streamers (Frontier Lab's cells and terrain regions, milestone 67) lists them in `streamers`.
	var all: Array = scene.get("streamers") if "streamers" in scene else ([st] if st != null else [])
	all = all.filter(func(s) -> bool: return s != null and s.has_method("is_settled"))
	if all.is_empty():
		return
	st = all[0]
	var limit := int(args.get("streaming_wait", "1200"))
	var limit_usec := int(float(args.get("streaming_wait_s", "20")) * 1e6)
	var t0 := Time.get_ticks_usec()
	var waited := 0
	# At most --streaming_wait frames, or --streaming_wait_s seconds where those frames pass sooner (a GPU at
	# 1000 fps runs 1200 frames in a second, before the loads from disk land).
	while (waited < limit or Time.get_ticks_usec() - t0 < limit_usec) and not all.all(func(s) -> bool: return s.is_settled()):
		await get_tree().process_frame
		waited += 1
	result["world_streaming_wait_frames"] = int(result.get("world_streaming_wait_frames", 0)) + waited
	result["world_streaming_wait_s"] = float(result.get("world_streaming_wait_s", 0.0)) + (Time.get_ticks_usec() - t0) / 1e6
	if not result.has("world_streaming"):
		result["world_streaming"] = {}
	result["world_streaming"][str(result["world_streaming"].size())] = st.get_stats()


## Waits until texture streaming has evaluated the current view twice and has nothing left to load (at most
## --streaming_wait frames, 1200 by default, or --streaming_wait_s seconds, 20, where those frames pass sooner). True if
## it had to wait (the caller renders its settle frames again).
func _wait_texture_streaming() -> bool:
	var d := _texture_streaming_info()
	if d.is_empty():
		return false
	var c0 := int(d.get("cycles", 0))
	var limit := int(args.get("streaming_wait", "1200"))
	var limit_usec := int(float(args.get("streaming_wait_s", "20")) * 1e6)
	var t0 := Time.get_ticks_usec()
	var waited := 0
	while waited < limit or Time.get_ticks_usec() - t0 < limit_usec:
		d = _texture_streaming_info()
		if int(d.get("cycles", 0)) >= c0 + 2 and int(d.get("pending", 1)) == 0 and int(d.get("jobs", 1)) == 0:
			break
		await get_tree().process_frame
		waited += 1
	result["texture_streaming_wait_frames"] = int(result.get("texture_streaming_wait_frames", 0)) + waited
	result["texture_streaming_wait_s"] = float(result.get("texture_streaming_wait_s", 0.0)) + (Time.get_ticks_usec() - t0) / 1e6
	return waited > 0


func _mem() -> Dictionary:
	return {
		"video_mem_used": RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_VIDEO_MEM_USED),
		"texture_mem_used": RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_TEXTURE_MEM_USED),
		"buffer_mem_used": RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_BUFFER_MEM_USED),
		"static_mem": OS.get_static_memory_usage(),
		"static_mem_peak": OS.get_static_memory_peak_usage(),
	}


func _pose_at(t: float) -> void:
	scene.set_time(t)
	scene.apply_path_sample(scene.flythrough.sample(t))


func _run_perf() -> void:
	var warmup_s := float(args.get("warmup", "10"))
	var measure_s := float(args.get("measure", "30"))
	var dur: float = scene.flythrough.duration()
	var frames_per_pass := int(ceil(dur / DT)) + 1
	if args.has("pass_frames"):
		# Functional tests on slow devices (lavapipe) only: the first N frames of the path per pass.
		frames_per_pass = mini(frames_per_pass, int(args["pass_frames"]))
	var profile: bool = args.get("profile", "0") == "1"
	var rd := RenderingServer.get_rendering_device()

	# 1) Warmup: shader/pipeline warmup by visiting every fixed camera, then flythrough passes until
	#    >= warmup_s wall-clock seconds AND at least one complete pass.
	var pc0 := _pipeline_compilations()
	var w0 := Time.get_ticks_usec()
	for k in scene.fixed_cameras.keys():
		var c: Dictionary = scene.fixed_cameras[k]
		scene.set_time(c.get("time", 0.0))
		scene.set_camera_pose(c["pos"], c["target"], c.get("fov", 60.0))
		for i in range(20):
			await get_tree().process_frame
	var warm_passes := 0
	while true:
		for f in range(frames_per_pass):
			_pose_at(f * DT)
			await get_tree().process_frame
		warm_passes += 1
		if (Time.get_ticks_usec() - w0) / 1e6 >= warmup_s:
			break
	var pc1 := _pipeline_compilations()
	result["warmup"] = {"seconds": (Time.get_ticks_usec() - w0) / 1e6, "passes": warm_passes, "pipeline_compilations": _dict_sub(pc1, pc0)}

	# 2) Measurement: whole passes until >= measure_s.
	# --rs_metrics=render_thread: see metrics.gd (for --render-thread separate; not with --ab, whose blocks read the
	# metrics of the frame just sampled).
	var m := Metrics.new(vp.get_viewport_rid(), str(args.get("rs_metrics", "")) == "render_thread")
	var pass_list := []
	var pass_frames := []
	var gpu_passes := {}
	var gpu_pass_frames := 0
	var last_ts_frame := -1
	var m0 := Time.get_ticks_usec()
	var mem_peak := _mem()
	# FellowEngine's split of video memory (the device's heaps, the transfer workers' staging: milestone 114), sampled
	# every 30 frames along the path (the stats dictionary is not free), with the memory statistics.
	var fellow_mem_peak := {}
	var mem_peak_sampled := {}
	var fellow_mem_keys := ["memory_device_local_bytes", "memory_total_bytes", "transfer_staging_bytes", "transfer_workers", "memory_budget_bytes", "memory_budget_usage_bytes"]
	var has_extra: bool = scene.has_method("sample_extra")
	var extra := {}
	var fellow_frames := {}
	await get_tree().process_frame
	var fs0 := _fellow_stats()
	var fs_prev := fs0
	# Per-frame FellowEngine counters only with --fellow_frames=1: reading them builds a dictionary of ~80 counters on
	# the main thread every frame, a cost stock builds (no counters) never pay.
	var per_frame_fellow: bool = not fs0.is_empty() and str(args.get("fellow_frames", "0")) == "1"
	# --fellow_frames_keys=a,b,... (or a+b+..., inside the runner's comma-separated --builds): the counters recorded per
	# frame (their increase in the frame); the shadow cache's by default.
	var per_frame_keys := PackedStringArray(["shadow_cache_cascades_rebuilt", "shadow_cache_cascades_fallback", "shadow_cache_cascades_cached"])
	if args.has("fellow_frames_keys"):
		per_frame_keys = str(args["fellow_frames_keys"]).replace("+", ",").split(",", false)
	# In-process A/B of runtime FellowEngine settings (--ab=name:k=v;k=v|name2:k=v...): the configurations take turns
	# in blocks of --ab_block frames along the path, rotating by one block per pass, so after (configurations x
	# --ab_repeats) passes each one has run every block of the path the same number of times, in the same process
	# (same thread placement, clocks and temperature). The first --ab_skip frames of a block are not counted (the CPU
	# and GPU times are reported a few frames late).
	var ab := _parse_ab(str(args.get("ab", "")))
	var ab_block := int(args.get("ab_block", "30"))
	var ab_skip := int(args.get("ab_skip", "4"))
	# --ab_warm=1: one unmeasured rotation first (configurations that change shaders compile their pipelines there).
	var ab_warm_passes := ab.size() * int(args.get("ab_warm", "0"))
	var ab_passes := ab.size() * int(args.get("ab_repeats", "2")) + ab_warm_passes
	var ab_sums := []
	var ab_ts := []
	var ab_ts_frames := []
	var ab_current := -1
	for c in ab.size():
		ab_sums.append({})
		ab_ts.append({})
		ab_ts_frames.append(0)
	m.reset_clock()
	var passes := 0
	while true:
		for f in range(frames_per_pass):
			if not ab.is_empty() and f % ab_block == 0:
				ab_current = (f / ab_block + passes) % ab.size()
				for k in ab[ab_current]["settings"].keys():
					ProjectSettings.set_setting(k, ab[ab_current]["settings"][k])
			_pose_at(f * DT)
			await get_tree().process_frame
			m.sample()
			pass_frames.append(f)
			if not ab.is_empty() and f % ab_block >= ab_skip and passes >= ab_warm_passes:
				var key := "%d:%d" % [passes - ab_warm_passes, f / ab_block]
				if not ab_sums[ab_current].has(key):
					ab_sums[ab_current][key] = {"n": 0, "frame_ms": 0.0, "render_cpu_ms": 0.0, "gpu_ms": 0.0, "setup_cpu_ms": 0.0}
				var acc: Dictionary = ab_sums[ab_current][key]
				acc["n"] += 1
				for metric in ["frame_ms", "render_cpu_ms", "gpu_ms", "setup_cpu_ms"]:
					var arr: PackedFloat64Array = m.data[metric]
					acc[metric] += arr[arr.size() - 1]
			if per_frame_fellow:
				# Per-frame FellowEngine counters (e.g. shadow cache rebuilds) to correlate with frame times.
				var fs := _fellow_stats()
				for k in per_frame_keys:
					if not fellow_frames.has(k):
						fellow_frames[k] = PackedInt32Array()
					fellow_frames[k].append(int(fs.get(k, 0)) - int(fs_prev.get(k, 0)))
				fs_prev = fs
			if f % 30 == 0:
				# Memory every 30 frames along the path (memory_peak above is sampled at the passes' ends only).
				var ms := _mem()
				for k in ms.keys():
					mem_peak_sampled[k] = max(int(mem_peak_sampled.get(k, 0)), int(ms[k]))
				if not fs0.is_empty():
					var fsm := _fellow_stats()
					for k in fellow_mem_keys:
						if fsm.has(k):
							fellow_mem_peak[k] = max(int(fellow_mem_peak.get(k, 0)), int(fsm[k]))
			if has_extra:
				var ex: Dictionary = scene.sample_extra()
				for k in ex.keys():
					if not extra.has(k):
						extra[k] = PackedFloat64Array()
					extra[k].append(float(ex[k]))
			if profile and rd:
				var fr := rd.get_captured_timestamps_frame()
				if fr != last_ts_frame:
					last_ts_frame = fr
					if ab.is_empty():
						_accumulate_timestamps(rd, gpu_passes)
						gpu_pass_frames += 1
					elif f % ab_block >= ab_skip and passes >= ab_warm_passes:
						# Per configuration (the captured frame is a few frames old: inside the block after the skip).
						_accumulate_timestamps(rd, ab_ts[ab_current])
						ab_ts_frames[ab_current] += 1
		passes += 1
		var mm := _mem()
		for k in mm.keys():
			mem_peak[k] = max(mem_peak[k], mm[k])
		if ab.is_empty() and (Time.get_ticks_usec() - m0) / 1e6 >= measure_s:
			break
		if not ab.is_empty() and passes >= ab_passes:
			break
	var tsi := _texture_streaming_info()
	if not tsi.is_empty():
		result["texture_streaming"] = tsi
	var wst = scene.get("streamer") if "streamer" in scene else null
	if wst != null and wst.has_method("get_stats"):
		result["world_streaming"] = wst.get_stats()
	var pc2 := _pipeline_compilations()
	if not ab.is_empty():
		# Per configuration: the mean of every (pass, block) it ran, keyed "pass:block" (block = position on the path).
		var abr := {"block": ab_block, "skip": ab_skip, "passes": passes - ab_warm_passes, "warm_passes": ab_warm_passes, "configs": [], "blocks": {}}
		for c in ab.size():
			var name: String = ab[c]["name"]
			abr["configs"].append({"name": name, "settings": ab[c]["settings"]})
			var blocks := {}
			for key in ab_sums[c].keys():
				var acc: Dictionary = ab_sums[c][key]
				var o := {}
				for metric in ["frame_ms", "render_cpu_ms", "gpu_ms", "setup_cpu_ms"]:
					o[metric] = acc[metric] / max(acc["n"], 1)
				blocks[key] = o
			abr["blocks"][name] = blocks
			if profile:
				var avg := {}
				for k in ab_ts[c].keys():
					avg[k] = ab_ts[c][k] / max(ab_ts_frames[c], 1)
				if not abr.has("passes_ms"):
					abr["passes_ms"] = {}
				abr["passes_ms"][name] = avg
		result["ab"] = abr
	result["measurement"] = {
		"seconds": (Time.get_ticks_usec() - m0) / 1e6,
		"passes": passes,
		"frames_per_pass": frames_per_pass,
		"pipeline_compilations": _dict_sub(pc2, pc1),
		"profile_timestamps": profile,
	}
	m.merge_rs()
	result["rs_metrics"] = "render_thread" if m.rs_async else "main_thread"
	result["summary"] = m.summary()
	result["frames"] = m.to_json_arrays()
	result["frames"]["path_frame"] = pass_frames
	if not fs0.is_empty():
		var fs_end := _fellow_stats()
		result["fellow_stats"] = _dict_sub(fs_end, fs0)
		if fs_end.has("transfer_staging_bytes"):
			var fme := {}
			for k in fellow_mem_keys:
				fme[k] = fs_end.get(k, 0)
			result["fellow_memory_end"] = fme
			result["fellow_memory_peak"] = fellow_mem_peak
		result["frames"]["fellow"] = {}
		for k in fellow_frames.keys():
			result["frames"]["fellow"][k] = Array(fellow_frames[k])
	result["memory_peak"] = mem_peak
	result["memory_peak_sampled"] = mem_peak_sampled
	if has_extra:
		var es := {}
		for k in extra.keys():
			var arr: PackedFloat64Array = extra[k]
			# Negative values mean "no timestamp available yet" (first frames): excluded.
			var valid := PackedFloat64Array()
			for v in arr:
				if v >= 0.0:
					valid.append(v)
			es[k] = Metrics.summarize(valid)
		result["extra_metrics"] = es
		result["frames"]["extra"] = {}
		for k in extra.keys():
			result["frames"]["extra"][k] = Array(extra[k])
	if profile:
		var avg := {}
		for k in gpu_passes.keys():
			avg[k] = gpu_passes[k] / max(gpu_pass_frames, 1)
		result["gpu_passes_ms"] = avg
		result["gpu_passes_frames"] = gpu_pass_frames

	# 3) Optional static per-camera measurement.
	var percam := int(args.get("percam", "0"))
	if percam > 0:
		var cams := {}
		for k in scene.fixed_cameras.keys():
			var c: Dictionary = scene.fixed_cameras[k]
			scene.set_time(c.get("time", 0.0))
			scene.set_camera_pose(c["pos"], c["target"], c.get("fov", 60.0))
			for i in range(60):
				await get_tree().process_frame
			var mc := Metrics.new(vp.get_viewport_rid())
			var cam_gpu := {}
			var cam_gpu_frames := 0
			var cfs0 := _fellow_stats()
			mc.reset_clock()
			for i in range(percam):
				await get_tree().process_frame
				mc.sample()
				if profile and rd:
					var fr := rd.get_captured_timestamps_frame()
					if fr != last_ts_frame:
						last_ts_frame = fr
						_accumulate_timestamps(rd, cam_gpu)
						cam_gpu_frames += 1
			var entry := {"summary": mc.summary()}
			if not cfs0.is_empty():
				entry["fellow_stats"] = _dict_sub(_fellow_stats(), cfs0)
			if profile:
				var a := {}
				for kk in cam_gpu.keys():
					a[kk] = cam_gpu[kk] / max(cam_gpu_frames, 1)
				entry["gpu_passes_ms"] = a
			cams[k] = entry
		result["per_camera"] = cams


func _accumulate_timestamps(rd: RenderingDevice, acc: Dictionary) -> void:
	var n := rd.get_captured_timestamps_count()
	if n < 2:
		return
	for i in range(n - 1):
		var nm := rd.get_captured_timestamp_name(i)
		if nm.begins_with("<") or nm.begins_with(">"):
			continue
		var dt_ms := (rd.get_captured_timestamp_gpu_time(i + 1) - rd.get_captured_timestamp_gpu_time(i)) / 1e6
		acc[nm] = acc.get(nm, 0.0) + dt_ms
		# Render-thread CPU time between the same markers (microseconds), reported as "cpu: <marker>".
		var cpu_ms := (rd.get_captured_timestamp_cpu_time(i + 1) - rd.get_captured_timestamp_cpu_time(i)) / 1e3
		acc["cpu: " + nm] = acc.get("cpu: " + nm, 0.0) + cpu_ms
	acc["__total__"] = acc.get("__total__", 0.0) + (rd.get_captured_timestamp_gpu_time(n - 1) - rd.get_captured_timestamp_gpu_time(0)) / 1e6
	acc["cpu: __total__"] = acc.get("cpu: __total__", 0.0) + (rd.get_captured_timestamp_cpu_time(n - 1) - rd.get_captured_timestamp_cpu_time(0)) / 1e3


## FellowEngine counters (RenderingServer.fellow_get_stats); empty on stock Godot.
func _parse_ab(spec: String) -> Array:
	# "name:k=v;k=v|name2:k=v" -> [{name, settings: {rendering/fellow/k: v}}]; every configuration sets every key that
	# any of them sets (keys a configuration does not mention get their start-up value).
	var out := []
	if spec.is_empty():
		return out
	var keys := {}
	for part in spec.split("|", false):
		var nv := part.split(":", true, 1)
		var settings := {}
		if nv.size() == 2:
			for kv in nv[1].split(";", false):
				var p := kv.split("=", false, 1)
				if p.size() == 2:
					# Keys are relative to rendering/fellow/; a full path (rendering/...) is taken as is.
					var k := p[0].strip_edges()
					var key := k if k.begins_with("rendering/") else "rendering/fellow/" + k
					settings[key] = Presets.parse_value(p[1].strip_edges())
					keys[key] = true
		out.append({"name": nv[0].strip_edges(), "settings": settings})
	for c in out:
		for key in keys.keys():
			if not c["settings"].has(key):
				c["settings"][key] = ProjectSettings.get_setting(key)
	return out


func _fellow_stats() -> Dictionary:
	if RenderingServer.has_method("fellow_get_stats"):
		return RenderingServer.call("fellow_get_stats")
	return {}


func _dict_sub(a: Dictionary, b: Dictionary) -> Dictionary:
	var o := {}
	for k in a.keys():
		var v = a[k]
		# Counters subtracted; anything else (memory_budget_from_driver, a bool) as it is now.
		o[k] = v - b.get(k, 0) if (v is int or v is float) else v
	return o


# ---------------------------------------------------------------- captures

func _selected(names: Array, filter_key: String) -> Array:
	var f: String = args.get(filter_key, "")
	if f.is_empty():
		return names
	var allow := f.split(",", false)
	return names.filter(func(n): return n in allow)


func _save_frame(path: String, hdr: bool = false) -> void:
	var img := vp.get_texture().get_image()
	if img == null:
		push_error("[FellowBench] could not read back viewport image for " + path)
		return
	if hdr:
		img.save_exr(path, false)
	else:
		if img.get_format() != Image.FORMAT_RGB8:
			img.convert(Image.FORMAT_RGB8)
		img.save_png(path)


func _file_stem() -> String:
	var r: Array = result["resolution"]
	return "%s_%dx%d" % [result["scene"], r[0], r[1]]


## Milestone 17: the Physics Lab's case simulated for --ticks physics ticks (default 600, after --physics_warm ticks,
## default 0: a case's whole evolution is the measurement), one tick per frame (--fixed-fps 60, one physics step per
## frame). Per tick: the frame's time and, where the build has them, the FellowEngine phase counters (sync,
## physics_process, step, end; their sum is physics_ms; Performance's physics time is a per-second maximum, not per
## tick); every --hash_every ticks (default 30) the SHA-256 of
## every moving body's transform (and the queries' results): two builds of one engine simulate the same when their
## hashes agree tick for tick.
# ---------------------------------------------------------------- soak (milestone 55)

## --mode=soak: the scene played in real time for --soak_minutes (10), its flythrough looping, its own schedule
## (scene.soak_update(t): weather, time of day) running. Per second: frames, frame time (mean, 99th percentile, max:
## the main loop's wall clock between frames, what a player sees), the GPU's and the render thread's time, memory
## (static, video, textures, buffers), object, node, orphan node and resource counts, pipelines compiled. Hitches:
## frames longer than twice the median of the 120 before and 10 ms over it. The summary (after the first
## --soak_warmup seconds, 60): frame time percentiles, hitches per minute, memory and count growth per hour (a least
## squares fit), pipelines compiled.
func _run_soak() -> void:
	var minutes := float(args.get("soak_minutes", "10"))
	var warm := float(args.get("soak_warmup", "60"))
	watchdog_s = maxf(watchdog_s, minutes * 60.0 + 600.0)
	var dur: float = scene.flythrough.duration()
	var vrid := vp.get_viewport_rid()
	RenderingServer.viewport_set_measure_render_time(vrid, true)
	var has_schedule: bool = scene.has_method("soak_update")
	var has_after_frame: bool = scene.has_method("soak_after_frame")
	var rows := []
	var hitches := []
	var all_ms := PackedFloat32Array()
	var recent := PackedFloat32Array()
	var sec_ms := PackedFloat32Array()
	var sec_gpu := 0.0
	var sec_cpu := 0.0
	var state := {}
	var pc_frame_prev := _pipeline_compilations()
	var pc_sec := 0
	var pc_sec_draw := 0
	var pc_total := 0
	var pc_after_warm := 0
	var pc_after_warm_by := {}
	# --soak_fellow_stats=1 (diagnostics): FellowEngine's counters read every frame, a hitch's nonzero changes kept with it.
	var per_frame_stats := str(args.get("soak_fellow_stats", "0")) == "1"
	var fs_prev := _fellow_stats() if per_frame_stats else {}
	# --rs_metrics=render_thread (milestone 60): the viewport's render times read by a call on the render thread (the
	# last frame drawn there), not by the main thread, whose reads wait for a separate render thread every frame.
	var rs_async := str(args.get("rs_metrics", "")) == "render_thread"
	var rs_times := {"gpu": 0.0, "cpu": 0.0} # written by the render thread
	var t0 := Time.get_ticks_usec()
	var last := t0
	var next_row := 1.0
	_log("soak: %.0f minutes" % minutes)
	while true:
		var t := (Time.get_ticks_usec() - t0) / 1e6
		if t >= minutes * 60.0:
			break
		if has_schedule:
			state = scene.soak_update(t)
		scene.set_time(t)
		scene.apply_path_sample(scene.flythrough.sample(fposmod(t, dur)))
		await get_tree().process_frame
		# What the scene did in that frame (milestone 68: Frontier Lab's streamers), kept with a hitch.
		if has_after_frame:
			state.merge(scene.soak_after_frame(), true)
		var now := Time.get_ticks_usec()
		var ft := (now - last) / 1000.0
		last = now
		sec_ms.append(ft)
		# Pipelines compiled in this frame (the likeliest cause of a hitch: a new material, effect or variant).
		var pc_now := _pipeline_compilations()
		var pc_frame := 0
		var pc_by := {}
		for k in pc_now:
			var dk := int(pc_now[k]) - int(pc_frame_prev.get(k, 0))
			if dk != 0:
				pc_by[k] = dk
				pc_frame += dk
		pc_frame_prev = pc_now
		pc_sec += pc_frame
		pc_sec_draw += int(pc_by.get("draw", 0))
		if (Time.get_ticks_usec() - t0) / 1e6 >= warm:
			for k in pc_by:
				pc_after_warm_by[k] = int(pc_after_warm_by.get(k, 0)) + pc_by[k]
		var fs_delta := {}
		if per_frame_stats:
			var fs_now := _fellow_stats()
			for k in fs_now:
				var v = fs_now[k]
				if (v is int or v is float) and v != fs_prev.get(k, v):
					fs_delta[k] = v - fs_prev.get(k, 0)
			fs_prev = fs_now
		var gpu_ms := 0.0
		var cpu_ms := 0.0
		if rs_async:
			RenderingServer.call_on_render_thread(func() -> void:
				rs_times["gpu"] = RenderingServer.viewport_get_measured_render_time_gpu(vrid)
				rs_times["cpu"] = RenderingServer.viewport_get_measured_render_time_cpu(vrid))
			gpu_ms = rs_times["gpu"]
			cpu_ms = rs_times["cpu"]
		else:
			gpu_ms = RenderingServer.viewport_get_measured_render_time_gpu(vrid)
			cpu_ms = RenderingServer.viewport_get_measured_render_time_cpu(vrid)
		sec_gpu += gpu_ms
		sec_cpu += cpu_ms
		if recent.size() >= 30:
			var sorted := recent.duplicate()
			sorted.sort()
			var med := sorted[sorted.size() / 2]
			if ft > 2.0 * med and ft > med + 10.0:
				hitches.append({"t": snappedf(t, 0.001), "ms": snappedf(ft, 0.01), "median_ms": snappedf(med, 0.01), "pipelines": pc_frame, "pipelines_by": pc_by, "fellow": fs_delta, "gpu_ms": snappedf(gpu_ms, 0.01), "render_cpu_ms": snappedf(cpu_ms, 0.01), "state": state.duplicate()})
		recent.append(ft)
		if recent.size() > 120:
			recent.remove_at(0)
		if t >= warm:
			all_ms.append(ft)
		if t >= next_row:
			next_row += 1.0
			var n := sec_ms.size()
			var sorted_s := sec_ms.duplicate()
			sorted_s.sort()
			var sum := 0.0
			for v in sec_ms:
				sum += v
			var pc_new := pc_sec
			var pc_new_draw := pc_sec_draw
			pc_sec = 0
			pc_sec_draw = 0
			pc_total += pc_new
			if t >= warm:
				pc_after_warm += pc_new
			var mem := _mem()
			var fs: Dictionary = RenderingServer.call("fellow_get_stats") if RenderingServer.has_method("fellow_get_stats") else {}
			rows.append({"t": snappedf(t, 0.01), "frames": n, "mean_ms": snappedf(sum / maxf(n, 1), 0.001),
				"p99_ms": snappedf(sorted_s[mini(n - 1, int(n * 0.99))], 0.001), "max_ms": snappedf(sorted_s[n - 1], 0.001),
				"gpu_ms": snappedf(sec_gpu / maxf(n, 1), 0.001), "render_cpu_ms": snappedf(sec_cpu / maxf(n, 1), 0.001),
				"static_mb": snappedf(mem["static_mem"] / 1048576.0, 0.01), "video_mb": snappedf(mem["video_mem_used"] / 1048576.0, 0.01),
				"texture_mb": snappedf(mem["texture_mem_used"] / 1048576.0, 0.01), "buffer_mb": snappedf(mem["buffer_mem_used"] / 1048576.0, 0.01),
				"objects": int(Performance.get_monitor(Performance.OBJECT_COUNT)), "nodes": int(Performance.get_monitor(Performance.OBJECT_NODE_COUNT)),
				"orphans": int(Performance.get_monitor(Performance.OBJECT_ORPHAN_NODE_COUNT)), "resources": int(Performance.get_monitor(Performance.OBJECT_RESOURCE_COUNT)),
				"pipelines": pc_new, "pipelines_draw": pc_new_draw, "pipeline_cache_mb": snappedf(fs.get("pipeline_cache_bytes", 0) / 1048576.0, 0.01),
				"state": state.duplicate()})
			sec_ms.clear()
			sec_gpu = 0.0
			sec_cpu = 0.0
	RenderingServer.viewport_set_measure_render_time(vrid, false)
	var measured := rows.filter(func(r): return r["t"] >= warm)
	var summary := {"minutes": minutes, "warmup_s": warm, "seconds": rows.size(), "flythrough_s": dur,
		"pipelines_compiled": pc_total, "pipelines_compiled_after_warmup": pc_after_warm, "pipelines_after_warmup_by_kind": pc_after_warm_by}
	if all_ms.size() > 0:
		var srt := all_ms.duplicate()
		srt.sort()
		var total := 0.0
		for v in all_ms:
			total += v
		var q := func(p: float) -> float: return snappedf(srt[mini(srt.size() - 1, int(srt.size() * p))], 0.001)
		var late := hitches.filter(func(h): return h["t"] >= warm)
		var span_min := maxf((minutes * 60.0 - warm) / 60.0, 1e-3)
		summary.merge({"frames": srt.size(), "fps_mean": snappedf(srt.size() / (total / 1000.0), 0.01), "frame_ms_mean": snappedf(total / srt.size(), 0.001),
			"frame_ms_p50": q.call(0.5), "frame_ms_p90": q.call(0.9), "frame_ms_p99": q.call(0.99), "frame_ms_p999": q.call(0.999), "frame_ms_max": snappedf(srt[srt.size() - 1], 0.001),
			"hitches": late.size(), "hitches_per_minute": snappedf(late.size() / span_min, 0.01), "hitches_during_warmup": hitches.size() - late.size(),
			"hitches_compiling_pipelines": late.filter(func(h): return h["pipelines"] > 0).size()})
	# Growth per hour after the warm-up: a least squares line through the per-second values.
	for key in ["static_mb", "video_mb", "texture_mb", "buffer_mb", "pipeline_cache_mb", "objects", "nodes", "orphans", "resources"]:
		if measured.size() < 10:
			break
		var sx := 0.0
		var sy := 0.0
		var sxx := 0.0
		var sxy := 0.0
		for r in measured:
			var x: float = r["t"]
			var y := float(r[key])
			sx += x
			sy += y
			sxx += x * x
			sxy += x * y
		var nn := float(measured.size())
		var slope := (nn * sxy - sx * sy) / maxf(nn * sxx - sx * sx, 1e-9)
		summary[key] = {"start": measured[0][key], "end": measured[measured.size() - 1][key], "min": measured.map(func(r): return r[key]).min(), "max": measured.map(func(r): return r[key]).max(), "per_hour": snappedf(slope * 3600.0, 0.01)}
	# The frame time by the scene's state (the weather) after the warm-up.
	var by_state := {}
	for r in measured:
		var k := str(r["state"].get("weather", ""))
		if not by_state.has(k):
			by_state[k] = [0.0, 0, 0.0]
		by_state[k][0] += r["mean_ms"] * r["frames"]
		by_state[k][1] += r["frames"]
		by_state[k][2] = maxf(by_state[k][2], r["p99_ms"])
	var per_state := {}
	for k in by_state:
		per_state[k] = {"frame_ms_mean": snappedf(by_state[k][0] / maxf(by_state[k][1], 1), 0.001), "seconds_p99_max_ms": by_state[k][2], "frames": by_state[k][1]}
	summary["by_weather"] = per_state
	var worst := hitches.duplicate()
	worst.sort_custom(func(a, b): return a["ms"] > b["ms"])
	result["soak"] = {"summary": summary, "worst_hitches": worst.slice(0, 40), "hitches": hitches.slice(0, 5000), "rows": rows}
	_log("soak done: %s" % JSON.stringify(summary))


func _run_physics() -> void:
	if not scene.has_method("physics_state_bytes"):
		_fail("mode physics needs the physics scene")
		return
	var ticks := int(args.get("ticks", "600"))
	var warm := int(args.get("physics_warm", "0"))
	var hash_every := int(args.get("hash_every", "30"))
	# --physics_dump=30,600: the state's floats at those ticks (multiples of hash_every) in the result.
	var dump_ticks := []
	for tk in str(args.get("physics_dump", "")).split(",", false):
		dump_ticks.append(int(tk))
	var states := {}
	for i in warm:
		await get_tree().physics_frame
	var keys := ["physics_ticks", "physics_sync_usec", "physics_process_usec", "physics_step_usec", "physics_end_usec"]
	var per_tick := {"physics_ms": [], "frame_ms": [], "sync_ms": [], "process_ms": [], "step_ms": [], "end_ms": []}
	var hashes := []
	var prev := _fellow_stats()
	var first := prev
	var last := Time.get_ticks_usec()
	var t0 := last
	for i in ticks:
		await get_tree().process_frame # one frame: one physics tick, then the frame's processing and drawing
		var now := Time.get_ticks_usec()
		per_tick["frame_ms"].append((now - last) / 1000.0)
		last = now
		var fs := _fellow_stats()
		if fs.has("physics_ticks"):
			var d := {}
			for k in ["sync", "process", "step", "end"]:
				d[k] = (fs.get("physics_%s_usec" % k, 0) - prev.get("physics_%s_usec" % k, 0)) / 1000.0
				per_tick[k + "_ms"].append(d[k])
			per_tick["physics_ms"].append(d["sync"] + d["process"] + d["step"] + d["end"])
			prev = fs
		if hash_every > 0 and (i + 1) % hash_every == 0:
			var ctx := HashingContext.new()
			ctx.start(HashingContext.HASH_SHA256)
			var state_bytes: PackedByteArray = scene.physics_state_bytes()
			ctx.update(state_bytes)
			hashes.append([i + 1, ctx.finish().hex_encode()])
			if dump_ticks.has(i + 1):
				# The state itself (for the fast mode's deviation from stock), as floats.
				states[str(i + 1)] = Array(state_bytes.to_float32_array())
			last = Time.get_ticks_usec() # the hash is not the frame's
	var wall := (Time.get_ticks_usec() - t0) / 1e6
	var summary := {}
	for k in per_tick.keys():
		var a: Array = per_tick[k]
		if a.is_empty():
			continue
		var s := a.duplicate()
		s.sort()
		var total := 0.0
		for x in a:
			total += x
		summary[k] = {"mean": total / a.size(), "p50": s[s.size() / 2], "p95": s[int(s.size() * 0.95)], "max": s[s.size() - 1], "total": total}
	# The engines' step by phase (FellowEngine counters), ms per tick over the measured ticks.
	var phases := {}
	var fs_end := _fellow_stats()
	for k in fs_end.keys():
		var ks := str(k)
		if (ks.begins_with("physics_godot_") or ks.begins_with("physics_jolt_")) and ks.ends_with("_usec"):
			phases[ks.trim_prefix("physics_").trim_suffix("_usec")] = (fs_end[k] - first.get(k, 0)) / 1000.0 / maxi(1, ticks)
	result["physics"] = {"ticks": ticks, "warm": warm, "wall_s": wall, "summary": summary, "per_tick": per_tick, "hashes": hashes, "phases_ms": phases, "states": states,
		"counters": scene.physics_counters(), "engine": ProjectSettings.get_setting("physics/3d/physics_engine"),
		"threads": OS.get_processor_count()}
	_log("physics: %d ticks, frame %.3f ms, physics %.3f ms/tick (step %.3f, sync %.3f, process %.3f), final hash %s" % [ticks,
		summary["frame_ms"]["mean"], summary.get("physics_ms", {}).get("mean", -1.0), summary.get("step_ms", {}).get("mean", -1.0), summary.get("sync_ms", {}).get("mean", -1.0),
		summary.get("process_ms", {}).get("mean", -1.0), hashes[-1][1] if hashes.size() else "-"])


## Diagnostic (lavapipe determinism): one fixed camera, then --repeat frames saved one after another.
func _run_repeat() -> void:
	var settle := int(args.get("settle", "30"))
	var n := int(args.get("repeat", "8"))
	var stem := _file_stem()
	var k: String = _selected(scene.fixed_cameras.keys(), "cameras")[0]
	var c: Dictionary = scene.fixed_cameras[k]
	scene.set_time(c.get("time", 0.0))
	scene.set_camera_pose(c["pos"], c["target"], c.get("fov", 60.0))
	for i in range(settle):
		await get_tree().process_frame
	var files := []
	var per_frame := []
	var keys := str(args.get("keys", "pipeline_ubershader_draws")).split("+", false)
	var prev := _fellow_stats()
	for r in range(n):
		await get_tree().process_frame
		await _post_draw()
		var p := out_dir.path_join("%s_%s_r%02d.png" % [stem, k, r])
		_save_frame(p)
		files.append(p.get_file())
		var now := _fellow_stats()
		var row := []
		for key in keys:
			row.append(now.get(key, 0) - prev.get(key, 0))
		per_frame.append(row)
		prev = now
	print("[repeat] keys ", keys, " per frame ", per_frame)
	result["files"] = files


func _run_capture() -> void:
	# --freeze_exposure=1: same exposure handling as the temporal/reference modes (auto exposure off), so the captures
	# can be compared with the accumulated ground truth. Default captures keep auto exposure (what a player sees).
	if args.get("freeze_exposure", "0") == "1":
		_freeze_exposure()
	# --debug_draw=<n> (milestone 331): the viewport's debug draw (16: SDFGI's voxel light, 17: its probes).
	if args.has("debug_draw"):
		get_viewport().debug_draw = int(args["debug_draw"]) as Viewport.DebugDraw
	var settle := int(args.get("settle", "96"))
	var files := []
	var stem := _file_stem()
	var cams := _selected(scene.fixed_cameras.keys(), "cameras")
	# --streaming_prepass=<frames>: every camera visited for that many frames before the captures (with streaming or
	# without: the same frames), so that texture streaming has loaded what the captures need before they start.
	var prepass := int(args.get("streaming_prepass", "0"))
	if prepass > 0:
		for k in cams:
			var c: Dictionary = scene.fixed_cameras[k]
			scene.set_time(c.get("time", 0.0))
			scene.set_camera_pose(c["pos"], c["target"], c.get("fov", 60.0))
			for i in range(prepass):
				await get_tree().process_frame
	for k in cams:
		var c: Dictionary = scene.fixed_cameras[k]
		scene.set_time(c.get("time", 0.0))
		scene.set_camera_pose(c["pos"], c["target"], c.get("fov", 60.0))
		_stamp_snow()
		var strike_at := settle - int(args.get("weather_lightning_flash", "0"))
		for i in range(settle):
			if lightning and i == strike_at and strike_at < settle:
				_strike_in_view()
			await get_tree().process_frame
		# --streaming_fixed_wait=<n>: exactly n frames for texture streaming, then the settle frames again, with streaming
		# or without (the same frame count, so the same jitter phase and history: an A/B comparison); otherwise wait
		# until streaming has settled (no extra frames without it).
		await _wait_world_streaming()
		var fixed_wait := int(args.get("streaming_fixed_wait", "0"))
		if fixed_wait > 0:
			for i in range(fixed_wait):
				await get_tree().process_frame
			var tsw := _texture_streaming_info()
			if not tsw.is_empty() and not (int(tsw.get("pending", 1)) == 0 and int(tsw.get("jobs", 1)) == 0):
				result["texture_streaming_unsettled"] = int(result.get("texture_streaming_unsettled", 0)) + 1
			for i in range(settle):
				await get_tree().process_frame
		elif await _wait_texture_streaming():
			for i in range(settle):
				await get_tree().process_frame
		await _post_draw()
		var p := out_dir.path_join("%s_%s.png" % [stem, k])
		_save_frame(p)
		files.append(p.get_file())
		if not result.has("camera_mem"):
			result["camera_mem"] = {}
		result["camera_mem"][k] = _mem()
		var tsi := _texture_streaming_info()
		if not tsi.is_empty():
			if not result.has("texture_streaming"):
				result["texture_streaming"] = {}
			result["texture_streaming"][k] = tsi
			result["texture_streaming"][k]["texture_mem_used"] = RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_TEXTURE_MEM_USED)
	# Optional: frames sampled along the flythrough (to review camera paths / coverage).
	var pathshots := int(args.get("pathshots", "0"))
	if pathshots > 0 and scene.flythrough:
		var dur: float = scene.flythrough.duration()
		for i in range(pathshots):
			var t := dur * i / pathshots
			for f in range(30):
				_pose_at(t)
				await get_tree().process_frame
			await _post_draw()
			var p := out_dir.path_join("%s_path%02d.png" % [stem, i])
			_save_frame(p)
			files.append(p.get_file())
	if args.get("hdr", "0") == "1":
		# Linear, pre-tonemap HDR: HDR 2D viewport + linear tonemapper at exposure 1, glow off.
		vp.use_hdr_2d = true
		scene.env.tonemap_mode = Environment.TONE_MAPPER_LINEAR
		scene.env.tonemap_exposure = 1.0
		scene.env.glow_enabled = false
		scene.env.adjustment_enabled = false
		for k in cams:
			var c: Dictionary = scene.fixed_cameras[k]
			scene.set_time(c.get("time", 0.0))
			scene.set_camera_pose(c["pos"], c["target"], c.get("fov", 60.0))
			for i in range(settle):
				await get_tree().process_frame
			await _post_draw()
			var p := out_dir.path_join("%s_%s.exr" % [stem, k])
			_save_frame(p, true)
			files.append(p.get_file())
	result["files"] = files


## A deterministic lens dirt mask: a few hundred soft specks of varying size and brightness, and a few large smudges.
func _make_dirt_map() -> ImageTexture:
	var w := 480
	var h := 270
	var img := Image.create_empty(w, h, false, Image.FORMAT_RGBF)
	var rng := RandomNumberGenerator.new()
	rng.seed = 1811
	var acc := PackedFloat32Array()
	acc.resize(w * h)
	var blobs := []
	for i in range(260):
		blobs.append([rng.randf() * w, rng.randf() * h, rng.randf_range(1.5, 7.0), rng.randf_range(0.2, 1.0)])
	for i in range(7):
		blobs.append([rng.randf() * w, rng.randf() * h, rng.randf_range(25.0, 60.0), rng.randf_range(0.15, 0.35)])
	for b in blobs:
		var r: float = b[2]
		for y in range(maxi(0, int(b[1] - r)), mini(h, int(b[1] + r) + 1)):
			for x in range(maxi(0, int(b[0] - r)), mini(w, int(b[0] + r) + 1)):
				var d := Vector2(x - b[0], y - b[1]).length() / r
				if d < 1.0:
					acc[y * w + x] += b[3] * (1.0 - d * d)
	for y in range(h):
		for x in range(w):
			var v := minf(acc[y * w + x], 1.5)
			img.set_pixel(x, y, Color(v, v * 0.97, v * 0.92))
	return ImageTexture.create_from_image(img)


## Temporal sequences and their ground truth must see the same exposure: auto exposure adapts per rendered
## frame, and reference mode renders many sub-frames per output frame, so it is disabled for both modes.
# Footprints and ruts in the snow along the polylines of --weather_snow_footprints / --weather_snow_ruts (the tracks
# live in a window around the camera: stamped again whenever the camera jumps).
func _stamp_snow() -> void:
	if not snow_node:
		return
	var rng := RandomNumberGenerator.new()
	rng.seed = 130
	for spec in str(args.get("weather_snow_footprints", "")).split("|", false):
		var pts := _polyline(spec)
		var left := true
		var carry := 0.0
		for i in range(pts.size() - 1):
			var a: Vector2 = pts[i]
			var b: Vector2 = pts[i + 1]
			var d := (b - a).length()
			if d < 0.01:
				continue
			var dir := (b - a) / d
			var s := carry
			while s < d:
				var f := dir.rotated(rng.randf_range(-0.15, 0.15) + (0.08 if left else -0.08))
				var c := a + dir * s + Vector2(-dir.y, dir.x) * (0.12 if left else -0.12)
				snow_node.stamp(Vector3(c.x - f.x * 0.09, 0, c.y - f.y * 0.09), Vector3(c.x + f.x * 0.09, 0, c.y + f.y * 0.09), 0.055)
				left = not left
				s += 0.72 + rng.randf_range(-0.04, 0.04)
			carry = s - d
	for spec in str(args.get("weather_snow_ruts", "")).split("|", false):
		var pts := _polyline(spec)
		for i in range(pts.size() - 1):
			var a: Vector2 = pts[i]
			var b: Vector2 = pts[i + 1]
			var n := (b - a).normalized()
			n = Vector2(-n.y, n.x) * 0.75
			for side in [-1.0, 1.0]:
				var o: Vector2 = n * side
				snow_node.stamp(Vector3(a.x + o.x, 0, a.y + o.y), Vector3(b.x + o.x, 0, b.y + o.y), 0.09, snow_node.snow_depth * 1.2)


func _polyline(p_spec: String) -> Array:
	var pts := []
	for p in p_spec.split(";", false):
		var v := p.split_floats(",")
		if v.size() >= 2:
			pts.append(Vector2(v[0], v[1]))
	return pts


# A lightning strike in the current camera's view, --weather_lightning_turn degrees right of its centre.
func _strike_in_view() -> void:
	var cam := get_viewport().get_camera_3d()
	var az := -1000.0
	if cam:
		var fwd := -cam.global_basis.z
		az = rad_to_deg(atan2(fwd.z, fwd.x)) + float(args.get("weather_lightning_turn", "15"))
	lightning.strike(float(args.get("weather_lightning_distance", "1200")), az)


func _freeze_exposure() -> void:
	if args.get("keep_exposure", "0") == "1":  # showcase loops: the exposure as in the stills
		return
	if scene.cam_attr and scene.cam_attr.auto_exposure_enabled:
		scene.cam_attr.auto_exposure_enabled = false
		result["auto_exposure_disabled_for_mode"] = true


func _run_temporal(jittered_reference: bool) -> void:
	_freeze_exposure()
	var files := {}
	var stem := _file_stem()
	var pre_roll := int(args.get("preroll", "32"))
	var pipeline_settle := int(args.get("pipeline_settle", "0"))
	var compile_info := {}
	for sname in _selected(scene.temporal_seqs.keys(), "seqs"):
		var s: Dictionary = scene.temporal_seqs[sname]
		var path = s["path"]
		var start: float = s["start"]
		var nframes: int = s["frames"]
		var lst := []
		var settle_frames := 0
		if pipeline_settle > 0:
			# Render the sequence's first pose until no pipeline has compiled for pipeline_settle frames.
			var t0 := start - pre_roll * DT
			scene.set_time(t0)
			scene.apply_path_sample(path.sample(t0 - start))
			var quiet := 0
			var last := _pipeline_compilations()
			var deadline := Time.get_ticks_msec() + 20000
			while quiet < pipeline_settle and Time.get_ticks_msec() < deadline:
				await get_tree().process_frame
				settle_frames += 1
				var now := _pipeline_compilations()
				quiet = quiet + 1 if now == last else 0
				last = now
		if args.get("temporal_warm", "0") == "1":
			for i in range(pre_roll + nframes):
				var tw := start + (i - pre_roll) * DT
				scene.set_time(tw)
				scene.apply_path_sample(path.sample(tw - start))
				await get_tree().process_frame
			# Let the last compilations finish before the captured run.
			var quiet_w := 0
			var last_w := _pipeline_compilations()
			var deadline_w := Time.get_ticks_msec() + 20000
			while quiet_w < 30 and Time.get_ticks_msec() < deadline_w:
				await get_tree().process_frame
				var now_w := _pipeline_compilations()
				quiet_w = quiet_w + 1 if now_w == last_w else 0
				last_w = now_w
		# TAA's jitter phase (the frame number modulo 16) aligned before the pre-roll: the waits above end after a number of
		# frames that depends on when compilations finish, and two runs would otherwise capture with different jitter.
		# --align_jitter=0: off.
		if args.get("align_jitter", "1") == "1":
			while Engine.get_frames_drawn() % 16 != 0:
				await get_tree().process_frame
		var pc_start := _pipeline_compilations()
		var frames_at_preroll := Engine.get_frames_drawn()
		if weather_node and args.has("weather_cycle"):
			# Each sequence starts in the first weather, on the ground it left at the start.
			weather_node.set_weather(maxi(WEATHERS.find(str(args["weather"])), 0), 0.0)
			_weather_custom()
			var wr = weather_node.get_rain_node()
			if wr and weather_ground.size() == 5:
				wr.wetness = weather_ground[0]
				wr.snow = weather_ground[1]
				wr.freeze = weather_ground[2]
				wr.frost = weather_ground[3]
				wr.slush = weather_ground[4]
		if snow_node:
			# The tracks around the sequence's first pose.
			scene.set_time(start - pre_roll * DT)
			scene.apply_path_sample(path.sample(-pre_roll * DT))
			_stamp_snow()
		# Pre-roll: run the sequence backwards in time so TAA history is "in motion" when capture starts.
		for i in range(pre_roll):
			var t := start + (i - pre_roll) * DT
			scene.set_time(t)
			scene.apply_path_sample(path.sample(t - start))
			await get_tree().process_frame
		var strike_frames := []
		for x in str(args.get("weather_lightning_frames", "")).split(",", false):
			strike_frames.append(int(x))
		# --weather_cycle=<w>@<frame>[@<s>];...: the weather turns to w at that frame of the sequence, over s seconds (3).
		var cycle := {}
		for spec in str(args.get("weather_cycle", "")).split(";", false):
			var parts := spec.split("@")
			if parts.size() >= 2:
				cycle[int(parts[1])] = [maxi(WEATHERS.find(parts[0]), 0), float(parts[2]) if parts.size() >= 3 else 3.0]
		for f in range(nframes):
			var t := start + f * DT
			scene.set_time(t)
			scene.apply_path_sample(path.sample(t - start))
			if weather_node and cycle.has(f):
				weather_node.set_weather(cycle[f][0], cycle[f][1])
			if lightning and f in strike_frames:
				_strike_in_view()
			await get_tree().process_frame
			await _post_draw()
			if f % maxi(int(args.get("seq_every", "1")), 1) != 0:
				continue
			var p := out_dir.path_join("%s_seq-%s_f%03d.png" % [stem, sname, f])
			_save_frame(p)
			lst.append(p.get_file())
		files[sname] = lst
		compile_info[sname] = {"settle_frames": settle_frames, "frames_drawn_at_preroll": frames_at_preroll, "during_sequence": _dict_sub(_pipeline_compilations(), pc_start)}
	result["files"] = files
	result["temporal_pipeline_compilations"] = compile_info


## Ground-truth-style reference: every output frame = average of N sub-pixel jittered renders
## (averaging is done offline by benchmarks/tools/accumulate.py). Intended with preset "reference_ssaa"
## (2x2 SSAA + 8x MSAA, TAA off). Scene time is frozen per output frame while jittering.
func _run_reference() -> void:
	_freeze_exposure()
	var jit := int(args.get("jitter", "16"))
	var files := {}
	var stem := _file_stem()
	var h: float = result["resolution"][1]
	var targets := []
	for k in _selected(scene.fixed_cameras.keys(), "cameras"):
		var c: Dictionary = scene.fixed_cameras[k]
		targets.append({"name": "cam-" + k, "time": c.get("time", 0.0), "pose": [c["pos"], c["target"], c.get("fov", 60.0)]})
	if args.get("seqs", "") != "":
		for sname in _selected(scene.temporal_seqs.keys(), "seqs"):
			var s: Dictionary = scene.temporal_seqs[sname]
			var step := int(args.get("seq_step", "1"))
			for f in range(0, s["frames"], step):
				targets.append({"name": "seq-%s_f%03d" % [sname, f], "time": s["start"] + f * DT, "seq": s, "seq_t": f * DT})
	for tg in targets:
		scene.set_time(tg["time"])
		if tg.has("seq"):
			scene.apply_path_sample(tg["seq"]["path"].sample(tg["seq_t"]))
		else:
			scene.set_camera_pose(tg["pose"][0], tg["pose"][1], tg["pose"][2])
		var fov: float = scene.camera.fov
		var near: float = scene.camera.near
		var far: float = scene.camera.far
		var xf: Transform3D = scene.camera.global_transform
		var size := 2.0 * near * tan(deg_to_rad(fov) * 0.5)
		var lst := []
		for j in range(jit):
			var jx := _halton(j + 1, 2) - 0.5
			var jy := _halton(j + 1, 3) - 0.5
			scene.camera.set_frustum(size, Vector2(jx, jy) * (size / h), near, far)
			scene.camera.global_transform = xf
			# Let shadows / screen-space effects (SSIL and SSR reproject the previous frame) settle on the new
			# projection: more frames after a pose change (first jitter), fewer between sub-pixel jitters.
			var settle := int(args.get("ref_settle_first", "3")) if j == 0 else int(args.get("ref_settle", "3"))
			for i in range(settle):
				await get_tree().process_frame
			await _post_draw()
			var p := out_dir.path_join("%s_ref-%s_j%02d.png" % [stem, tg["name"], j])
			_save_frame(p)
			lst.append(p.get_file())
		scene.camera.set_perspective(fov, near, far)
		files[tg["name"]] = lst
	result["files"] = files
	result["jitter_samples"] = jit


func _halton(i: int, b: int) -> float:
	var f := 1.0
	var r := 0.0
	while i > 0:
		f /= b
		r += f * (i % b)
		i = i / b
	return r


# ---------------------------------------------------------------- ablation (bottleneck sizing only)

## Removes parts of the scene for a sizing profile (never used for image comparisons): "omni", "spot", "sun" hide those
## lights, "pos_shadows" disables the shadows of omni and spot lights, "probes" hides reflection probes, "decals" hides
## decals. Returns the number of nodes changed per item (recorded in the results).
func _ablate(items: PackedStringArray) -> Dictionary:
	var changed := {}
	for it in items:
		changed[it] = 0
	var stack: Array = [scene]
	while not stack.is_empty():
		var n: Node = stack.pop_back()
		for c in n.get_children():
			stack.append(c)
		if n is OmniLight3D and changed.has("omni") or n is SpotLight3D and changed.has("spot") or n is DirectionalLight3D and changed.has("sun") or n is ReflectionProbe and changed.has("probes") or n is Decal and changed.has("decals"):
			var key := "omni" if n is OmniLight3D else "spot" if n is SpotLight3D else "sun" if n is DirectionalLight3D else "probes" if n is ReflectionProbe else "decals"
			if (n as Node3D).visible:
				(n as Node3D).visible = false
				changed[key] += 1
		elif (n is OmniLight3D or n is SpotLight3D) and changed.has("pos_shadows") and (n as Light3D).shadow_enabled:
			(n as Light3D).shadow_enabled = false
			changed["pos_shadows"] += 1
	return changed


# ---------------------------------------------------------------- geometry dump (offline analysis)

## Writes the scene's mesh geometry in world space for offline analysis (benchmarks/tools/occlusion_geodump.py):
## <out>/<scene>_geodump_pos.f32 (float32 x, y, z per vertex, world space), _idx.u32 (int32, 3 per triangle,
## surface-local vertex indices) and, in the result json, per instance surface: base_vertex, vertex_count,
## first_index, triangle count, material transparency; the visible omni and spot lights; the camera flythrough sampled
## every 0.5 s, the fixed cameras and the camera's near/far. Mesh instances only (MultiMesh instances are listed with
## their instance count but not expanded).
func _run_geodump() -> void:
	var pos := PackedByteArray()
	var idx := PackedByteArray()
	var surfaces := []
	var multimeshes := []
	var lights := []
	var stack: Array = [scene]
	while not stack.is_empty():
		var n: Node = stack.pop_back()
		for c in n.get_children():
			stack.append(c)
		if n is MultiMeshInstance3D and (n as MultiMeshInstance3D).multimesh:
			multimeshes.append({"name": str(n.get_path()), "instances": (n as MultiMeshInstance3D).multimesh.instance_count})
		if (n is OmniLight3D or n is SpotLight3D) and (n as Light3D).is_visible_in_tree():
			var lx := (n as Light3D).global_transform
			var ld := {"name": str(n.get_path()), "type": "omni" if n is OmniLight3D else "spot", "position": [lx.origin.x, lx.origin.y, lx.origin.z], "direction": [-lx.basis.z.x, -lx.basis.z.y, -lx.basis.z.z], "energy": (n as Light3D).light_energy, "shadow": (n as Light3D).shadow_enabled, "size": (n as Light3D).light_size}
			if n is OmniLight3D:
				ld["range"] = (n as OmniLight3D).omni_range
			else:
				ld["range"] = (n as SpotLight3D).spot_range
				ld["angle"] = (n as SpotLight3D).spot_angle
			lights.append(ld)
		if not (n is MeshInstance3D) or (n as MeshInstance3D).mesh == null or not (n as MeshInstance3D).is_visible_in_tree():
			continue
		var mi := n as MeshInstance3D
		var xf := mi.global_transform
		for si in mi.mesh.get_surface_count():
			# Only ArrayMesh exposes the primitive type; PrimitiveMesh surfaces are always triangles.
			if mi.mesh is ArrayMesh and (mi.mesh as ArrayMesh).surface_get_primitive_type(si) != Mesh.PRIMITIVE_TRIANGLES:
				continue
			var arrays := mi.mesh.surface_get_arrays(si)
			var v: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
			var ind = arrays[Mesh.ARRAY_INDEX]
			if v.is_empty():
				continue
			# Bulk operations only (Bistro has millions of vertices).
			var base := pos.size() / 12
			var first := idx.size() / 4
			pos.append_array((xf * v).to_byte_array())
			if ind == null or (ind as PackedInt32Array).is_empty():
				var seq := PackedInt32Array()
				seq.resize(v.size())
				for k in v.size():
					seq[k] = k
				idx.append_array(seq.to_byte_array())
			else:
				idx.append_array((ind as PackedInt32Array).to_byte_array())
			var m := mi.get_active_material(si)
			var transparency := -1 # BaseMaterial3D.Transparency; -1: no material or not a BaseMaterial3D.
			if m is BaseMaterial3D:
				transparency = (m as BaseMaterial3D).transparency
			var blend := transparency == BaseMaterial3D.TRANSPARENCY_ALPHA or transparency == BaseMaterial3D.TRANSPARENCY_ALPHA_DEPTH_PRE_PASS
			surfaces.append({"name": str(mi.get_path()), "surface": si, "base_vertex": base, "vertex_count": v.size(), "first_index": first, "tris": (idx.size() / 4 - first) / 3, "blend": blend, "transparency": transparency, "material": m.get_class() if m else ""})
	var stem := out_dir.path_join("%s_geodump" % result["scene"])
	var f := FileAccess.open(stem + "_pos.f32", FileAccess.WRITE)
	f.store_buffer(pos)
	f.close()
	f = FileAccess.open(stem + "_idx.u32", FileAccess.WRITE)
	f.store_buffer(idx)
	f.close()
	var fly := []
	var t := 0.0
	while t <= scene.flythrough.duration() + 1e-6:
		var d: Dictionary = scene.flythrough.sample(t)
		var cx: Transform3D = d["xform"]
		fly.append({"t": t, "origin": [cx.origin.x, cx.origin.y, cx.origin.z], "forward": [-cx.basis.z.x, -cx.basis.z.y, -cx.basis.z.z], "up": [cx.basis.y.x, cx.basis.y.y, cx.basis.y.z], "fov": d["fov"]})
		t += 0.5
	result["geodump"] = {"surfaces": surfaces, "multimeshes": multimeshes, "vertices": pos.size() / 12, "triangles": idx.size() / 12, "flythrough": fly, "fixed_cameras": scene.describe()["fixed_cameras"], "near": scene.camera.near, "far": scene.camera.far, "lights": lights}
	_log("geodump: %d surfaces, %d vertices, %d triangles, %d positional lights" % [surfaces.size(), pos.size() / 12, idx.size() / 12, lights.size()])


# ---------------------------------------------------------------- output

func _finish() -> void:
	finished = true
	result["total_runtime_s"] = (Time.get_ticks_usec() - t_start_usec) / 1e6
	var fst := _fellow_stats()
	if not fst.is_empty():
		result["fellow_stats_process_total"] = fst
	var r: Array = result.get("resolution", [0, 0])
	var fname := "%s_%s_%s_%dx%d_run%d.json" % [result["scene"], result["mode"], result.get("tag", "x"), r[0], r[1], result["run"]]
	var f := FileAccess.open(out_dir.path_join(fname), FileAccess.WRITE)
	f.store_string(JSON.stringify(result, "", false))
	f.close()
	print("[FellowBench] wrote ", out_dir.path_join(fname))
	get_tree().quit(0 if result.get("valid", false) else 3)


func _fail(msg: String) -> void:
	push_error("[FellowBench] " + msg)
	result["valid"] = false
	result["error"] = msg
	var f := FileAccess.open(out_dir.path_join("error_%s.json" % args.get("scene", "x")), FileAccess.WRITE)
	if f:
		f.store_string(JSON.stringify(result))
		f.close()
	get_tree().quit(2)


## frame_post_draw is never emitted by the headless display server (used for script CI only).
# --weather_coverage / --weather_temperature: the weather made custom at once (no transition).
func _weather_custom() -> void:
	if weather_node == null:
		return
	var tt: float = weather_node.transition_time
	weather_node.transition_time = 0.0
	if args.has("weather_coverage"):
		weather_node.cloud_coverage = float(args["weather_coverage"])
	if args.has("weather_temperature"):
		weather_node.temperature = float(args["weather_temperature"])
	weather_node.transition_time = tt

func _post_draw() -> void:
	if DisplayServer.get_name() == "headless":
		await get_tree().process_frame
	else:
		await RenderingServer.frame_post_draw


func _log(msg: String) -> void:
	print("[FellowBench %8.3f s] %s" % [(Time.get_ticks_usec() - t_start_usec) / 1e6, msg])


func _parse_args(a: PackedStringArray) -> Dictionary:
	var d := {}
	for s in a:
		if s.begins_with("--"):
			var kv := s.substr(2).split("=", true, 1)
			d[kv[0]] = kv[1] if kv.size() > 1 else "1"
	return d


func _parse_res(s: String) -> Vector2i:
	var p := s.split("x")
	if p.size() == 2:
		return Vector2i(p[0].to_int(), p[1].to_int())
	return Vector2i.ZERO
