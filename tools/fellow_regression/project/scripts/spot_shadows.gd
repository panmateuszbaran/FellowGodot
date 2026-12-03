extends Node3D
## FellowEngine's image regression suite: a spot light's shadow of thin casters (milestone 308, decision 0459) — a fence
## of 3 cm slats, a lattice of 2 cm bars, thin poles, a box and a ball circling — through the shadow atlas (group base)
## and through the light's virtual map (group vsm_local: sharp at every distance, the ball's shadow drawn where it is
## and taken away where it was).

var _frame := 0
var _ball: MeshInstance3D


func _box(p_mat: Material, p_pos: Vector3, p_size: Vector3) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = p_size
	mi.mesh = bm
	mi.material_override = p_mat
	mi.position = p_pos
	add_child(mi)
	return mi


func _ready() -> void:
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0.04, 0.04, 0.06)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.08, 0.08, 0.1)
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)

	var floor_mat := StandardMaterial3D.new()
	floor_mat.albedo_color = Color(0.7, 0.7, 0.68)
	floor_mat.roughness = 0.9
	var ground := MeshInstance3D.new()
	var pm := PlaneMesh.new()
	pm.size = Vector2(20, 20)
	ground.mesh = pm
	ground.material_override = floor_mat
	add_child(ground)

	var wood := StandardMaterial3D.new()
	wood.albedo_color = Color(0.5, 0.35, 0.25)
	wood.roughness = 0.8
	for i in 50:
		_box(wood, Vector3(-1.5 + i * 0.06, 0.6, 0.0), Vector3(0.03, 1.0, 0.02))
	_box(wood, Vector3(0, 1.12, 0.0), Vector3(3.1, 0.04, 0.04))
	for i in 21:
		_box(wood, Vector3(-1.0 + i * 0.1, 1.2, -3.0), Vector3(0.02, 0.02, 2.0))
		_box(wood, Vector3(0.0, 1.2, -4.0 + i * 0.1), Vector3(2.0, 0.02, 0.02))
	for i in 6:
		_box(wood, Vector3(-2.5 + i * 1.0, 0.75, -6.5), Vector3(0.04, 1.5, 0.04))
	_box(wood, Vector3(-2.4, 0.25, -1.5), Vector3(0.5, 0.5, 0.5))
	var sm := SphereMesh.new()
	sm.radius = 0.25
	sm.height = 0.5
	_ball = MeshInstance3D.new()
	_ball.mesh = sm
	_ball.material_override = wood
	add_child(_ball)
	_ball.position = Vector3(2.0, 0.8, -1.5)

	var spot := SpotLight3D.new()
	spot.light_energy = 6.0
	spot.spot_range = 20.0
	spot.spot_angle = 50.0
	spot.spot_attenuation = 0.5
	spot.shadow_enabled = true
	add_child(spot)
	spot.look_at_from_position(Vector3(0.3, 6.0, 4.0), Vector3(0, 0, -3.0))


func _process(_delta: float) -> void:
	_frame += 1
	var t := float(_frame) * 0.05
	_ball.position = Vector3(2.0 * cos(t), 0.8, -1.5 + 1.0 * sin(t))
