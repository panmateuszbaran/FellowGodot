extends Node3D
## FellowEngine's image regression suite: FellowGICover3D (milestone 294, decision 0437). A gallery open to the sun on
## its front, four folded curtains gathered at their hems hung between its columns under covers: SDFGI's rays go past the
## cloth's cells where the covers' masks are open. The camera inside at the gallery's end, along it and the curtains.

## Off (or the project setting fellow_regression/gi_covers false): the curtains without covers, for looking at the
## difference (the suite renders them under covers).
@export var covers := true


func _material(c: Color, p_double := false) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = c
	m.roughness = 0.9
	if p_double:
		m.cull_mode = BaseMaterial3D.CULL_DISABLED
	return m


func _box(p_from: Vector3, p_to: Vector3, p_mat: Material) -> void:
	var mi := MeshInstance3D.new()
	var b := BoxMesh.new()
	b.size = p_to - p_from
	mi.mesh = b
	mi.material_override = p_mat
	mi.position = (p_from + p_to) * 0.5
	add_child(mi)


## A curtain p_width wide, p_height long above p_anchor (its edge by a column), folded and gathered towards it.
func _curtain(p_anchor: Vector3, p_width: float, p_height: float, p_side: float, p_mat: Material) -> void:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var nu := 60
	var nv := 24
	var top := p_anchor.y + p_height
	var verts := []
	for j in range(nv + 1):
		var v := float(j) / float(nv)
		var gather := smoothstep(0.35, 0.8, v)
		var width := p_width * (1.0 - 0.65 * gather)
		for i in range(nu + 1):
			var u := float(i) / float(nu)
			var z := p_anchor.z + (0.04 + 0.08 * v) * sin(TAU * 7.0 * u)
			verts.append(Vector3(p_anchor.x + p_side * u * width, top - v * p_height, z))
	for j in range(nv):
		for i in range(nu):
			var a: Vector3 = verts[j * (nu + 1) + i]
			var b: Vector3 = verts[j * (nu + 1) + i + 1]
			var c: Vector3 = verts[(j + 1) * (nu + 1) + i]
			var d: Vector3 = verts[(j + 1) * (nu + 1) + i + 1]
			for p in [a, b, c, b, d, c]:
				st.add_vertex(p)
	st.index()
	st.generate_normals()
	var mi := MeshInstance3D.new()
	mi.mesh = st.commit()
	mi.material_override = p_mat
	if not covers:
		add_child(mi)
		return
	var cover := FellowGICover3D.new()
	cover.name = "Cover%d" % get_child_count()
	var centre := Vector3(p_anchor.x + p_side * p_width * 0.5, p_anchor.y + p_height * 0.5, p_anchor.z)
	cover.position = centre
	cover.size = Vector3(p_width + 0.3, p_height + 0.1, 0.4)
	mi.position = -centre
	cover.add_child(mi)
	add_child(cover)


func _ready() -> void:
	covers = covers and bool(ProjectSettings.get_setting("fellow_regression/gi_covers", true))
	var stone := _material(Color(0.7, 0.66, 0.58))
	_box(Vector3(-6, -0.1, -4), Vector3(6, 0, 6), stone) # the floor, out into the sun
	_box(Vector3(-6, 0, -4.3), Vector3(6, 4.5, -4), stone) # the back wall
	_box(Vector3(-6, 4, -4), Vector3(6, 4.5, 0.3), stone) # the roof
	_box(Vector3(-6.3, 0, -4.3), Vector3(-6, 4.5, 0.3), stone) # the end walls
	_box(Vector3(6, 0, -4.3), Vector3(6.3, 4.5, 0.3), stone)
	for x in [-3.0, 0.0, 3.0]:
		_box(Vector3(x - 0.25, 0, -0.25), Vector3(x + 0.25, 4, 0.25), stone)
	var red := _material(Color(0.7, 0.12, 0.1), true)
	var green := _material(Color(0.12, 0.5, 0.15), true)
	_curtain(Vector3(-2.7, 0.2, 0.45), 1.4, 3.7, 1.0, red)
	_curtain(Vector3(-0.3, 0.2, 0.45), 1.4, 3.7, -1.0, green)
	_curtain(Vector3(0.3, 0.2, 0.45), 1.4, 3.7, 1.0, green)
	_curtain(Vector3(2.7, 0.2, 0.45), 1.4, 3.7, -1.0, red)
	if covers:
		_check_masks()


## The masks from the meshes (made at the end of the frame the covers enter the tree): each curtain covers 3.75 of its
## box's 6.46 m² (its width 1.4 m less 65 % of it gathered between 35 and 80 % of its height). A mask that misses the
## cloth, or covers the box whole, fails the suite even where the picture would hide it.
func _check_masks() -> void:
	await get_tree().process_frame
	await get_tree().process_frame
	for c in get_children():
		if c is FellowGICover3D:
			var coverage: float = c.get_coverage()
			if absf(coverage - 0.58) > 0.02:
				push_error("gi_cover: %s's mask covers %.3f of its box, not 0.58" % [c.name, coverage])
