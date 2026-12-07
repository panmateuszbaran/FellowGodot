extends Control
## A tiny game for the live and play self-tests (milestone 337): Space counts, the "jump" action counts its held
## ticks, the game's time is kept from physics ticks.

var count := 0
var jump_ticks := 0
var elapsed := 0.0
@onready var label: Label = $Label


func _unhandled_input(e: InputEvent) -> void:
	if e is InputEventKey and e.pressed and not e.echo and e.physical_keycode == KEY_SPACE:
		count += 1
		label.text = "Count: %d" % count


func _physics_process(delta: float) -> void:
	elapsed += delta
	if Input.is_action_pressed("jump"):
		jump_ticks += 1


func add(n: int) -> int:
	count += n
	label.text = "Count: %d" % count
	return count
