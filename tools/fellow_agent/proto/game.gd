extends Node
## The prototyping kit's game (milestone 342; a 2D game's too since milestone 349: the scene's root a Node2D): a title screen, play, an end screen, restart and pause, so that a game's
## script is its world and its rules. Extend it and fill in the hooks:
##
##     extends "res://proto/game.gd"
##     const P = preload("res://proto/proto.gd")
##
##     func _setup() -> void:            # once: the world, `player`, `camera`, the HUD on `ui`; title and texts
##         title = "Fireflies"
##         ...
##     func _reset() -> void:            # each new round (before the title too): positions, scores, timers
##     func _play(dt: float) -> void:    # each physics frame of play: the rules; finish(true, ...) ends the round
##     func _idle(dt: float) -> void:    # each physics frame on the title and end screens (things moving behind them)
##
## start() begins a round (the title's button, the start action or jump on the title, restart during play or at the
## end); finish(win, heading, text) shows the end screen; pause toggles a pause screen (the scene tree paused; this
## node and the UI go on). `mode` is "title", "play", "paused" or "end"; `play_time` the round's seconds.
## Set `player` (a P.Character, a P2.Platformer...) and `camera` (a P.FollowCamera or P.FirstPersonCamera, a Camera2D)
## and it turns their control on in play and off outside it, puts the camera on the player at a reset (snap(), or a
## Camera2D's reset_smoothing()); set `hud` and it hides it on the title.
## use_camera(c) switches the view (the third-person, top-down and first-person cameras of milestone 345).
## The default actions (P.DEFAULT_INPUT) are added before _setup().

const _P = preload("proto.gd")

var title := "Game" ## the title screen's heading
var subtitle := "" ## the title screen's text
var controls := "WASD / arrows: move    Space: jump    Shift: run    Q / E: camera" ## its hint
var start_text := "Play (Enter)"
var again_text := "Again (R)"
var pause_text := "Paused"
var resume_text := "Resume (Esc)"
var accent := Color(1.0, 0.84, 0.35) ## the buttons' and titles' colour

var mode := "title"
var play_time := 0.0
var won := false

# Untyped, so that the game reaches their own members (player.velocity, camera.yaw, hud.left).
var ui: Control ## the UI's root (the kit's theme): build the HUD on it
var hud ## a Control (P.hud()): hidden on the title
var player ## a P.Character: controllable only in play
var camera ## a P.FollowCamera: controllable only in play; snap() on a reset
var title_screen: _P.Screen
var end_screen: _P.Screen
var pause_screen: _P.Screen


func _ready() -> void:
	# This node answers the pause key while the tree is paused; what the game adds under it pauses.
	process_mode = Node.PROCESS_MODE_ALWAYS
	for c in get_children():
		_pausable(c)
	child_entered_tree.connect(_pausable)
	_P.input(_P.DEFAULT_INPUT)
	ui = _P.ui(self, accent)
	_setup()
	ui.theme = _P.theme(accent) # _setup() may have changed it
	title_screen = _P.screen(ui, title, subtitle, start_text, start, controls, accent, 84)
	title_screen.name = "TitleScreen"
	end_screen = _P.screen(ui, "", "", again_text, start, "", accent, 56)
	end_screen.name = "EndScreen"
	pause_screen = _P.screen(ui, pause_text, "", resume_text, toggle_pause, "", accent, 56)
	pause_screen.name = "PauseScreen"
	_reset()
	_show("title")
	call_deferred("_snap_camera")


func _pausable(n: Node) -> void:
	if not n is CanvasLayer and n.process_mode == Node.PROCESS_MODE_INHERIT:
		n.process_mode = Node.PROCESS_MODE_PAUSABLE


## A new round.
func start() -> void:
	get_tree().paused = false
	_reset()
	play_time = 0.0
	won = false
	_show("play")
	_snap_camera()


func _snap_camera() -> void:
	if camera == null:
		return
	if camera.has_method("snap"):
		camera.snap()
	elif camera.has_method("reset_smoothing"):
		camera.reset_smoothing() # a Camera2D: straight to its target


## The round's end: the end screen with `heading` (in `color`, or the accent) and `text`.
func finish(win: bool, heading: String, text := "", color: Variant = null) -> void:
	won = win
	end_screen.say(heading, text, color if color != null else accent)
	_show("end")


## Makes `c` the view: the current camera, the one the player walks by, controllable in play; it looks the way the
## camera before it did (their `yaw`).
func use_camera(c: Node) -> void:
	if camera != null and camera != c:
		if "controllable" in camera:
			camera.controllable = false
		if "yaw" in camera and "yaw" in c:
			c.yaw = camera.yaw
	camera = c
	c.make_current()
	if player != null and "camera" in player:
		player.camera = c
	if "controllable" in c:
		c.controllable = mode == "play"
	if c.has_method("snap"):
		c.snap()


func toggle_pause() -> void:
	if mode == "play":
		get_tree().paused = true
		_show("paused")
	elif mode == "paused":
		get_tree().paused = false
		_show("play")


func _show(m: String) -> void:
	mode = m
	title_screen.visible = m == "title"
	end_screen.visible = m == "end"
	pause_screen.visible = m == "paused"
	if hud != null:
		hud.visible = m != "title"
	for n in [player, camera]:
		if n != null and "controllable" in n:
			n.controllable = m == "play"


func _unhandled_input(e: InputEvent) -> void:
	if e.is_echo():
		return
	if mode == "title" and (e.is_action_pressed("start") or e.is_action_pressed("jump")):
		start()
	elif (mode == "play" or mode == "end") and e.is_action_pressed("restart"):
		start()
	elif mode == "end" and e.is_action_pressed("start"):
		start()
	elif e.is_action_pressed("pause"):
		toggle_pause()


func _physics_process(dt: float) -> void:
	if get_tree().paused:
		return # paused (by the player, or by a tool that holds the game still while it takes a picture)
	if mode == "play":
		play_time += dt
		_play(dt)
	else:
		_idle(dt)


# ------------------------------------------------------------------ the game's

func _setup() -> void:
	pass


func _reset() -> void:
	pass


func _play(_dt: float) -> void:
	pass


func _idle(_dt: float) -> void:
	pass
