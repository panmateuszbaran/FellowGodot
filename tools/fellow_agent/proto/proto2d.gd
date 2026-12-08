extends RefCounted
## The prototyping kit's 2D builders (milestone 349): a 2D game from code — a level drawn as text, a platformer
## character, enemies that walk and can be stomped, coins, a flag, a camera, a sky — with the 3D kit's game frame
## (game.gd: title, play, end, pause), HUD and screens (proto.gd) and sounds (sfx.gd).
##
##     extends "res://proto/game.gd"                  # the scene's root a Node2D
##     const P = preload("res://proto/proto.gd")
##     const P2 = preload("res://proto/proto2d.gd")
##     func _setup() -> void:
##         P2.sky(self)
##         var lv := P2.level(self, ["          o   ", "  P   =====   ", "##############"])
##         player = P2.Platformer.new()
##         add_child(player)
##         player.place(P2.feet(lv, "P"))
##         camera = P2.camera(player, lv.rect)
##
## The builders, by what they make:
##   world      P2.level(parent, rows, tile)       the level from text rows: "#" ground (grass on top), "=" a platform
##                                                you jump up through, "^" spikes (a hazard), "~" water (a hazard),
##                                                " " or "." air; any other character is a spot returned (P, o, E, G...).
##                                                Returns {"spots": {char: [centres]}, "hazards": [Area2D], "rect",
##                                                "tile", "node"}; P2.feet(level, "P") the first spot's floor point
##              P2.sky(parent, top, bottom)      a gradient behind everything, and hills that scroll slower
##   people     P2.Platformer.new()               run, jump (coyote time, a buffered press, a short hop when let
##                                                go early), hit(from) knocks back and blinks; signals jumped, landed
##              P2.Walker.new()                   an enemy walking to and fro, turning at walls and ledges;
##                                                meet(player) says "stomp" (and dies) or "hurt"
##              P2.figure(parent, color)          a rounded body with eyes, looking `facing`
##   things     P2.coin(parent, at)               a spinning coin (P.Group collects them: touch(position, radius))
##              P2.flag(parent, at)               a goal flag on a pole, its foot at `at`
##              P2.burst(parent, color)           sparks; P2.burst_at(sparks, at) fires them
##   view       P2.camera(target, rect, zoom)     a Camera2D on the target, smoothed, kept inside the level;
##              P2.shake(camera, strength)        a short shake
## Physics layers: the world LAYER_WORLD, the player LAYER_PLAYER, enemies LAYER_ENEMY (the player and enemies pass
## through each other: meet() decides what touching means).

const Platformer = preload("platformer.gd")
const Walker = preload("walker.gd")

const LAYER_WORLD := 1
const LAYER_PLAYER := 1 << 1
const LAYER_ENEMY := 1 << 2

const COLORS := {
	"ground": Color(0.42, 0.29, 0.2), "grass": Color(0.36, 0.72, 0.3), "platform": Color(0.72, 0.52, 0.32),
	"spikes": Color(0.86, 0.87, 0.92), "water": Color(0.25, 0.55, 0.9, 0.8), "edge": Color(0.0, 0.0, 0.0, 0.18),
}


## The level drawn by `rows` (strings, one per row of tiles `tile` px square, top first). `palette` overrides COLORS.
static func level(parent: Node, rows: Array, tile := 32.0, palette := {}) -> Dictionary:
	var colors := COLORS.duplicate()
	colors.merge(palette, true)
	var node := Node2D.new()
	node.name = "Level"
	parent.add_child(node)
	var spots := {}
	var hazards: Array = []
	var width := 0
	var at := func(x: int, y: int) -> String:
		return rows[y][x] if y >= 0 and y < rows.size() and x >= 0 and x < (rows[y] as String).length() else " "
	for y in rows.size():
		var row: String = rows[y]
		width = maxi(width, row.length())
		var x := 0
		while x < row.length():
			var c := row[x]
			if c in ["#", "=", "^", "~"]:
				var x0 := x
				while x < row.length() and row[x] == c:
					x += 1
				var r := Rect2(x0 * tile, y * tile, (x - x0) * tile, tile)
				match c:
					"#":
						_body(node, r, false)
						_rect(node, r, colors.ground)
						_rect(node, Rect2(r.position.x, r.end.y - 3.0, r.size.x, 3.0), colors.edge)
						# Grass on the tiles with air above.
						var g0 := -1
						for k in range(x0, x + 1):
							var open: bool = k < x and at.call(k, y - 1) != "#"
							if open and g0 < 0:
								g0 = k
							elif not open and g0 >= 0:
								_rect(node, Rect2(g0 * tile, y * tile, (k - g0) * tile, tile * 0.22), colors.grass)
								g0 = -1
					"=":
						var pr := Rect2(r.position, Vector2(r.size.x, tile * 0.3))
						_body(node, pr, true)
						_rect(node, pr, colors.platform)
						_rect(node, Rect2(pr.position.x, pr.end.y - 3.0, pr.size.x, 3.0), colors.edge)
					"^":
						var pts := PackedVector2Array()
						for k in range(x0, x):
							for s in 3:
								var sx := k * tile + s * tile / 3.0
								pts.append_array([Vector2(sx, r.end.y), Vector2(sx + tile / 6.0, r.end.y - tile * 0.55), Vector2(sx + tile / 3.0, r.end.y)])
						# One polygon per spike (Polygon2D draws one outline: its triangles as separate polygons).
						for k in range(0, pts.size(), 3):
							var sp := Polygon2D.new()
							sp.color = colors.spikes
							sp.polygon = pts.slice(k, k + 3)
							node.add_child(sp)
						hazards.append(_hazard(node, Rect2(r.position.x + 2.0, r.end.y - tile * 0.45, r.size.x - 4.0, tile * 0.45), "spikes"))
					"~":
						_rect(node, Rect2(r.position.x, r.position.y + tile * 0.25, r.size.x, tile * 0.75), colors.water)
						hazards.append(_hazard(node, Rect2(r.position.x, r.position.y + tile * 0.4, r.size.x, tile * 0.6), "water"))
				continue
			if c != " " and c != ".":
				if not spots.has(c):
					spots[c] = []
				spots[c].append(Vector2((x + 0.5) * tile, (y + 0.5) * tile))
			x += 1
	return {"spots": spots, "hazards": hazards, "rect": Rect2(0, 0, width * tile, rows.size() * tile), "tile": tile, "node": node}


## The floor point under the `n`th spot marked `c` (a tile's bottom middle): where a body's feet go.
static func feet(lv: Dictionary, c: String, n := 0) -> Vector2:
	return lv.spots[c][n] + Vector2(0, lv.tile * 0.5)


static func _rect(parent: Node, r: Rect2, color: Color) -> Polygon2D:
	var p := Polygon2D.new()
	p.color = color
	p.polygon = PackedVector2Array([r.position, Vector2(r.end.x, r.position.y), r.end, Vector2(r.position.x, r.end.y)])
	parent.add_child(p)
	return p


static func _body(parent: Node, r: Rect2, one_way: bool) -> StaticBody2D:
	var b := StaticBody2D.new()
	b.collision_layer = LAYER_WORLD
	b.collision_mask = 0
	b.position = r.get_center()
	var cs := CollisionShape2D.new()
	var s := RectangleShape2D.new()
	s.size = r.size
	cs.shape = s
	cs.one_way_collision = one_way
	b.add_child(cs)
	parent.add_child(b)
	return b


static func _hazard(parent: Node, r: Rect2, kind: String) -> Area2D:
	var a := Area2D.new()
	a.name = kind.capitalize()
	a.collision_layer = 0
	a.collision_mask = LAYER_PLAYER
	a.position = r.get_center()
	a.set_meta("kind", kind)
	var cs := CollisionShape2D.new()
	var s := RectangleShape2D.new()
	s.size = r.size
	cs.shape = s
	a.add_child(cs)
	parent.add_child(a)
	return a


## A gradient sky behind everything (a CanvasLayer under the world) and two rows of hills that scroll at 0.2 and 0.45 of
## the camera's speed (Parallax2D).
static func sky(parent: Node, top := Color(0.36, 0.62, 0.95), bottom := Color(0.78, 0.9, 1.0), hills := Color(0.45, 0.66, 0.48)) -> CanvasLayer:
	var layer := CanvasLayer.new()
	layer.name = "Sky"
	layer.layer = -10
	var g := Gradient.new()
	g.set_color(0, top)
	g.set_color(1, bottom)
	var gt := GradientTexture2D.new()
	gt.gradient = g
	gt.fill_from = Vector2(0, 0)
	gt.fill_to = Vector2(0, 1)
	gt.width = 4
	gt.height = 256
	var tr := TextureRect.new()
	tr.texture = gt
	tr.stretch_mode = TextureRect.STRETCH_SCALE
	tr.set_anchors_preset(Control.PRESET_FULL_RECT)
	tr.mouse_filter = Control.MOUSE_FILTER_IGNORE
	layer.add_child(tr)
	parent.add_child(layer)
	for i in 2:
		var px := Parallax2D.new()
		px.name = "Hills%d" % i
		px.scroll_scale = Vector2(0.2 + 0.25 * i, 0.6 + 0.2 * i)
		px.repeat_size = Vector2(1600, 0)
		px.repeat_times = 3
		px.z_index = -50 + i
		var poly := Polygon2D.new()
		poly.color = hills.lerp(top, 0.45 - 0.3 * i)
		var pts := PackedVector2Array([Vector2(0, 900)])
		for k in 33:
			var x := k * 50.0
			pts.append(Vector2(x, 330.0 + 70.0 * i - 90.0 * absf(sin(x * 0.0021 + i * 1.7)) - 30.0 * sin(x * 0.011 + i)))
		pts.append(Vector2(1600, 900))
		poly.polygon = pts
		px.add_child(poly)
		parent.add_child(px)
	return layer


## A rounded body `size` px (its feet at the parent's origin) in `color`, with two eyes on the side it faces (+x; flip the
## parent's scale.x to look left). Returns the body's Node2D.
static func figure(parent: Node, color: Color, size := Vector2(24, 30)) -> Node2D:
	var f := Node2D.new()
	f.name = "Figure"
	var body := Polygon2D.new()
	body.color = color
	var pts := PackedVector2Array()
	var rad := minf(size.x, size.y) * 0.42 # the corners' radius (more than half the height: a polygon crossing itself)
	for k in 24: # a rounded rectangle: four quarter circles
		var corner := int(k / 6.0)
		var a := (corner + (k % 6) / 5.0) * PI / 2.0
		var cx := size.x / 2.0 - rad if corner == 0 or corner == 3 else -size.x / 2.0 + rad
		var cy := -rad if corner < 2 else -size.y + rad
		pts.append(Vector2(cx + cos(a) * rad, cy + sin(a) * rad))
	body.polygon = pts
	f.add_child(body)
	for e in 2:
		var eye := Polygon2D.new()
		eye.color = Color.WHITE
		var c := Vector2(size.x * (0.08 + 0.26 * e), -size.y * 0.68)
		eye.polygon = _circle(c, size.x * 0.13, 10)
		f.add_child(eye)
		var pupil := Polygon2D.new()
		pupil.color = Color(0.1, 0.1, 0.15)
		pupil.polygon = _circle(c + Vector2(size.x * 0.05, 0), size.x * 0.065, 8)
		f.add_child(pupil)
	parent.add_child(f)
	return f


static func _circle(c: Vector2, r: float, n := 16) -> PackedVector2Array:
	var pts := PackedVector2Array()
	for k in n:
		pts.append(c + Vector2.from_angle(TAU * k / n) * r)
	return pts


## A coin at `at` (its centre), spinning (a tween, paused with the game).
static func coin(parent: Node, at: Vector2, color := Color(1.0, 0.82, 0.2), radius := 9.0) -> Node2D:
	var n := Node2D.new()
	n.name = "Coin"
	n.position = at
	var outer := Polygon2D.new()
	outer.color = color.darkened(0.25)
	outer.polygon = _circle(Vector2.ZERO, radius, 16)
	n.add_child(outer)
	var inner := Polygon2D.new()
	inner.color = color
	inner.polygon = _circle(Vector2(-radius * 0.1, -radius * 0.1), radius * 0.72, 16)
	n.add_child(inner)
	parent.add_child(n)
	var t := n.create_tween().set_loops()
	t.tween_property(n, "scale:x", 0.15, 0.4).set_trans(Tween.TRANS_SINE)
	t.tween_property(n, "scale:x", 1.0, 0.4).set_trans(Tween.TRANS_SINE)
	return n


## A goal flag, its pole's foot at `at`.
static func flag(parent: Node, at: Vector2, color := Color(0.95, 0.3, 0.3), height := 96.0) -> Node2D:
	var n := Node2D.new()
	n.name = "Flag"
	n.position = at
	_rect(n, Rect2(-2, -height, 4, height), Color(0.9, 0.9, 0.92))
	var cloth := Polygon2D.new()
	cloth.color = color
	cloth.polygon = PackedVector2Array([Vector2(2, -height), Vector2(40, -height + 13), Vector2(2, -height + 26)])
	n.add_child(cloth)
	parent.add_child(n)
	return n


## Sparks to fire with burst_at().
static func burst(parent: Node, color := Color(1.0, 0.9, 0.4), amount := 16) -> CPUParticles2D:
	var p := CPUParticles2D.new()
	p.name = "Sparks"
	p.emitting = false
	p.one_shot = true
	p.amount = amount
	p.lifetime = 0.45
	p.explosiveness = 1.0
	p.spread = 180.0
	p.initial_velocity_min = 80.0
	p.initial_velocity_max = 180.0
	p.gravity = Vector2(0, 400)
	p.scale_amount_min = 2.0
	p.scale_amount_max = 4.0
	p.color = color
	p.z_index = 10
	parent.add_child(p)
	return p


static func burst_at(p: CPUParticles2D, at: Vector2) -> void:
	p.global_position = at
	p.restart()


## A Camera2D under `target` (it follows), smoothed, kept inside `rect` (the level's), `zoom` times the window's pixels.
static func camera(target: Node2D, rect: Rect2, zoom := 1.5) -> Camera2D:
	var c := Camera2D.new()
	c.name = "Camera"
	c.zoom = Vector2(zoom, zoom)
	c.position = Vector2(0, -40)
	c.position_smoothing_enabled = true
	c.position_smoothing_speed = 7.0
	c.limit_left = int(rect.position.x)
	c.limit_top = int(rect.position.y)
	c.limit_right = int(rect.end.x)
	c.limit_bottom = int(rect.end.y)
	c.drag_horizontal_enabled = true
	c.drag_left_margin = 0.12
	c.drag_right_margin = 0.12
	target.add_child(c)
	c.make_current()
	return c


## Shakes `cam` for `seconds` by up to `strength` px.
static func shake(cam: Camera2D, strength := 8.0, seconds := 0.25) -> void:
	var t := cam.create_tween()
	var steps := maxi(2, int(seconds / 0.04))
	for k in steps:
		var f := 1.0 - float(k) / steps
		t.tween_property(cam, "offset", Vector2(randf_range(-1, 1), randf_range(-1, 1)) * strength * f, 0.04)
	t.tween_property(cam, "offset", Vector2.ZERO, 0.04)
