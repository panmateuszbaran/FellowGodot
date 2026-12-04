extends Node3D
## FellowEngine's image regression suite: a sun's light function (milestone 321, decision 0473) — a DirectionalLight3D
## with its shadow and a FellowLightFunction3D whose texture is a seamless cellular NoiseTexture2D repeated every 6 m
## over the light's plane: a canopy's dappled shadow over a floor, a few posts and a wall, the posts' own shadows in it.


func _box(p_mat: Material, p_pos: Vector3, p_size: Vector3) -> void:
	var mi := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = p_size
	mi.mesh = bm
	mi.material_override = p_mat
	mi.position = p_pos
	add_child(mi)


func _ready() -> void:
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0.35, 0.45, 0.6)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.25, 0.3, 0.38)
	env.ambient_light_energy = 0.6
	env.tonemap_mode = Environment.TONE_MAPPER_AGX
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)

	var ground := StandardMaterial3D.new()
	ground.albedo_color = Color(0.55, 0.5, 0.4)
	ground.roughness = 0.95
	_box(ground, Vector3(0, -0.05, 0), Vector3(30, 0.1, 30))
	var stone := StandardMaterial3D.new()
	stone.albedo_color = Color(0.7, 0.68, 0.64)
	stone.roughness = 0.85
	_box(stone, Vector3(0, 1.5, -4.0), Vector3(12, 3, 0.3))
	for i in 4:
		_box(stone, Vector3(-4.5 + i * 3.0, 1.0, -1.0 + (i % 2) * 1.5), Vector3(0.4, 2.0, 0.4))

	var sun := DirectionalLight3D.new()
	sun.rotation = Vector3(deg_to_rad(-55.0), deg_to_rad(25.0), 0)
	sun.light_energy = 1.6
	sun.shadow_enabled = true
	add_child(sun)

	var noise := FastNoiseLite.new()
	noise.noise_type = FastNoiseLite.TYPE_CELLULAR
	noise.frequency = 0.02
	noise.fractal_octaves = 3
	noise.seed = 7
	var tex := NoiseTexture2D.new()
	tex.noise = noise
	tex.seamless = true
	tex.width = 256
	tex.height = 256
	var lf := FellowLightFunction3D.new()
	lf.texture = tex
	lf.size = Vector2(6, 6)
	lf.strength = 0.85
	sun.add_child(lf)
