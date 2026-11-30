extends SceneTree
## FellowEngine milestone 295 (decisions 0436, 0439): the ingredients of the brazier's rain view's lost GPU in a small
## scene, for the Khronos validation layer where the showcase itself is too large (the cloud's 7 GB) — a soft-shadowed
## omni light (the osteria chandelier's: 0.84 m), the brazier's gas (scripts/rooftops_fire.gd) in rain and wind, SDFGI,
## volumetric fog, a room for the light; the showcase's project settings.
##   godot --path showcase --gpu-validation --fixed-fps 60 --quit-after 90 -s res://tools/lost_gpu_repro.gd \
##       [-- --no_sdfgi --no_fog --no_sky --no_omni --no_gas]
## On lavapipe (synchronization and core validation, 90 frames): no synchronization hazard; core validation found two
## invalid uses in stock SDFGI (decision 0439), fixed.


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	var scene := Node3D.new()
	scene.name = "LostGPURepro"
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR if "--no_sky" in args else Environment.BG_SKY
	env.sky = Sky.new()
	env.sky.sky_material = ProceduralSkyMaterial.new()
	env.tonemap_mode = Environment.TONE_MAPPER_ACES
	env.sdfgi_enabled = not ("--no_sdfgi" in args)
	env.fog_enabled = true
	env.volumetric_fog_enabled = not ("--no_fog" in args)
	env.volumetric_fog_density = 0.0012 # (the storm's)
	var we := WorldEnvironment.new()
	we.environment = env
	scene.add_child(we)
	var sun := DirectionalLight3D.new()
	sun.name = "Sun"
	sun.rotation_degrees = Vector3(-50, 30, 0)
	sun.light_energy = 0.3
	sun.shadow_enabled = true
	scene.add_child(sun)
	var ground := MeshInstance3D.new()
	var pm := PlaneMesh.new()
	pm.size = Vector2(40, 40)
	ground.mesh = pm
	scene.add_child(ground)
	# A room open to the camera, the light inside it (the osteria's chandelier is behind walls, out of the view).
	for b in [[Vector3(5, 1.5, -2), Vector3(4, 3, 0.2)], [Vector3(3, 1.5, 0), Vector3(0.2, 3, 4)], [Vector3(7, 1.5, 0), Vector3(0.2, 3, 4)], [Vector3(5, 3.1, 0), Vector3(4.2, 0.2, 4.2)]]:
		var mi := MeshInstance3D.new()
		var bm := BoxMesh.new()
		bm.size = b[1]
		mi.mesh = bm
		mi.position = b[0]
		scene.add_child(mi)
	if not ("--no_omni" in args):
		var omni := OmniLight3D.new()
		omni.light_color = Color(1.0, 0.68, 0.38)
		omni.light_energy = 1.3
		omni.omni_range = 7.5
		omni.omni_attenuation = 1.3
		omni.shadow_enabled = true
		omni.light_size = 0.84
		omni.position = Vector3(5, 2.6, 0)
		scene.add_child(omni)
	var rain: Node = ClassDB.instantiate("FellowRain3D")
	rain.name = "Rain"
	rain.set("rain", 0.6)
	rain.set("wetness", 1.0)
	scene.add_child(rain)
	var wind: Node = ClassDB.instantiate("FellowWind3D")
	wind.name = "Wind"
	scene.add_child(wind)
	var cam := Camera3D.new()
	cam.look_at_from_position(Vector3(0, 2.0, 7.0), Vector3(1.5, 1.2, 0))
	cam.current = true
	scene.add_child(cam)
	root.add_child(scene)
	current_scene = scene
	if not ("--no_gas" in args):
		var brazier := Node3D.new() # (after the rain and the wind: it finds them by name in the current scene)
		brazier.name = "Brazier"
		brazier.set_script(load("res://scripts/rooftops_fire.gd"))
		scene.add_child(brazier)
