extends SceneTree
## FellowEngine's editor check (milestone 467, decision 0621), after the editor added the FellowEngine menu's Motion
## Warping setup and saved it as warp_setup.tscn: the setup played as a game, its wall and its LedgeContact moved half a
## metre up first (as a user would) — the clip, made for a 1.9 m ledge, ends its window with the body on the node.
## Prints WARP_BACK {json}; exit code 1 when the body missed it by a millimetre or more, or the window never ended.
##   godot --headless --path <copy> -s res://warp_back.gd


func _initialize() -> void:
	process_frame.connect(_run, CONNECT_ONE_SHOT)


func _run() -> void:
	var setup: Node3D = load("res://warp_setup.tscn").instantiate()
	var contact: Node3D = setup.get_node("LedgeContact")
	contact.position.y += 0.5
	(setup.get_node("Wall") as Node3D).position.y += 0.5
	get_root().add_child(setup)
	var body: Node3D = setup.get_node("Character")
	var warp: Node = body.get_node("FellowMotionWarp3D")
	var out := {"contact": [contact.global_position.x, contact.global_position.y, contact.global_position.z]}
	warp.window_finished.connect(func(n: StringName) -> void:
		out["window"] = String(n)
		out["miss_mm"] = snappedf((body.global_position - contact.global_position).length() * 1000.0, 0.001))
	for i in 180:
		await physics_frame
	out["end"] = [snappedf(body.global_position.x, 0.001), snappedf(body.global_position.y, 0.001),
			snappedf(body.global_position.z, 0.001)]
	print("WARP_BACK " + JSON.stringify(out))
	quit(0 if out.has("miss_mm") and float(out["miss_mm"]) < 1.0 else 1)
