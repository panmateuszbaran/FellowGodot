extends Node3D
# Built the same every run (milestone 384): a flat FellowTerrain3D of 129 x 129 heights at 1 m and one foliage kind,
# small green boxes handing over to a baked-impostor stand-in (a blue quad) at 18 m, dithered over 2 m on each side
# (decision 0257), the quads shrinking out over the last 6 m of the kind's 45 m range (decision 0172): the MultiMesh
# instance ranges (decision 0122) that Forward+'s culling applies, and (decision 0541) Mobile's vertex shader.


func _ready() -> void:
	var n := 129
	var t = ClassDB.instantiate("FellowTerrain3D")
	var layer = ClassDB.instantiate("FellowTerrainLayer")
	layer.albedo_color = Color(0.55, 0.5, 0.4)
	layer.roughness = 0.9
	t.layers = [layer]
	var h := Image.create(n, n, false, Image.FORMAT_RF)
	h.fill(Color(0, 0, 0))
	t.heightmap = h
	var splat := Image.create(n, n, false, Image.FORMAT_RGBA8)
	splat.fill(Color(0, 0, 0, 0))
	t.splat_map = splat
	var f = ClassDB.instantiate("FellowTerrainFoliage")
	var box := BoxMesh.new()
	box.size = Vector3(0.5, 0.8, 0.5)
	var bmat := StandardMaterial3D.new()
	bmat.albedo_color = Color(0.3, 0.6, 0.25)
	box.material = bmat
	f.mesh = box
	f.density = 0.25
	f.range = 45.0
	f.fade_distance = 6.0
	f.seed = 384
	var quad := QuadMesh.new()
	quad.size = Vector2(0.6, 0.8)
	quad.center_offset = Vector3(0, 0.4, 0)
	var qmat := StandardMaterial3D.new()
	qmat.albedo_color = Color(0.2, 0.3, 0.9)
	quad.material = qmat
	f.impostor = quad
	f.impostor_distance = 18.0
	f.impostor_fade = 2.0
	t.foliage = [f]
	t.position = Vector3(-64, 0, -128)
	add_child(t)
