extends SceneTree
## FellowEngine's agent toolkit (milestone 337): a running game that an agent drives over a local TCP connection, the
## in-engine half of `fellow_agent.py live`, `fellow_agent.py play` and the MCP server `fellow_mcp.py`:
##
##   godot --path <project> -s <this file> -- --port=<n> [--scene=res://x.tscn] [--stepped] [--draw=shots|always]
##         [--draft] [--out=<dir>] [--idle_timeout=<s>] [--announce=<file>]
##
## Requests and answers are JSON objects, one per line. Every answer carries the errors and printed lines since the
## previous one, the frame and the game's time.
##
## Stepped (--stepped): the game advances only while a request asks for time (wait, a held key, the frames of an
## `await` in eval); between requests the main loop waits here, so nothing an agent reads changes while it thinks, and
## the same requests give the same game (with --fixed-fps). --draw=shots (stepped's default) draws only the frames of
## screenshots: on a CPU renderer the game then runs at the speed of its scripts and physics.
##
## Commands (`cmd`): ping, eval {code}, input {key|action|click|move|text, down, hold, tap}, wait {seconds|frames},
## screenshot {path, settle, max_width}, tree {node, depth, max}, get {node, property}, set {node, property, value},
## call {node, method, args}, resize {width, height}, reload, quit.

class LiveLogger extends Logger:
	var head_lines := 0 # the lines eval puts before an agent's code
	var mutex := Mutex.new()
	var errors: Array = []
	var prints: Array = []
	var dropped := 0

	func _log_error(function: String, file: String, line: int, code: String, rationale: String, _editor_notify: bool, error_type: int, script_backtraces: Array[ScriptBacktrace]) -> void:
		var kinds := ["error", "warning", "script_error", "shader_error"]
		var e := {
			"type": kinds[error_type] if error_type >= 0 and error_type < kinds.size() else "error",
			"message": rationale if rationale != "" else code,
			"function": function,
			"file": "<eval>" if file.begins_with("gdscript://") else file,
			"line": line - head_lines if file.begins_with("gdscript://") else line,
		}
		var frames := []
		for bt in script_backtraces:
			if bt == null or bt.is_empty():
				continue
			for i in mini(bt.get_frame_count(), 6):
				var f := bt.get_frame_file(i)
				if f.ends_with("fellow_live.gd"):
					break # the toolkit's own frames say nothing about the game
				if f.begins_with("gdscript://"):
					frames.append("<eval>:%d" % (bt.get_frame_line(i) - head_lines))
				else:
					frames.append("%s:%d %s()" % [f, bt.get_frame_line(i), bt.get_frame_function(i)])
		if not frames.is_empty():
			e["script_backtrace"] = frames
			e["script_location"] = (frames[0] as String).split(" ")[0]
		mutex.lock()
		if errors.size() < 200:
			errors.append(e)
		else:
			dropped += 1
		mutex.unlock()

	func _log_message(message: String, _error: bool) -> void:
		if message.begins_with("FELLOW_LIVE "):
			return
		mutex.lock()
		prints.append(message.strip_edges(false, true))
		if prints.size() > 200:
			prints.pop_front()
		mutex.unlock()

	func mark() -> int:
		mutex.lock()
		var n := errors.size()
		mutex.unlock()
		return n

	func script_error_since(n: int) -> bool:
		mutex.lock()
		var found := false
		for i in range(n, errors.size()):
			if errors[i]["type"] == "script_error":
				found = true
				break
		mutex.unlock()
		return found

	func rollback(n: int) -> void:
		mutex.lock()
		errors.resize(mini(n, errors.size()))
		mutex.unlock()

	func take(into: Dictionary) -> void:
		mutex.lock()
		if not errors.is_empty():
			into["errors"] = errors
			errors = []
		if not prints.is_empty():
			into["prints"] = prints
			prints = []
		if dropped > 0:
			into["errors_dropped"] = dropped
			dropped = 0
		mutex.unlock()


var args := {}
var logger := LiveLogger.new()
var server := TCPServer.new()
var peer: StreamPeerTCP
var inbox := PackedByteArray()
var queue: Array = []
var busy := false
var stepped := false
var draw_mode := "always"
var draft := false
var Draft: GDScript
var scene_path := ""
var out_dir := ""
var frames := 0
var ticks := 0
var shots := 0
var viewport_active := true
var quitting := false
var idle_timeout := 1800.0
var last_request_msec := 0


func _initialize() -> void:
	for a in OS.get_cmdline_user_args():
		if a.begins_with("--"):
			var kv := a.substr(2).split("=", true, 1)
			args[kv[0]] = kv[1] if kv.size() > 1 else "true"
	OS.add_logger(logger)
	OS.low_processor_usage_mode = false
	stepped = args.get("stepped", "false") == "true"
	draw_mode = args.get("draw", "shots" if stepped else "always")
	draft = args.get("draft", "false") == "true"
	out_dir = args.get("out", OS.get_user_data_dir().path_join("fellow_live"))
	idle_timeout = float(args.get("idle_timeout", "1800"))
	Draft = load((get_script() as Script).resource_path.get_base_dir().path_join("fellow_draft.gd"))
	logger.head_lines = SNIPPET_HEAD.count("\n")
	var port := int(args.get("port", "0"))
	if server.listen(port, "127.0.0.1") != OK:
		_announce({"ok": false, "error": "could not listen on 127.0.0.1:%d" % port})
		quit(2)
		return
	scene_path = args.get("scene", str(ProjectSettings.get_setting("application/run/main_scene", "")))
	var err := _load_scene()
	if err != "":
		_announce({"ok": false, "error": err})
		quit(2)
		return
	if draft:
		Draft.apply_viewport(root)
	last_request_msec = Time.get_ticks_msec()
	_announce({"ok": true, "port": server.get_local_port(), "scene": scene_path, "stepped": stepped, "draw": draw_mode,
			"draft": draft, "pid": OS.get_process_id()})


func _announce(d: Dictionary) -> void:
	print("FELLOW_LIVE ", JSON.stringify(d))
	# Also as a file: a Windows GUI build's standard output does not always reach a redirected log.
	if args.has("announce"):
		var f := FileAccess.open(args["announce"], FileAccess.WRITE)
		if f != null:
			f.store_string(JSON.stringify(d))
			f.close()


func _load_scene() -> String:
	if scene_path == "":
		return "no scene: pass --scene or set application/run/main_scene"
	if not ResourceLoader.exists(scene_path):
		return "no such scene: " + scene_path
	var res = ResourceLoader.load(scene_path, "", ResourceLoader.CACHE_MODE_REPLACE_DEEP)
	var node: Node = null
	if res is PackedScene:
		node = (res as PackedScene).instantiate()
	elif res is Script and (res as Script).can_instantiate() and ClassDB.is_parent_class((res as Script).get_instance_base_type(), "Node"):
		node = (res as Script).new()
	if node == null:
		return "not a scene: " + scene_path
	root.add_child(node)
	current_scene = node
	if draft:
		Draft.apply_tree(node)
	return ""


func _set_viewport_active(active: bool) -> void:
	if active != viewport_active:
		RenderingServer.viewport_set_active(root.get_viewport_rid(), active)
		viewport_active = active


# ------------------------------------------------------------------ the main loop

func _physics_process(_delta: float) -> bool:
	ticks += 1
	return false


func _process(_delta: float) -> bool:
	frames += 1
	if frames == 1 and draw_mode == "shots":
		# Nothing drawn until a screenshot, the first frame neither: on a CPU renderer it compiles the scene's
		# pipelines (8-26 s on lavapipe for a small game), a cost only a picture should pay.
		_set_viewport_active(false)
	if draft and frames <= 2:
		Draft.apply_tree(root)
	while true:
		_poll()
		if quitting:
			return true
		if busy:
			return false # a request waits for frames: let this one run
		if not queue.is_empty():
			last_request_msec = Time.get_ticks_msec()
			_dispatch(queue.pop_front())
			continue
		if idle_timeout > 0.0 and Time.get_ticks_msec() - last_request_msec > idle_timeout * 1000.0:
			printerr("fellow_live: no request for %d s, quitting" % int(idle_timeout))
			return true
		if not stepped:
			return false
		OS.delay_msec(2)
	return false


func _poll() -> void:
	if server.is_connection_available():
		peer = server.take_connection()
		inbox.clear()
	if peer == null:
		return
	peer.poll()
	if peer.get_status() != StreamPeerTCP.STATUS_CONNECTED:
		peer = null
		return
	var n := peer.get_available_bytes()
	if n > 0:
		var r := peer.get_data(n)
		if r[0] == OK:
			inbox.append_array(r[1])
	while true:
		var i := inbox.find(10)
		if i < 0:
			break
		var line := inbox.slice(0, i).get_string_from_utf8().strip_edges()
		inbox = inbox.slice(i + 1)
		if line == "":
			continue
		var req = JSON.parse_string(line)
		if typeof(req) != TYPE_DICTIONARY:
			_send(peer, {}, {"ok": false, "error": "a request is one JSON object on one line"})
			continue
		req["_peer"] = peer
		queue.append(req)


func _send(to: StreamPeerTCP, req: Dictionary, resp: Dictionary) -> void:
	if req.has("id"):
		resp["id"] = req["id"]
	resp["frame"] = frames
	resp["time"] = snappedf(float(ticks) / Engine.physics_ticks_per_second, 0.001)
	logger.take(resp)
	if to != null and to.get_status() == StreamPeerTCP.STATUS_CONNECTED:
		to.put_data((JSON.stringify(resp) + "\n").to_utf8_buffer())


func _dispatch(req: Dictionary) -> void:
	busy = true
	var resp: Dictionary
	var cmd := str(req.get("cmd", ""))
	match cmd:
		"ping":
			resp = _ping()
		"eval":
			resp = await _eval(str(req.get("code", "")))
		"input":
			resp = await _input_cmd(req)
		"wait":
			resp = await _wait_cmd(req)
		"screenshot":
			resp = await _screenshot(req)
		"tree":
			resp = _tree(req)
		"get", "set", "call":
			resp = await _member(cmd, req)
		"resize":
			var size := Vector2i(int(req.get("width", 1280)), int(req.get("height", 720)))
			root.size = size
			DisplayServer.window_set_size(size)
			await process_frame
			resp = {"ok": true, "size": [root.size.x, root.size.y]}
		"reload":
			resp = await _reload()
		"quit":
			resp = {"ok": true}
			quitting = true
		_:
			resp = {"ok": false, "error": "unknown cmd '%s' (ping, eval, input, wait, screenshot, tree, get, set, call, resize, reload, quit)" % cmd}
	busy = false
	_send(req.get("_peer"), req, resp)


# ------------------------------------------------------------------ commands

func _ping() -> Dictionary:
	return {"ok": true, "scene": scene_path, "stepped": stepped, "draw": draw_mode, "draft": draft,
		"window": [root.size.x, root.size.y], "physics_ticks_per_second": Engine.physics_ticks_per_second,
		"renderer": RenderingServer.get_current_rendering_method(), "adapter": RenderingServer.get_video_adapter_name(),
		"engine": Engine.get_version_info().string, "debug_build": OS.is_debug_build()}


func _wait_seconds(seconds: float) -> void:
	var n := maxi(1, roundi(seconds * Engine.physics_ticks_per_second))
	var target := ticks + n
	while ticks < target:
		await physics_frame


func _wait_cmd(req: Dictionary) -> Dictionary:
	if req.has("frames"):
		for i in maxi(1, int(req["frames"])):
			await process_frame
	else:
		await _wait_seconds(float(req.get("seconds", 1.0)))
	return {"ok": true}


const SNIPPET_HEAD := """extends RefCounted
var scene: Node
var tree: SceneTree
var root: Window
func node(path: String) -> Node:
@@return root.get_node_or_null(path) if path.begins_with("/") else scene.get_node_or_null(path)
func wait(seconds: float) -> void:
@@var target := Engine.get_physics_frames() + maxi(1, roundi(seconds * Engine.physics_ticks_per_second))
@@while Engine.get_physics_frames() < target:
@@@@await tree.physics_frame
func frames(n: int) -> void:
@@for i in n:
@@@@await tree.process_frame
func run():
"""

static var assignment := RegEx.create_from_string("(?<![=!<>+\\-*/%&|^:])=(?!=)")


func _snippet(code: String, as_expression: bool) -> GDScript:
	var unit := "\t"
	for l in code.split("\n"):
		if l.begins_with(" "):
			unit = "    "
			break
	var src := SNIPPET_HEAD.replace("@@", unit)
	if as_expression:
		src += unit + "return " + code.strip_edges() + "\n"
	else:
		for l in code.split("\n"):
			src += unit + l + "\n"
		src += unit + "pass\n"
	var s := GDScript.new()
	s.source_code = src
	if s.reload() != OK:
		return null
	return s


func _eval(code: String) -> Dictionary:
	if code.strip_edges() == "":
		return {"ok": false, "error": "no code"}
	var s: GDScript = null
	var one_line := not code.strip_edges().contains("\n")
	var keyword := RegEx.create_from_string("^(var|const|for|while|if|match|return|pass|func|print|printerr|push_error|push_warning)\\b")
	var stripped := code.strip_edges()
	if one_line and keyword.search(stripped) == null and assignment.search(stripped.replace("==", "").replace("!=", "").replace("<=", "").replace(">=", "")) == null:
		var m := logger.mark()
		s = _snippet(code, true)
		if s == null:
			logger.rollback(m) # not an expression after all: try it as statements
	if s == null:
		s = _snippet(code, false)
	if s == null:
		return {"ok": false, "error": "the code does not compile (see errors)"}
	var inst = s.new()
	inst.scene = current_scene
	inst.tree = self
	inst.root = root
	var m := logger.mark()
	var r = await inst.run()
	if logger.script_error_since(m):
		return {"ok": false, "error": "the code stopped at an error (see errors)"}
	return {"ok": true, "result": _j(r, 0)}


func _key_event(name: String, down: bool) -> InputEventKey:
	var e := InputEventKey.new()
	var k := OS.find_keycode_from_string(name)
	e.keycode = (k & KEY_CODE_MASK) as Key
	e.physical_keycode = (k & KEY_CODE_MASK) as Key
	e.shift_pressed = (k & KEY_MASK_SHIFT) != 0
	e.ctrl_pressed = (k & KEY_MASK_CTRL) != 0
	e.alt_pressed = (k & KEY_MASK_ALT) != 0
	e.meta_pressed = (k & KEY_MASK_META) != 0
	e.pressed = down
	return e


func _events(req: Dictionary, down: bool) -> Array:
	var ev: Array = []
	if req.has("key"):
		var e := _key_event(str(req["key"]), down)
		if e.keycode == KEY_NONE:
			return []
		ev.append(e)
	elif req.has("action"):
		var a := InputEventAction.new()
		a.action = StringName(str(req["action"]))
		a.pressed = down
		a.strength = float(req.get("strength", 1.0)) if down else 0.0
		ev.append(a)
	elif req.has("click"):
		var p := Vector2(float(req["click"][0]), float(req["click"][1]))
		if down:
			var m := InputEventMouseMotion.new()
			m.position = p
			m.global_position = p
			ev.append(m)
		var b := InputEventMouseButton.new()
		b.button_index = {"left": MOUSE_BUTTON_LEFT, "right": MOUSE_BUTTON_RIGHT, "middle": MOUSE_BUTTON_MIDDLE}.get(str(req.get("button", "left")), MOUSE_BUTTON_LEFT)
		b.position = p
		b.global_position = p
		b.pressed = down
		ev.append(b)
	return ev


func _input_cmd(req: Dictionary) -> Dictionary:
	if req.has("move"):
		var m := InputEventMouseMotion.new()
		m.position = Vector2(float(req["move"][0]), float(req["move"][1]))
		m.global_position = m.position
		Input.parse_input_event(m)
		await process_frame
		return {"ok": true}
	if req.has("text"):
		for ch in str(req["text"]):
			for down in [true, false]:
				var e := InputEventKey.new()
				e.unicode = ch.unicode_at(0)
				e.keycode = OS.find_keycode_from_string(ch) if ch != " " else KEY_SPACE
				e.pressed = down
				Input.parse_input_event(e)
			await process_frame
		return {"ok": true}
	if not (req.has("key") or req.has("action") or req.has("click")):
		return {"ok": false, "error": "give key, action, click, move or text"}
	if req.has("key") and _events(req, true).is_empty():
		return {"ok": false, "error": "no key named '%s' (names as in Godot: W, Space, Enter, Shift, Left, Escape, F1, Ctrl+S)" % req["key"]}
	if req.has("action") and not InputMap.has_action(StringName(str(req["action"]))):
		return {"ok": false, "error": "no input action '%s'; the project's: %s" % [req["action"], ", ".join(PackedStringArray(InputMap.get_actions().map(func(a): return str(a)).filter(func(a): return not a.begins_with("ui_"))))]}
	if req.has("down"):
		for e in _events(req, bool(req["down"])):
			Input.parse_input_event(e)
		await process_frame # the events reach the game in the next frame
		return {"ok": true}
	for e in _events(req, true):
		Input.parse_input_event(e)
	if req.has("hold"):
		await _wait_seconds(float(req["hold"]))
	else:
		await _wait_seconds(2.0 / Engine.physics_ticks_per_second) # a tap: two physics ticks
	for e in _events(req, false):
		Input.parse_input_event(e)
	await physics_frame
	return {"ok": true}


func _drawn_frame() -> void:
	if int(ProjectSettings.get_setting("rendering/driver/threads/thread_model", 1)) == 2:
		await process_frame
	else:
		await RenderingServer.frame_post_draw


func _screenshot(req: Dictionary) -> Dictionary:
	if DisplayServer.get_name() == "headless":
		return {"ok": false, "error": "no pictures in a headless run (start it with a renderer)"}
	# Frames drawn before the picture: SDFGI and TAA converge over a few (milestone 337: 1-2 s a frame on lavapipe with
	# them, 0.4-0.6 s in a draft, where one frame is enough); a game drawing every frame has them converged already.
	var settle := int(req.get("settle", (1 if draft else 4) if draw_mode == "shots" else 0))
	var was_paused := paused
	paused = true # the game's time stands still while the picture settles (TAA, SDFGI, glow)
	if draft:
		Draft.apply_tree(root)
	_set_viewport_active(true)
	for i in maxi(0, settle):
		await process_frame
	await _drawn_frame()
	var img := root.get_texture().get_image()
	if draw_mode == "shots":
		_set_viewport_active(false)
	paused = was_paused
	var max_w := int(req.get("max_width", 0))
	if max_w > 0 and img.get_width() > max_w:
		img.resize(max_w, roundi(img.get_height() * float(max_w) / img.get_width()), Image.INTERPOLATE_LANCZOS)
	shots += 1
	var path := str(req.get("path", ""))
	if path == "":
		path = out_dir.path_join("shot_%03d.png" % shots)
	DirAccess.make_dir_recursive_absolute(path.get_base_dir())
	var err := img.save_png(path)
	if err != OK:
		return {"ok": false, "error": "could not write %s (%s)" % [path, error_string(err)]}
	# A flat picture (nothing drawn, a missing camera or light) says so.
	var small := img.duplicate() as Image
	small.resize(32, 18, Image.INTERPOLATE_BILINEAR)
	var lo := 1.0
	var hi := 0.0
	var sum := 0.0
	for y in 18:
		for x in 32:
			var l := small.get_pixel(x, y).get_luminance()
			lo = minf(lo, l)
			hi = maxf(hi, l)
			sum += l
	var r := {"ok": true, "path": ProjectSettings.globalize_path(path), "size": [img.get_width(), img.get_height()],
		"mean_luminance": snappedf(sum / 576.0, 0.001), "blank": hi - lo < 0.02}
	if root.get_camera_3d() == null and current_scene != null and (current_scene is Node3D or current_scene.find_children("*", "VisualInstance3D", true, false).size() > 0):
		r["hint"] = "no current Camera3D: nothing 3D is drawn (add one, or `capture` frames the scene for you)"
	return r


func _node_of(path: String) -> Node:
	if path == "" or path == ".":
		return current_scene
	if path.begins_with("/"):
		return root.get_node_or_null(path)
	return current_scene.get_node_or_null(path) if current_scene != null else null


func _describe(n: Node, depth: int, budget: Array) -> Dictionary:
	budget[0] -= 1
	var d := {"name": str(n.name), "class": n.get_class()}
	if n.get_script() != null:
		d["script"] = str((n.get_script() as Script).resource_path)
	if n is Node3D:
		var p := (n as Node3D).global_position
		d["position"] = [snappedf(p.x, 0.01), snappedf(p.y, 0.01), snappedf(p.z, 0.01)]
		if not (n as Node3D).visible:
			d["visible"] = false
	elif n is CanvasItem:
		if n is Control:
			var r := (n as Control).get_global_rect()
			d["rect"] = [roundi(r.position.x), roundi(r.position.y), roundi(r.size.x), roundi(r.size.y)]
		elif n is Node2D:
			var p2 := (n as Node2D).global_position
			d["position"] = [snappedf(p2.x, 0.1), snappedf(p2.y, 0.1)]
		if not (n as CanvasItem).visible:
			d["visible"] = false
	if "text" in n and typeof(n.get("text")) == TYPE_STRING and str(n.get("text")) != "":
		d["text"] = str(n.get("text")).left(80)
	var kids := n.get_children()
	if kids.is_empty():
		return d
	if depth <= 0 or budget[0] <= 0:
		d["children"] = kids.size()
		return d
	var out := []
	for c in kids:
		if budget[0] <= 0:
			out.append("... %d more" % (kids.size() - out.size()))
			break
		out.append(_describe(c, depth - 1, budget))
	d["children"] = out
	return d


func _tree(req: Dictionary) -> Dictionary:
	var n := _node_of(str(req.get("node", "")))
	if n == null:
		return {"ok": false, "error": "no node '%s'" % req.get("node", "")}
	return {"ok": true, "path": str(n.get_path()), "tree": _describe(n, int(req.get("depth", 3)), [int(req.get("max", 200))])}


func _member(cmd: String, req: Dictionary) -> Dictionary:
	var n := _node_of(str(req.get("node", "")))
	if n == null:
		return {"ok": false, "error": "no node '%s'" % req.get("node", "")}
	match cmd:
		"get":
			var prop := str(req.get("property", ""))
			return {"ok": true, "value": _j(n.get_indexed(NodePath(prop)), 0)}
		"set":
			var prop := str(req.get("property", ""))
			var old = n.get_indexed(NodePath(prop))
			n.set_indexed(NodePath(prop), _from_j(req.get("value"), old))
			return {"ok": true, "value": _j(n.get_indexed(NodePath(prop)), 0)}
		_:
			var method := str(req.get("method", ""))
			if not n.has_method(method):
				return {"ok": false, "error": "%s has no method %s" % [n.get_class(), method]}
			var r = await n.callv(method, req.get("args", []))
			return {"ok": true, "result": _j(r, 0)}


func _scripts(dir: String, out: Array) -> void:
	for f in DirAccess.get_files_at(dir):
		if f.get_extension() == "gd":
			out.append(dir.path_join(f))
	for d in DirAccess.get_directories_at(dir):
		if not d.begins_with("."):
			_scripts(dir.path_join(d), out)


func _reload() -> Dictionary:
	# The scene and its scripts read again from the disk (an agent edited them): a new instance in the old one's place.
	if current_scene != null:
		var old := current_scene
		root.remove_child(old)
		old.free()
	# The scene's loading reuses the scripts Godot keeps loaded: those whose text changed are recompiled first.
	var paths: Array = []
	_scripts("res://", paths)
	var reloaded: Array = []
	for p in paths:
		if not ResourceLoader.has_cached(p):
			continue
		var sc := ResourceLoader.get_cached_ref(p) as GDScript
		var text := FileAccess.get_file_as_string(p)
		if sc == null or text == sc.source_code:
			continue
		sc.source_code = text
		sc.reload(true)
		reloaded.append(p)
	var err := _load_scene()
	await process_frame
	if err != "":
		return {"ok": false, "error": err}
	return {"ok": true, "scene": scene_path, "scripts_reloaded": reloaded}


# ------------------------------------------------------------------ values to and from JSON

func _r(f: float) -> Variant:
	if is_nan(f) or is_inf(f):
		return str(f)
	return snappedf(f, 0.0001)


func _j(v, depth: int) -> Variant:
	match typeof(v):
		TYPE_NIL, TYPE_BOOL, TYPE_INT, TYPE_STRING:
			return v
		TYPE_FLOAT:
			return _r(v)
		TYPE_STRING_NAME, TYPE_NODE_PATH:
			return str(v)
		TYPE_VECTOR2, TYPE_VECTOR2I:
			return [_r(v.x), _r(v.y)]
		TYPE_VECTOR3, TYPE_VECTOR3I:
			return [_r(v.x), _r(v.y), _r(v.z)]
		TYPE_VECTOR4, TYPE_VECTOR4I, TYPE_QUATERNION:
			return [_r(v.x), _r(v.y), _r(v.z), _r(v.w)]
		TYPE_COLOR:
			return [_r(v.r), _r(v.g), _r(v.b), _r(v.a)]
		TYPE_RECT2, TYPE_RECT2I:
			return {"position": _j(v.position, depth), "size": _j(v.size, depth)}
		TYPE_TRANSFORM3D:
			return {"origin": _j(v.origin, depth), "euler_degrees": _j(v.basis.get_euler() * (180.0 / PI), depth), "scale": _j(v.basis.get_scale(), depth)}
		TYPE_OBJECT:
			if v == null or not is_instance_valid(v):
				return null
			if v is Node:
				return {"node": str((v as Node).get_path()), "class": (v as Node).get_class()}
			if v is Resource:
				return {"resource": (v as Object).get_class(), "path": (v as Resource).resource_path}
			return {"object": (v as Object).get_class()}
		TYPE_DICTIONARY:
			if depth > 4:
				return "{...}"
			var d := {}
			var i := 0
			for k in v:
				if i >= 200:
					d["..."] = "%d more" % (v.size() - 200)
					break
				d[str(k)] = _j(v[k], depth + 1)
				i += 1
			return d
		TYPE_ARRAY, TYPE_PACKED_BYTE_ARRAY, TYPE_PACKED_INT32_ARRAY, TYPE_PACKED_INT64_ARRAY, TYPE_PACKED_FLOAT32_ARRAY, \
		TYPE_PACKED_FLOAT64_ARRAY, TYPE_PACKED_STRING_ARRAY, TYPE_PACKED_VECTOR2_ARRAY, TYPE_PACKED_VECTOR3_ARRAY, \
		TYPE_PACKED_COLOR_ARRAY, TYPE_PACKED_VECTOR4_ARRAY:
			if depth > 4:
				return "[...]"
			var a := []
			for i in mini(v.size(), 200):
				a.append(_j(v[i], depth + 1))
			if v.size() > 200:
				a.append("... %d more" % (v.size() - 200))
			return a
	return str(v)


func _from_j(v, like) -> Variant:
	if typeof(v) == TYPE_STRING and typeof(like) != TYPE_STRING and typeof(like) != TYPE_STRING_NAME and typeof(like) != TYPE_NODE_PATH:
		var parsed = str_to_var(v) # "Vector3(1, 2, 3)", "Color(1, 0, 0)"
		if parsed != null:
			return parsed
	if typeof(v) == TYPE_ARRAY:
		var a: Array = v
		match typeof(like):
			TYPE_VECTOR2:
				return Vector2(a[0], a[1])
			TYPE_VECTOR2I:
				return Vector2i(a[0], a[1])
			TYPE_VECTOR3:
				return Vector3(a[0], a[1], a[2])
			TYPE_VECTOR3I:
				return Vector3i(a[0], a[1], a[2])
			TYPE_COLOR:
				return Color(a[0], a[1], a[2], a[3] if a.size() > 3 else 1.0)
	if typeof(like) == TYPE_INT and typeof(v) == TYPE_FLOAT:
		return int(v)
	return v
