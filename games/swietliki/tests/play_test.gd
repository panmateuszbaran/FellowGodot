extends SceneTree
## Plays Świetliki with simulated keys: godot --path games/swietliki -s res://tests/play_test.gd [--fixed-fps 20] [-- --shots=<dir>]
## Prints one JSON line "PLAY_TEST {...}" with the state after each step; screenshots when a directory is given and the
## run has a renderer. With --fast, frames are drawn only around the screenshots (the game runs in between undrawn).

var game: Node
var shots := ""
var out := {}
var fast := false


func _initialize() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--shots="):
			shots = a.substr(8)
		elif a == "--fast":
			fast = true
	game = load("res://main.tscn").instantiate()
	root.add_child(game)
	_run.call_deferred()


func key(k: Key, down: bool) -> void:
	var e := InputEventKey.new()
	e.keycode = k
	e.physical_keycode = k
	e.pressed = down
	Input.parse_input_event(e)


func press(k: Key) -> void:
	key(k, true)
	await wait(0.05)
	key(k, false)
	await wait(0.05)


func wait(seconds: float) -> void:
	var t := 0.0
	while t < seconds:
		await physics_frame
		t += 1.0 / Engine.physics_ticks_per_second


func shot(name: String) -> void:
	if shots.is_empty() or DisplayServer.get_name() == "headless":
		return
	if fast:
		RenderingServer.viewport_set_active(root.get_viewport_rid(), true)
		for i in 6: # let TAA, SDFGI and the glow settle
			await process_frame
	await process_frame
	await RenderingServer.frame_post_draw
	if fast:
		RenderingServer.viewport_set_active(root.get_viewport_rid(), false)
	DirAccess.make_dir_recursive_absolute(shots)
	root.get_texture().get_image().save_png(shots.path_join(name + ".png"))


func state() -> Dictionary:
	var p: Vector3 = game.player.position
	return {"mode": game.mode, "p": [snappedf(p.x, 0.01), snappedf(p.y, 0.01), snappedf(p.z, 0.01)], "got": game.got,
			"lives": game.lives, "lamp": snappedf(game.lamp, 0.1), "floor": game.player.is_on_floor()}


func place(x: float, z: float, yaw: float) -> void:
	game.player.position = Vector3(x, game.height(x, z) + 0.1, z)
	game.player.velocity = Vector3.ZERO
	game.camera.yaw = yaw


func _run() -> void:
	if fast:
		# RenderingServer.render_loop_enabled = false is not enough: the main loop still draws every viewport (without
		# presenting) in the frames after an RD resource was freed, which the HUD's lantern bar (rounded StyleBoxFlats,
		# redrawn every frame) causes (FellowEngine decision 0495 fixes it)
		RenderingServer.viewport_set_active(root.get_viewport_rid(), false)
	await wait(1.0)
	await shot("1_title")
	out.s0_title = state()
	await press(KEY_ENTER)
	out.s0 = state()
	var p0: Vector3 = game.player.position
	key(KEY_W, true)
	await wait(1.8)
	key(KEY_W, false)
	key(KEY_SPACE, true)
	await wait(0.15)
	key(KEY_SPACE, false)
	await wait(0.15)
	out.s1 = state()
	out.s1.moved = snappedf(Vector2(game.player.position.x - p0.x, game.player.position.z - p0.z).length(), 0.01)
	await wait(0.8)
	await shot("2_walk")
	# a firefly on the ground: two metres west of it, facing +x
	var fly: Dictionary
	for f in game.flies.active():
		if f.home.y - game.height(f.home.x, f.home.z) < 1.5:
			fly = f
			break
	place(fly.home.x - 2.0, fly.home.z, -PI / 2)
	await wait(0.3)
	key(KEY_W, true)
	await wait(0.9)
	key(KEY_W, false)
	await wait(0.2)
	out.s2 = state()
	await shot("3_collect")
	# the platform at (-18, 12): east of its steps, facing -x, jumping up them
	place(-9.5, 12, PI / 2)
	await wait(0.3)
	for i in 5:
		key(KEY_W, true)
		key(KEY_SPACE, true)
		await wait(0.1)
		key(KEY_SPACE, false)
		await wait(0.45)
	await wait(0.4)
	key(KEY_W, false)
	await wait(0.5)
	out.s3 = state()
	out.s3.platform_top = snappedf(game.height(-18, 12) + 2.6, 0.01)
	await shot("4_platform")
	# a wisp
	var w: Node3D = game.wisps[0].node
	place(w.position.x + 0.3, w.position.z, game.camera.yaw)
	await wait(0.4)
	out.s4 = state()
	await shot("5_hit")
	# every firefly -> the win screen
	for f in game.flies.active():
		game.player.position = f.node.position - Vector3(0, 0.9, 0)
		game.player.velocity = Vector3.ZERO
		await wait(0.12)
	await wait(0.3)
	out.s5 = state()
	out.s5.end = game.end_screen.title.text + " / " + game.end_screen.text.text
	await shot("6_win")
	await press(KEY_R)
	game.lamp = 0.01
	await wait(0.3)
	out.s6 = state()
	out.s6.end = game.end_screen.title.text + " / " + game.end_screen.text.text
	await shot("7_lose")
	if DisplayServer.get_name() != "headless":
		root.size = Vector2i(390, 780)
		DisplayServer.window_set_size(Vector2i(390, 780))
		await press(KEY_R)
		await wait(1.0)
		await shot("8_phone")
	print("PLAY_TEST ", JSON.stringify(out))
	quit()
