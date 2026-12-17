extends Node3D
## FellowEngine's image regression suite (milestone 453, decision 0611): hair's back faces keep their front's normal.
## Two caps of white hair (spheres' tops open below, drawn from both sides, a texture of strands with gaps between them,
## built here from a fixed seed: no file), blended at their edges after a depth pre-pass as the showcase's hair is, under
## a sun from above and the sky, seen from a little below: their insides show under their rims and through the gaps.
## Left, a material without hair's fibres: its back faces' normals flipped towards the eye, as stock draws them. Right,
## BaseMaterial3D.hair: the back faces keep the cap's outward normal, lit as the outside of the hair there is.

const SIZE := 256


func _strands() -> ImageTexture:
	var img := Image.create_empty(SIZE, SIZE, false, Image.FORMAT_RGBA8)
	var rng := RandomNumberGenerator.new()
	rng.seed = 453
	# Each column's brightness, and its alpha: strands of 2-5 texels with gaps of 1-3 between them.
	var shade := PackedFloat32Array()
	var alpha := PackedFloat32Array()
	var x := 0
	while x < SIZE:
		var width := rng.randi_range(2, 5)
		var v := rng.randf_range(0.65, 1.0)
		for i in width:
			shade.append(v)
			alpha.append(1.0 if i > 0 and i < width - 1 else 0.5)
		for i in rng.randi_range(1, 3):
			shade.append(v)
			alpha.append(0.0)
		x += width
	for y in SIZE:
		for c in SIZE:
			var xs := posmod(c + int(2.0 * sin(y * 0.05)), SIZE)
			var v := shade[xs] * 0.85
			var a := alpha[xs]
			img.set_pixel(c, y, Color(v, v, v * 0.95, a).linear_to_srgb() if a > 0.0 else Color(0, 0, 0, 0))
	img.generate_mipmaps()
	return ImageTexture.create_from_image(img)


## A cap of hair: a sphere's surface down to 0.3 of its radius below its middle, open below.
func _shell() -> ArrayMesh:
	var sphere := SphereMesh.new()
	sphere.radius = 0.5
	sphere.height = 1.0
	sphere.radial_segments = 64
	sphere.rings = 32
	var arrays := sphere.get_mesh_arrays()
	var verts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
	var index: PackedInt32Array = arrays[Mesh.ARRAY_INDEX]
	var kept := PackedInt32Array()
	for t in range(0, index.size(), 3):
		if verts[index[t]].y > -0.15 and verts[index[t + 1]].y > -0.15 and verts[index[t + 2]].y > -0.15:
			kept.append_array([index[t], index[t + 1], index[t + 2]])
	arrays[Mesh.ARRAY_INDEX] = kept
	var mesh := ArrayMesh.new()
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	return mesh


func _cap(p_hair: bool, p_texture: Texture2D) -> MeshInstance3D:
	var mesh := _shell()
	var mat := StandardMaterial3D.new()
	mat.albedo_texture = p_texture
	mat.uv1_scale = Vector3(3, 2, 1)
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA_DEPTH_PRE_PASS
	mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	mat.roughness = 0.4
	mat.metallic_specular = 0.3
	mat.anisotropy_enabled = true
	mat.anisotropy = 0.8
	mat.hair = p_hair
	mesh.surface_set_material(0, mat)
	var mi := MeshInstance3D.new()
	mi.mesh = mesh
	return mi


func _ready() -> void:
	var env := WorldEnvironment.new()
	var e := Environment.new()
	e.background_mode = Environment.BG_SKY
	e.sky = Sky.new()
	e.sky.sky_material = ProceduralSkyMaterial.new()
	e.tonemap_mode = Environment.TONE_MAPPER_FILMIC
	env.environment = e
	add_child(env)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-60, -30, 0)
	sun.shadow_enabled = true
	add_child(sun)
	var tex := _strands()
	for i in 2:
		var cap := _cap(i == 1, tex)
		cap.position = Vector3(-0.62 + 1.24 * i, 0.0, 0.0)
		add_child(cap)
	var cam := Camera3D.new()
	cam.name = "Camera"
	cam.fov = 40.0
	add_child(cam)
	cam.position = Vector3(0.0, -0.45, 2.3)
	cam.look_at(Vector3(0.0, 0.05, 0.0), Vector3.UP)
	cam.current = true
