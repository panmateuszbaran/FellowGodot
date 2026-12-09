extends SceneTree
# Milestone 359 (decision 0516): a sun with a FellowLightFunction3D freed together with its light function and its
# texture (as the editor check's warnings do, a node queued for deletion with its children). The frame after, the passes
# drawn before the lights are updated (the sun's shadows) still had the freed texture: "Texture (binding: 65, index 0)
# is not a valid texture", no uniform set, a draw without it. Prints FREED after the free; nothing else is expected
# in the log after it.
#   godot --path benchmarks/tools/light_function -s freed.gd --resolution 320x180 2>&1 | grep -A20 FREED
var _f := 0
var _box: Node3D


func _initialize() -> void:
	var w := Node3D.new()
	root.add_child(w)
	var cam := Camera3D.new()
	cam.position = Vector3(0, 2, 5)
	w.add_child(cam)
	var mi := MeshInstance3D.new()
	mi.mesh = BoxMesh.new()
	w.add_child(mi)
	_box = Node3D.new()
	w.add_child(_box)
	var sun := DirectionalLight3D.new()
	sun.shadow_enabled = true
	_box.add_child(sun)
	var lf = ClassDB.instantiate("FellowLightFunction3D")
	lf.set("texture", GradientTexture2D.new())
	sun.add_child(lf)


func _process(_d: float) -> bool:
	_f += 1
	if _f == 3:
		_box.queue_free()
		print("FREED")
	return _f > 10
