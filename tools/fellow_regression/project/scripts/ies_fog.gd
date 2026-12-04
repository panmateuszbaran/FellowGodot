extends Node3D
## FellowEngine's image regression suite: IES light profiles in volumetric fog (milestone 316, decision 0468;
## rendering/fellow/lights/projectors_in_fog, on) — an omni light with a downlight's profile (its scallop's beam cut at
## 44 degrees, a faint uplight), without its shadow, and a spot light with its shadow pointing down with an asymmetric
## wall-washer's profile, over a floor with a box, in a dark room's fog: the fog's beams the profiles' shapes.


func _ready() -> void:
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0, 0, 0)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.02, 0.02, 0.025)
	env.volumetric_fog_enabled = true
	env.volumetric_fog_density = 0.05
	env.volumetric_fog_length = 20.0
	env.tonemap_mode = Environment.TONE_MAPPER_AGX
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)

	var mat := StandardMaterial3D.new()
	mat.albedo_color = Color(0.6, 0.6, 0.6)
	mat.roughness = 0.9
	var ground := MeshInstance3D.new()
	var pm := PlaneMesh.new()
	pm.size = Vector2(20, 20)
	ground.mesh = pm
	ground.material_override = mat
	add_child(ground)
	var box := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = Vector3(0.6, 0.6, 0.6)
	box.mesh = bm
	box.material_override = mat
	box.position = Vector3(2.4, 0.3, 0.4)
	add_child(box)

	var dt := FellowIESTexture.new()
	dt.profile = load("res://ies/scallop.ies")
	var ol := OmniLight3D.new()
	ol.light_energy = 5.0
	ol.omni_range = 10.0
	ol.light_projector = dt
	ol.position = Vector3(-2.0, 3.6, 0)
	add_child(ol)

	var st := FellowIESTexture.new()
	st.profile = load("res://ies/wallwash.ies")
	st.mode = FellowIESTexture.MODE_SPOT
	st.spot_angle = 70.0
	var sl := SpotLight3D.new()
	sl.light_energy = 5.0
	sl.spot_range = 10.0
	sl.spot_angle = 70.0
	sl.spot_attenuation = 0.0
	sl.shadow_enabled = true
	sl.light_projector = st
	sl.position = Vector3(1.6, 3.6, 0)
	sl.rotation = Vector3(-PI / 2.0, 0, 0) # (pointing down, the wall-washer's throw towards +X)
	add_child(sl)
