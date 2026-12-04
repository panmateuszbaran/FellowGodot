extends Node3D
## FellowEngine's image regression suite: IES light profiles (milestone 315, decision 0467) — FellowIESTexture baking
## an LM-63 profile into a light's projector. Two omni lights near a wall with a downlight's profile (its scallops),
## one with its shadow and one without (a projector without the light's shadow, which stock does not draw); an omni
## light without a shadow turned so that an asymmetric wall-washer's profile throws its light at the wall; a spot light
## pointing down with the same profile in the spot's layout. A box and a ball in front of the wall.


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
	env.background_color = Color(0.02, 0.02, 0.03)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.03, 0.03, 0.035)
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)

	var plaster := StandardMaterial3D.new()
	plaster.albedo_color = Color(0.75, 0.73, 0.7)
	plaster.roughness = 0.95
	_box(plaster, Vector3(0, -0.05, 0), Vector3(12, 0.1, 10))
	_box(plaster, Vector3(0, 2, -3.05), Vector3(12, 4, 0.1))
	var wood := StandardMaterial3D.new()
	wood.albedo_color = Color(0.5, 0.33, 0.22)
	wood.roughness = 0.7
	_box(wood, Vector3(-1.2, 0.3, -2.2), Vector3(0.6, 0.6, 0.6))
	var ball := MeshInstance3D.new()
	var sm := SphereMesh.new()
	sm.radius = 0.3
	sm.height = 0.6
	ball.mesh = sm
	ball.material_override = wood
	ball.position = Vector3(1.0, 0.3, -2.0)
	add_child(ball)

	var scallop: FellowIESProfile = load("res://ies/scallop.ies")
	var wallwash: FellowIESProfile = load("res://ies/wallwash.ies")

	var down := FellowIESTexture.new()
	down.profile = scallop
	for i in 2:
		var ol := OmniLight3D.new()
		ol.light_energy = 2.0
		ol.omni_range = 8.0
		ol.shadow_enabled = i == 0
		ol.light_projector = down
		ol.position = Vector3(-3.6 + i * 1.6, 3.4, -2.75)
		add_child(ol)

	var wash := FellowIESTexture.new()
	wash.profile = wallwash
	var wo := OmniLight3D.new()
	wo.light_energy = 1.5
	wo.omni_range = 8.0
	wo.light_projector = wash
	wo.position = Vector3(0.6, 3.6, -1.6)
	wo.rotation = Vector3(0, PI / 2.0, 0) # (its +X, the profile's C0, towards the wall)
	add_child(wo)

	var spot_wash := FellowIESTexture.new()
	spot_wash.profile = wallwash
	spot_wash.mode = FellowIESTexture.MODE_SPOT
	spot_wash.spot_angle = 75.0
	var sl := SpotLight3D.new()
	sl.light_energy = 1.5
	sl.spot_range = 8.0
	sl.spot_angle = 75.0
	sl.spot_attenuation = 0.0
	sl.shadow_enabled = true
	sl.light_projector = spot_wash
	sl.position = Vector3(3.2, 3.6, -1.6)
	sl.rotation = Vector3(-PI / 2.0, PI / 2.0, 0) # (pointing down, its +X towards the wall)
	add_child(sl)
