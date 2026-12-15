extends Node3D
# Built the same every run (milestone 385): a flat FellowTerrain3D of 129 x 129 heights at 1 m and one foliage kind,
# 0.3 m boxes standing for grass, drawn as tufts of blades by the strand rasterizer within 12 m (decision 0422) and as
# the boxes from there to the 30 m range: the meshes hidden within the blades' range by their instance ranges
# (decision 0122), on Forward+ by its MultiMesh culling and (decision 0542) on Mobile by its vertex shader.

## Milestone 434: a FellowWind3D blowing (the scene blades_wind).
@export var wind := false


func _ready() -> void:
	var n := 129
	var t = ClassDB.instantiate("FellowTerrain3D")
	var layer = ClassDB.instantiate("FellowTerrainLayer")
	layer.albedo_color = Color(0.3, 0.26, 0.16)
	layer.roughness = 0.95
	t.layers = [layer]
	var h := Image.create(n, n, false, Image.FORMAT_RF)
	h.fill(Color(0, 0, 0))
	t.heightmap = h
	var g = ClassDB.instantiate("FellowTerrainFoliage")
	var box := BoxMesh.new()
	box.size = Vector3(0.1, 0.3, 0.1)
	var m := StandardMaterial3D.new()
	m.albedo_color = Color(0.35, 0.5, 0.15)
	box.material = m
	g.mesh = box
	g.density = 3.0
	g.range = 30.0
	g.strand_range = 12.0
	g.strand_blades = 16
	g.strand_spread = 0.15
	g.cast_shadows = false
	g.seed = 385
	t.foliage = [g]
	t.position = Vector3(-64, 0, -128)
	add_child(t)
	if wind:
		# (milestone 434, scene blades_wind: the blades swaying in a 10 m/s wind, its clock the frames' fixed step)
		var w = ClassDB.instantiate("FellowWind3D")
		w.speed = 10.0
		w.rotation_degrees = Vector3(0, 30, 0)
		w.sound_enabled = false
		add_child(w)
