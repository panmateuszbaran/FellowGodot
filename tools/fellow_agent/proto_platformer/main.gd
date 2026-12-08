extends "res://proto/game.gd"
## The prototyping kit's 2D example (milestone 349): a platformer level drawn as text — coins, two walkers to stomp,
## spikes, water, a pit and a flag at the end; three hearts.

const P = preload("res://proto/proto.gd")
const P2 = preload("res://proto/proto2d.gd")
const LEVEL := [
	"#                                                              #",
	"#                                                              #",
	"#                                                              #",
	"#                                                              #",
	"#                                                              #",
	"#                                                              #",
	"#                                                              #",
	"#                                                              #",
	"#                                                              #",
	"#      ooo               o            o o o              o   G #",
	"#     =====             ###      o   ======     o     o    #####",
	"#            oo         ###                             ########",
	"#  P                E   ###                 E        ###########",
	"#############  #################^^^############~~~##############",
	"#############  #################################################",
]

var lv: Dictionary
var coins := P.Group.new()
var walkers: Array = []
var goal := Vector2.ZERO
var hearts := 3
var sfx := {}
var sparks: CPUParticles2D
var info: Label
var life: Label


func _setup() -> void:
	title = "Hop"
	subtitle = "Coins, walkers to stomp, spikes and water, and a flag at the end."
	controls = "A / D: run    Space / W: jump (hold it: higher)    Esc: pause"
	P2.sky(self)
	lv = P2.level(self, LEVEL)
	for at in lv.spots.o:
		coins.add(P2.coin(self, at))
	goal = P2.feet(lv, "G")
	P2.flag(self, goal)
	for k in lv.spots.E.size():
		var w := P2.Walker.new()
		add_child(w)
		w.place(P2.feet(lv, "E", k))
		walkers.append(w)
	var pl := P2.Platformer.new()
	add_child(pl)
	player = pl
	camera = P2.camera(pl, lv.rect)
	sparks = P2.burst(self)
	for n in ["coin", "jump", "hit", "blip", "win", "lose"]:
		sfx[n] = P.sound(self, n, -4.0)
	pl.jumped.connect(sfx.jump.play)
	var h := P.hud(ui)
	hud = h
	info = P.label(h.left, "")
	life = P.label(h.right, "", 26, Color(1.0, 0.4, 0.4))


func _reset() -> void:
	coins.reset()
	hearts = 3
	player.place(P2.feet(lv, "P"))
	for w in walkers:
		w.place(w.home)


func _hurt(from: Vector2) -> void:
	if player.hit(from):
		hearts -= 1
		sfx.hit.play()
		P2.shake(camera)


func _play(_dt: float) -> void:
	for c in coins.touch(player.global_position + Vector2(0, -15), 22.0):
		P2.burst_at(sparks, c.node.position)
		sfx.coin.play()
	for w in walkers:
		match w.meet(player):
			"stomp":
				player.bounce()
				sfx.blip.play()
				P2.burst_at(sparks, w.global_position)
			"hurt":
				_hurt(w.global_position)
	for hz in lv.hazards:
		if hz.overlaps_body(player):
			_hurt(hz.global_position)
	if player.global_position.y > lv.rect.end.y + 64.0: # down the pit
		hearts -= 1
		sfx.hit.play()
		player.place(P2.feet(lv, "P"))
		camera.reset_smoothing()
	info.text = "Coins %d / %d    %.1f s" % [coins.taken(), coins.items.size(), play_time]
	life.text = P.hearts(maxi(hearts, 0), 3)
	if hearts <= 0:
		finish(false, "Out of hearts", "%d of %d coins." % [coins.taken(), coins.items.size()], Color(1.0, 0.55, 0.45))
		sfx.lose.play()
	elif player.global_position.distance_to(goal) < 36.0:
		finish(true, "The flag!", "%d of %d coins in %.1f s." % [coins.taken(), coins.items.size(), play_time])
		sfx.win.play()
