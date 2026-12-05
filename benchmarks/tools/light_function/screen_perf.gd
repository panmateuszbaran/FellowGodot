extends SceneTree
# FellowEngine's light function lab (milestone 325, decision 0477): the cost of screens lighting a room — AreaLight3Ds
# whose area_texture is a SubViewport drawing an animated canvas shader, copied into the area light atlas with their
# blurred mipmaps every frame (decision 0472).
#   godot --path benchmarks/tools/light_function -s screen_perf.gd --resolution 640x360 --fixed-fps 60 --
#         [--screens=8] [--size=256] [--frames=300] [--warm=60] [--dynamic=0] [--out=<png>]
# Prints the render thread's CPU time and the GPU's for the main viewport (RenderingServer's measure) and the frame's
# setup time, averaged over the frames after the warm-up, and the video memory in use (its change over those frames);
# --dynamic=0: area_light_atlas/dynamic_textures off (stock: the screens' first pictures).
var _screens := 8
var _size := 256
var _n := 300
var _warm := 60
var _out := ""
var _frames := 0
var _cpu := 0.0
var _gpu := 0.0
var _setup := 0.0
var _count := 0
var _mem0 := 0


func _init() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--screens="):
			_screens = int(a.get_slice("=", 1))
		elif a.begins_with("--size="):
			_size = int(a.get_slice("=", 1))
		elif a.begins_with("--frames="):
			_n = int(a.get_slice("=", 1))
		elif a.begins_with("--warm="):
			_warm = int(a.get_slice("=", 1))
		elif a.begins_with("--out="):
			_out = a.get_slice("=", 1)
		elif a == "--dynamic=0":
			ProjectSettings.set_setting("rendering/fellow/area_light_atlas/dynamic_textures", false)
	var env := Environment.new()
	env.background_mode = Environment.BG_COLOR
	env.background_color = Color(0.02, 0.02, 0.03)
	var we := WorldEnvironment.new()
	we.environment = env
	get_root().add_child(we)
	var floor := MeshInstance3D.new()
	var pm := PlaneMesh.new()
	pm.size = Vector2(40, 40)
	floor.mesh = pm
	get_root().add_child(floor)
	var cam := Camera3D.new()
	get_root().add_child(cam)
	cam.look_at_from_position(Vector3(0, 5, 9), Vector3(0, 0.5, 0))
	var sh := Shader.new()
	sh.code = """shader_type canvas_item;
uniform float phase = 0.0;
void fragment() {
	vec2 p = UV * 6.0;
	float v = 0.5 + 0.5 * sin(p.x * 2.0 + TIME * 3.0 + phase) * cos(p.y * 1.5 - TIME * 2.0);
	COLOR = vec4(v, 0.6 * v + 0.2 * sin(TIME + phase), 1.0 - v, 1.0);
}"""
	for i in _screens:
		var sv := SubViewport.new()
		sv.size = Vector2i(_size, _size * 9 / 16)
		sv.render_target_update_mode = SubViewport.UPDATE_ALWAYS
		var rect := ColorRect.new()
		rect.size = Vector2(sv.size)
		var mat := ShaderMaterial.new()
		mat.shader = sh
		mat.set_shader_parameter("phase", float(i))
		rect.material = mat
		sv.add_child(rect)
		get_root().add_child(sv)
		var al := AreaLight3D.new()
		al.area_size = Vector2(1.6, 0.9)
		al.area_range = 8.0
		al.light_energy = 2.0
		al.area_texture = sv.get_texture()
		var a := TAU * i / maxi(_screens, 1)
		var at := Vector3(sin(a) * 5.0, 1.0, cos(a) * 5.0)
		al.transform = Transform3D(Basis.looking_at(Vector3(0, 0.5, 0) - at, Vector3.UP), at) # (its -Z, the lit side, to the room's middle)
		get_root().add_child(al)
	RenderingServer.viewport_set_measure_render_time(get_root().get_viewport_rid(), true)


func _process(_d: float) -> bool:
	_frames += 1
	if _frames == _warm + 1:
		_mem0 = RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_VIDEO_MEM_USED)
	if _frames > _warm and _frames <= _warm + _n:
		_cpu += RenderingServer.viewport_get_measured_render_time_cpu(get_root().get_viewport_rid())
		_gpu += RenderingServer.viewport_get_measured_render_time_gpu(get_root().get_viewport_rid())
		_setup += RenderingServer.get_frame_setup_time_cpu()
		_count += 1
	if _frames == _warm + _n:
		var mem := RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_VIDEO_MEM_USED)
		print("SCREEN_PERF screens=%d size=%d frames=%d render_cpu_ms=%.3f gpu_ms=%.3f setup_cpu_ms=%.3f video_mem_mb=%.2f (%+d bytes over the frames)" % [_screens, _size, _count, _cpu / _count, _gpu / _count, _setup / _count, mem / 1048576.0, mem - _mem0])
		if _out != "":
			get_root().get_texture().get_image().save_png(_out)
		return true
	return false
