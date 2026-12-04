extends Node3D
## FellowEngine's image regression suite: light functions (milestone 319, decision 0471;
## rendering/fellow/decal_atlas/dynamic_textures, on) — a spot light whose projector is a SubViewport drawing water's
## caustics with a canvas shader (animated by TIME: the suite's frames are fixed), an omni light whose projector is an
## AnimatedTexture switched to its second frame after the atlas was made, and a decal whose albedo is the same
## SubViewport. Stock copies such textures into the decal atlas once: the caustics frozen, the omni light's first frame.

const CAUSTICS := """
shader_type canvas_item;
void fragment() {
	vec2 p = UV * 6.0;
	float t = TIME * 0.8;
	float c = 0.0;
	for (int i = 0; i < 3; i++) {
		vec2 q = p + vec2(sin(t + p.y * 1.7 + float(i)), cos(t * 0.9 + p.x * 1.3 - float(i)));
		c += 0.5 / (0.05 + abs(sin(q.x * 2.1 + q.y * 1.1)));
	}
	c = clamp(c * 0.12, 0.0, 1.0);
	COLOR = vec4(vec3(0.35, 0.6, 0.75) + vec3(0.65, 0.4, 0.25) * c * c, 1.0);
}
"""

var _frame := 0
var _anim: AnimatedTexture


func _box(p_mat: Material, p_pos: Vector3, p_size: Vector3) -> void:
	var mi := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = p_size
	mi.mesh = bm
	mi.material_override = p_mat
	mi.position = p_pos
	add_child(mi)


func _stripes(p_vertical: bool) -> ImageTexture:
	var img := Image.create_empty(64, 128, false, Image.FORMAT_RGBA8)
	for y in 128:
		for x in 64:
			var on := ((x if p_vertical else y) / 8) % 2 == 0
			img.set_pixel(x, y, Color(1.0, 0.85, 0.6) if on else Color(0.15, 0.1, 0.08))
	return ImageTexture.create_from_image(img)


func _ready() -> void:
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0.01, 0.01, 0.015)
	env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.ambient_light_color = Color(0.03, 0.03, 0.035)
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)

	var stone := StandardMaterial3D.new()
	stone.albedo_color = Color(0.7, 0.68, 0.64)
	stone.roughness = 0.9
	_box(stone, Vector3(0, -0.05, 0), Vector3(14, 0.1, 10))
	_box(stone, Vector3(0, 2, -3.05), Vector3(14, 4, 0.1))
	_box(stone, Vector3(-1.6, 0.4, -1.0), Vector3(0.8, 0.8, 0.8))

	var vp := SubViewport.new()
	vp.size = Vector2i(128, 128)
	vp.disable_3d = true
	vp.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	var rect := ColorRect.new()
	rect.size = Vector2(128, 128)
	var sm := ShaderMaterial.new()
	var sh := Shader.new()
	sh.code = CAUSTICS
	sm.shader = sh
	rect.material = sm
	vp.add_child(rect)
	add_child(vp)

	var sl := SpotLight3D.new()
	sl.light_energy = 4.0
	sl.spot_range = 10.0
	sl.spot_angle = 45.0
	sl.spot_attenuation = 0.0
	sl.shadow_enabled = true
	sl.light_projector = vp.get_texture()
	sl.position = Vector3(-1.4, 3.6, -0.6)
	sl.rotation = Vector3(-PI / 2.0, 0, 0)
	add_child(sl)

	_anim = AnimatedTexture.new()
	_anim.frames = 2
	_anim.set_frame_texture(0, _stripes(false))
	_anim.set_frame_texture(1, _stripes(true))
	_anim.pause = true
	_anim.current_frame = 0
	var ol := OmniLight3D.new()
	ol.light_energy = 2.0
	ol.omni_range = 7.0
	ol.light_projector = _anim
	ol.position = Vector3(2.6, 2.4, -2.2)
	add_child(ol)

	var decal := Decal.new()
	decal.size = Vector3(1.6, 1.0, 1.6)
	decal.texture_albedo = vp.get_texture()
	decal.position = Vector3(1.0, 0.0, 1.0)
	add_child(decal)


func _process(_delta: float) -> void:
	_frame += 1
	if _frame == 10:
		_anim.current_frame = 1 # (after the atlas was made: copied again only by decision 0471)
