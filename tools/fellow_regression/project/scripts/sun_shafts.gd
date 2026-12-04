extends Node3D
## FellowEngine's image regression suite: a sun's light function in the volumetric fog (milestone 322, decision 0474;
## rendering/fellow/lights/projectors_in_fog, on) — a low sun with a canopy's light function (a seamless cellular noise
## through a ramp: gaps of light in a darker canopy, 6 m a tile) over a floor with a few trunks in fog: the fog's light
## in shafts through the gaps, the floor dappled.


func _ready() -> void:
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0, 0, 0)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.05, 0.06, 0.08)
	env.volumetric_fog_enabled = true
	env.volumetric_fog_density = 0.04
	env.volumetric_fog_length = 40.0
	env.volumetric_fog_ambient_inject = 0.0
	env.tonemap_mode = Environment.TONE_MAPPER_AGX
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)

	var ground := StandardMaterial3D.new()
	ground.albedo_color = Color(0.5, 0.45, 0.35)
	ground.roughness = 0.95
	var floor_mesh := MeshInstance3D.new()
	var pm := PlaneMesh.new()
	pm.size = Vector2(60, 60)
	floor_mesh.mesh = pm
	floor_mesh.material_override = ground
	add_child(floor_mesh)
	var bark := StandardMaterial3D.new()
	bark.albedo_color = Color(0.3, 0.22, 0.15)
	for i in 5:
		var trunk := MeshInstance3D.new()
		var cm := CylinderMesh.new()
		cm.top_radius = 0.25
		cm.bottom_radius = 0.3
		cm.height = 8.0
		trunk.mesh = cm
		trunk.material_override = bark
		trunk.position = Vector3(-6.0 + i * 3.0, 4.0, -2.0 - (i % 3) * 2.5)
		add_child(trunk)

	var noise := FastNoiseLite.new()
	noise.noise_type = FastNoiseLite.TYPE_CELLULAR
	noise.frequency = 0.03
	noise.seed = 3
	var tex := NoiseTexture2D.new()
	tex.noise = noise
	tex.seamless = true
	tex.width = 256
	tex.height = 256
	var ramp := Gradient.new()
	ramp.set_color(0, Color(0.05, 0.05, 0.05))
	ramp.set_color(1, Color(1, 1, 1))
	ramp.set_offset(0, 0.45)
	ramp.set_offset(1, 0.75)
	tex.color_ramp = ramp

	var sun := DirectionalLight3D.new()
	sun.rotation = Vector3(deg_to_rad(-40.0), deg_to_rad(15.0), 0)
	sun.light_energy = 2.0
	sun.shadow_enabled = true
	add_child(sun)
	var lf := FellowLightFunction3D.new()
	lf.texture = tex
	lf.size = Vector2(6, 6)
	sun.add_child(lf)
