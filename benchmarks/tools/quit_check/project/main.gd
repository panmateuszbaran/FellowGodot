# FellowEngine milestone 468 (decision 0622): quits while the worker threads still have work. After `--`:
#   --case=pool        low-priority tasks queued (stock Godot 4.7.2 never ends)
#   --case=first_start 24 materials made here, their shader variants and pipelines compiling (a player's first start)
#   --case=draw        three materials, and a frame drawn once more as the tree is left: its pipelines are still made
extends Node3D

var case := "pool"


func _ready() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--case="):
			case = a.get_slice("=", 1)
	if case == "pool":
		for i in 12:
			WorkerThreadPool.add_task(OS.delay_msec.bind(100))
		_quit()
		return
	ProjectSettings.set_setting("rendering/fellow/frame/skip_uncompiled_draws", true)
	var camera := Camera3D.new()
	camera.position = Vector3(0, 0, 9)
	add_child(camera)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-50, 30, 0)
	sun.shadow_enabled = true
	add_child(sun)
	for i in 3 if case == "draw" else 24:
		var material := StandardMaterial3D.new()
		material.albedo_color = Color.from_hsv(i / 24.0, 0.6, 0.9)
		material.clearcoat_enabled = i & 1
		material.rim_enabled = i & 2
		material.anisotropy_enabled = i & 4
		material.emission_enabled = i & 8
		material.backlight_enabled = i & 16
		var ball := MeshInstance3D.new()
		ball.mesh = SphereMesh.new()
		ball.material_override = material
		@warning_ignore("integer_division")
		ball.position = Vector3((i % 7) * 1.3 - 4, (i / 7) * 1.3 - 2, 0)
		add_child(ball)
	if case == "draw":
		add_child(LastDraw.new())
	for i in 4:
		await RenderingServer.frame_post_draw
	_quit()


func _quit() -> void:
	var stats := RenderingServer.fellow_get_stats()
	print("QUIT compiling=%d held=%d" % [stats.get("pipelines_compiling", 0), stats.get("pipelines_held", 0)])
	get_tree().quit()


# The last child leaves the tree first, the others still in it.
class LastDraw extends Node:
	func _exit_tree() -> void:
		ProjectSettings.set_setting("rendering/fellow/frame/skip_uncompiled_draws", false)
		RenderingServer.force_draw(false)
		var image := get_viewport().get_texture().get_image()
		var lit := 0
		for y in range(0, image.get_height(), 4):
			for x in range(0, image.get_width(), 4):
				lit += int(image.get_pixel(x, y).s > 0.2)
		print("DRAWN lit=%d" % lit)
