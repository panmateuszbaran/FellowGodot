extends Node3D
## Decision 0496's large-world case in miniature: 48 objects whose materials differ in the features that make Godot
## compile a shader of their own (normal map, emission, rim, clearcoat, anisotropy, backlight, transparency, vertex
## colour, triplanar mapping, detail), as a big level has; the camera sees two of them. Godot asks for every surface's
## ubershader in every pass as the scene is set up; the first frame needs a few. A node script: load it as the scene.


func _ready() -> void:
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color(0.3, 0.35, 0.45)
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color(0.5, 0.5, 0.55)
	add_child(env)
	var sun := DirectionalLight3D.new()
	sun.shadow_enabled = true
	sun.rotation_degrees = Vector3(-50, 30, 0)
	add_child(sun)
	var omni := OmniLight3D.new()
	omni.shadow_enabled = true
	omni.position = Vector3(0, 2, 1)
	add_child(omni)
	var cam := Camera3D.new()
	cam.position = Vector3(0, 1.5, 4)
	cam.look_at_from_position(cam.position, Vector3(0, 0.5, 0))
	add_child(cam)
	var noise := NoiseTexture2D.new()
	noise.width = 64
	noise.height = 64
	noise.noise = FastNoiseLite.new()
	noise.as_normal_map = true
	# In view: a floor and one box.
	var floor_mi := MeshInstance3D.new()
	floor_mi.mesh = PlaneMesh.new()
	(floor_mi.mesh as PlaneMesh).size = Vector2(8, 8)
	floor_mi.material_override = StandardMaterial3D.new()
	add_child(floor_mi)
	var box := MeshInstance3D.new()
	box.mesh = BoxMesh.new()
	box.position = Vector3(0, 0.5, 0)
	var bm := StandardMaterial3D.new()
	bm.albedo_color = Color(0.8, 0.3, 0.2)
	box.material_override = bm
	add_child(box)
	# Out of view, behind the camera: the rest of the "level".
	for i in 48:
		var m := StandardMaterial3D.new()
		m.albedo_color = Color.from_hsv(i / 48.0, 0.6, 0.8)
		if i & 1:
			m.normal_enabled = true
			m.normal_texture = noise
		if i & 2:
			m.emission_enabled = true
			m.emission = Color(0.2, 0.1, 0.0)
		if i & 4:
			m.rim_enabled = true
		if i & 8:
			m.clearcoat_enabled = true
		if i & 16:
			m.anisotropy_enabled = true
		if i & 32:
			m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
			m.albedo_color.a = 0.6
		if i % 3 == 0:
			m.vertex_color_use_as_albedo = true
		if i % 5 == 0:
			m.uv1_triplanar = true
		if i % 7 == 0:
			m.backlight_enabled = true
		var mi := MeshInstance3D.new()
		mi.mesh = SphereMesh.new() if i % 2 == 0 else BoxMesh.new()
		mi.material_override = m
		mi.position = Vector3((i % 8) * 1.5 - 5.0, 0.5, 30.0 + float(i / 8) * 1.5)
		add_child(mi)
