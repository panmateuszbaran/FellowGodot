extends Node3D
## FellowEngine's image regression suite: IES light profiles in the global illumination (milestone 317, decision 0469;
## rendering/fellow/lights/projectors_in_gi, on) — a room of white walls lit through SDFGI by a downlight's profile
## (its scallop) on an omni light near one wall and a wall-washer's on a spot light pointing down near the other: their
## bounce light the profiles' (the wall-washer's throw lights the far wall, and the bounce off it the room).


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
	env.background_color = Color(0, 0, 0)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_DISABLED
	env.sdfgi_enabled = true
	env.tonemap_mode = Environment.TONE_MAPPER_AGX
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)

	var white := StandardMaterial3D.new()
	white.albedo_color = Color(0.8, 0.8, 0.78)
	white.roughness = 1.0
	var red := StandardMaterial3D.new()
	red.albedo_color = Color(0.7, 0.15, 0.1)
	red.roughness = 1.0
	_box(white, Vector3(0, -0.1, 0), Vector3(6.4, 0.2, 6.4))
	_box(red, Vector3(-3.1, 1.5, 0), Vector3(0.2, 3.0, 6.4))
	_box(white, Vector3(3.1, 1.5, 0), Vector3(0.2, 3.0, 6.4))
	_box(white, Vector3(0, 1.5, -3.1), Vector3(6.4, 3.0, 0.2))

	var down := FellowIESTexture.new()
	down.profile = load("res://ies/scallop.ies")
	var ol := OmniLight3D.new()
	ol.light_energy = 2.0
	ol.omni_range = 10.0
	ol.shadow_enabled = true
	ol.light_projector = down
	ol.position = Vector3(-2.7, 2.8, -1.0)
	add_child(ol)

	var wash := FellowIESTexture.new()
	wash.profile = load("res://ies/wallwash.ies")
	wash.mode = FellowIESTexture.MODE_SPOT
	wash.spot_angle = 75.0
	var sl := SpotLight3D.new()
	sl.light_energy = 2.0
	sl.spot_range = 10.0
	sl.spot_angle = 75.0
	sl.spot_attenuation = 0.0
	sl.shadow_enabled = true
	sl.light_projector = wash
	sl.position = Vector3(1.8, 2.8, 0.5)
	sl.rotation = Vector3(-PI / 2.0, 0, 0) # (pointing down, the wall-washer's throw towards +X, the white wall)
	add_child(sl)
