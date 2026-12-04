extends Node3D
## FellowEngine's image regression suite: a screen lighting a dark room with its own picture (milestone 320, decision
## 0472; rendering/fellow/area_light_atlas/dynamic_textures, on) — a SubViewport drawing a canvas shader's moving
## colours (animated by TIME: the suite's frames are fixed), shown on an emissive panel and given as the area_texture of
## an AreaLight3D in front of it: the floor, the walls and a box take the picture's colours. Stock copies the texture
## into the area light atlas once (the room dark).

const PICTURE := """
shader_type canvas_item;
void fragment() {
	float t = TIME * 1.5;
	vec3 a = vec3(0.9, 0.25, 0.15);
	vec3 b = vec3(0.15, 0.45, 0.95);
	vec3 c = vec3(0.2, 0.9, 0.35);
	float x = UV.x + 0.15 * sin(UV.y * 6.0 + t);
	vec3 col = x < 0.33 ? a : (x < 0.66 ? b : c);
	col *= 0.6 + 0.4 * sin(t + UV.y * 3.0);
	COLOR = vec4(col, 1.0);
}
"""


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
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.01, 0.01, 0.012)
	env.tonemap_mode = Environment.TONE_MAPPER_AGX
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)

	var plaster := StandardMaterial3D.new()
	plaster.albedo_color = Color(0.75, 0.74, 0.72)
	plaster.roughness = 0.9
	_box(plaster, Vector3(0, -0.05, 0), Vector3(8, 0.1, 8))
	_box(plaster, Vector3(0, 1.5, -2.55), Vector3(8, 3, 0.1))
	_box(plaster, Vector3(-3.0, 1.5, 0), Vector3(0.1, 3, 8))
	var wood := StandardMaterial3D.new()
	wood.albedo_color = Color(0.45, 0.3, 0.2)
	wood.roughness = 0.6
	_box(wood, Vector3(0.6, 0.25, -0.6), Vector3(0.8, 0.5, 0.5))

	var vp := SubViewport.new()
	vp.size = Vector2i(160, 90)
	vp.disable_3d = true
	vp.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	var rect := ColorRect.new()
	rect.size = Vector2(160, 90)
	var sm := ShaderMaterial.new()
	var sh := Shader.new()
	sh.code = PICTURE
	sm.shader = sh
	rect.material = sm
	vp.add_child(rect)
	add_child(vp)

	var panel_mat := StandardMaterial3D.new()
	panel_mat.albedo_color = Color(0, 0, 0)
	panel_mat.emission_enabled = true
	panel_mat.emission_texture = vp.get_texture()
	panel_mat.emission_energy_multiplier = 1.5
	var panel := MeshInstance3D.new()
	var qm := QuadMesh.new()
	qm.size = Vector2(1.6, 0.9)
	panel.mesh = qm
	panel.material_override = panel_mat
	panel.position = Vector3(0, 1.3, -2.48)
	add_child(panel)

	var al := AreaLight3D.new()
	al.area_size = Vector2(1.6, 0.9)
	al.area_range = 8.0
	al.area_texture = vp.get_texture()
	al.light_energy = 40.0
	al.position = Vector3(0, 1.3, -2.46)
	al.rotation = Vector3(0, PI, 0) # (lighting the room, towards +Z)
	add_child(al)
