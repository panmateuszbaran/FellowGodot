extends Node3D
## The prototyping kit's footprints in FellowEngine's snow (milestone 374): a left and a right FellowSnowTracker3D put
## down in turn every `step` metres its parent walks, each staying where it was put (top level) while the other
## steps, turned the way the parent faces (its `facing`, a yaw, as the kit's characters keep it). P.Character and
## P.Enemy carry one ("Feet"); without FellowEngine it is an empty node.

@export var step := 0.7 ## m between a print and the next (the other foot's)
@export var spread := 0.12 ## m: half the distance between the feet
var _feet: Array[Node3D] = []
var _last := Vector3.ZERO
var _travel := 0.0
var _next := 0
var _lifted := -1 ## the foot lifted (pressing nothing for a frame: no groove to where it is put), or -1
var _lifted_frame := 0
var _down := false ## the feet put down where the parent first is (not where it was made: placed after)


func _init(foot_radius := 0.07, foot_length := 0.14) -> void:
	name = "Feet"
	if not ClassDB.class_exists(&"FellowSnowTracker3D"):
		return
	for side in 2:
		var t: Node3D = ClassDB.instantiate(&"FellowSnowTracker3D")
		t.name = ["Left", "Right"][side]
		t.set("radius", foot_radius)
		t.set("length", foot_length)
		t.set("contact_height", 0.25)
		t.top_level = true
		t.set("enabled", false)
		add_child(t)
		_feet.append(t)


## Moves the meshes under `root` still on the default render layer (1) to the kit's layer of moving things alone
## (P.RENDER_MOVING, layer 20): the rain's and snow's shelter (P.weather) does not take them for roofs. Meshes on other
## layers (a first-person camera's own body, layer 19) are left as they are.
static func draw_as_moving(root: Node) -> void:
	var meshes := root.find_children("*", "GeometryInstance3D", true, false)
	if root is GeometryInstance3D:
		meshes.append(root)
	for n in meshes:
		if (n as GeometryInstance3D).layers == 1:
			(n as GeometryInstance3D).layers = 1 << 19


func _ready() -> void:
	draw_as_moving(get_parent())


# Foot `side` down beside the parent, turned its way.
func _put(side: int) -> void:
	var body := get_parent() as Node3D
	var yaw: float = body.get("facing") if "facing" in body else body.global_rotation.y
	var right := Vector3(cos(yaw), 0.0, -sin(yaw))
	_feet[side].global_transform = Transform3D(Basis(Vector3.UP, yaw), body.global_position + right * (spread if side == 1 else -spread))


func _process(_dt: float) -> void:
	if _feet.is_empty():
		return
	var p := (get_parent() as Node3D).global_position
	if not _down:
		_down = true
		_last = p
		for side in 2:
			_put(side)
			_feet[side].set("enabled", true)
		return
	var d := Vector2(p.x - _last.x, p.z - _last.z).length()
	_last = p
	if d > 2.0:
		_travel = 0.0 # put somewhere else: both feet there
		for side in 2:
			_put(side)
		return
	if _lifted >= 0 and Engine.get_process_frames() > _lifted_frame:
		_put(_lifted)
		_feet[_lifted].set("enabled", true)
		_lifted = -1
	_travel += d
	if _travel >= step and _lifted < 0:
		_travel = 0.0
		_lifted = _next
		_lifted_frame = Engine.get_process_frames()
		_feet[_lifted].set("enabled", false)
		_next = 1 - _next
