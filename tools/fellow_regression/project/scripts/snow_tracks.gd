extends Node3D
## FellowEngine's image regression suite: tracks in deep snow on dark stone (milestone 394, decision 0551) — a
## FellowSnowTracker3D walked across the snow (by the frames' fixed step: the same place at the same frame), and a groove
## pressed with FellowRain3D.stamp(), under a dimmed sun so that the snow's shading is not clipped.

var _t := 0.0


func _process(p_delta: float) -> void:
	_t += p_delta
	$Tracker.position.x = -2.5 + 2.4 * minf(_t, 2.0)
	if _t > 0.2 and _t - p_delta <= 0.2:
		$Weather.stamp(Vector3(-2.0, 0.0, -0.5), Vector3(1.5, 0.0, -1.5), 0.12, -1.0)
