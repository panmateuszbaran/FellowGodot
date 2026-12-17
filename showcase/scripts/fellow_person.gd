@tool
class_name FellowPerson
extends RefCounted
## Milestone 232: a MakeHuman person (tools/fellow_characters/make_characters.py: CC0 bodies, skins, hair and clothes,
## their bones named after Godot's humanoid profile) worn over the mannequin of rooftops/npc.tscn. The mannequin keeps
## its skeleton and everything that drives it (its clips, motion matching, foot placement, physical animation); its
## mesh is hidden, and a RetargetModifier3D under its skeleton hands every pose to the person's skeleton, its rests
## different (its rests first turned to the mannequin's silhouette); it keeps its own height, the hips' motion scaled to
## it. Its materials for the engine: the skin with subsurface scattering, the hair, the
## eyebrows and eyelashes cut by their alpha, the eyes wet.

const SKIN_SSS := 0.35
## Milestone 448 (decision 0606): with rendering/fellow/shading/sss_real_size (on in the showcase) the scattering's
## strength is the size of its kernel (Jimenez's skin profile) in the skin's own millimetres: 1 is skin. SKIN_SSS was a
## share of the screen, several times wider than skin scatters.
const SKIN_SSS_REAL_SIZE := 1.0
const ALPHA_CUT := 0.45
const HAIR_ROUGHNESS := 0.8
const HAIR_SPECULAR := 0.25
## The hair's drawing: 1 (milestone 236) blended at its edges after an opaque pre-pass, 0 cut by its alpha (232-235).
static var hair_mode := 1
## Milestone 241: the clothes' fabric (suits, felt hats) with a sheen (BaseMaterial3D.sheen, decision 0383): its
## colour CLOTH_SHEEN times the clothes' tint, its roughness CLOTH_SHEEN_ROUGHNESS.
static var cloth_sheen := true
const CLOTH_SHEEN := 0.3
const CLOTH_SHEEN_ROUGHNESS := 0.5
## Milestone 243: the skin by region (tools/fellow_characters/make_skin_maps.py, decision 0385) — its roughness (lips,
## eyelids, the T-zone glossier than the body), a second sharper lobe for its oil (the clearcoat), the light through the
## ears from behind. Off: one roughness for the whole body (232-242).
static var skin_maps := true
const SKIN_OIL := 0.2 # the clearcoat's strength at the map's full value
const SKIN_OIL_ROUGHNESS := 0.5
const SKIN_TRANSMITTANCE := Color(0.95, 0.32, 0.22)
## Milestone 446 (decision 0604): the skin's specular as two lobes (BaseMaterial3D.dual_specular, Unreal's 0.75 and 1.3
## times the roughness, 85 % and 15 %) in place of the clearcoat for its oil: Godot's clearcoat squeezes its roughness
## into 0.001-0.1 (a car's lacquer), so SKIN_OIL_ROUGHNESS's 0.5 drew a near mirror, a plastic hotspot on the forehead.
## Off: the oil as a clearcoat (243-445).
static var skin_dual_specular := true
static var _skin_textures: Array[Texture2D] = []


## p_match_height: the person scaled so that its hips stand at the mannequin's (the player: its hands and feet where
## the traversal puts the mannequin's, on the holds and ledges); otherwise its own height.
static func dress(p_npc: Node3D, p_person: PackedScene, p_rng: RandomNumberGenerator = null, p_match_height := false) -> Node3D:
	var skel := p_npc.find_child("Skeleton3D", true, false) as Skeleton3D
	if skel == null or p_person == null:
		return null
	var person := p_person.instantiate() as Node3D
	var pskel := person.find_child("Skeleton3D", true, false) as Skeleton3D
	if pskel == null:
		person.free()
		return null
	# The mannequin's own meshes hidden (its skeleton stays: it is what the animation drives).
	for c in skel.get_children():
		if c is MeshInstance3D:
			(c as MeshInstance3D).visible = false
	# The person's skeleton (with its meshes) moved out of its glTF scene, under the retargeting modifier.
	pskel.get_parent().remove_child(pskel)
	person.free()
	# Its rests turned to the mannequin's silhouette and its motion scale set before it goes under the modifier (which
	# caches both skeletons' rests when a child skeleton arrives).
	var profile := SkeletonProfileHumanoid.new()
	_match_silhouette(pskel, skel)
	# Its own height kept: the hips' motion (bobbing, crouching) scaled by the ratio of the hips' heights.
	var hips_m := skel.find_bone("Hips")
	var hips_p := pskel.find_bone("Hips")
	if hips_m >= 0 and hips_p >= 0:
		var hm := skel.get_bone_global_rest(hips_m).origin.y
		var hp := pskel.get_bone_global_rest(hips_p).origin.y
		if hm > 0.01 and hp > 0.01:
			pskel.motion_scale = skel.motion_scale * hp / hm
			if p_match_height:
				pskel.scale = Vector3.ONE * (hm / hp)
	var retarget := RetargetModifier3D.new()
	retarget.name = "Person"
	retarget.profile = profile
	skel.add_child(retarget)
	pskel.transform = Transform3D(Basis.from_scale(pskel.scale), Vector3())
	retarget.add_child(pskel)
	if p_match_height:
		_contact_ik(pskel, skel)
	# Its clothes dyed from the city's age's dyes, one for its hair (from p_rng: twins in a crowd dressed apart).
	var dye_seed := 0
	var hair_tint := Color.WHITE
	if p_rng:
		dye_seed = p_rng.randi() % 9973
		hair_tint = Color.from_hsv(0.08, p_rng.randf_range(0.0, 0.3), p_rng.randf_range(0.55, 1.0))
	for mi in pskel.find_children("*", "MeshInstance3D", true, false):
		_materials(mi as MeshInstance3D, dye_seed, hair_tint, p_person.resource_path.get_basename())
		if skirt_weights and SKIRT_GARMENTS.any(func(g: String) -> bool: return String(mi.name).contains(g)):
			_skirt_weights(mi as MeshInstance3D)
	_face(pskel, skel, p_rng)
	if parts_lod:
		_small_parts(pskel)
	if strand_hair:
		_strands(pskel, p_person.resource_path.get_basename() + "_hair.json", hair_tint, p_match_height)
	return pskel


## Milestone 451 (decision 0609): the materials the people are dressed in, for Godot's shader baker. They are made at
## run time from the imported meshes' (above), so no resource of an export holds them and their shaders compiled at a
## player's first start (240 shader variants, 27 s of the cloud's two CPUs). Every person under res://people/ dressed
## once as dress() dresses them: materials that differ only in their parameters (dyes, tints) share a shader, so one
## dress each covers the crowd. rooftops_crowd.gd's _fellow_bake_materials() returns them to the baker. (This script is a
## tool for it: in the editor a script that is not one keeps its static variables uninitialised, and the materials made
## there lacked the skin's, hair's and cloth's features.)
static var _baking := false # (bake_materials(): what changes a material's textures or a mesh but not its shader, skipped)


static func bake_materials() -> Array:
	var out := []
	var dir := DirAccess.open("res://people")
	if dir == null:
		return out
	_baking = true
	for f in dir.get_files():
		if f.get_extension() != "glb":
			continue
		var scene := load("res://people/" + f) as PackedScene
		if scene == null:
			continue
		var person := scene.instantiate() as Node3D
		for mi in person.find_children("*", "MeshInstance3D", true, false):
			var m3 := mi as MeshInstance3D
			_materials(m3, 0, Color.WHITE, "res://people/" + f.get_basename())
			for i in m3.get_surface_override_material_count():
				var m := m3.get_surface_override_material(i)
				if m:
					out.append(m)
		person.free()
	_baking = false
	return out


## Milestone 290: a long gown skinned as a skirt (decision 0430). MakeHuman's clothes take their weights from the body
## under them, so Giulia's gown followed each leg as trousers do — walking, it parted over the leading leg (the thigh
## and the boot through it) — and its hanging sleeves followed the forearms rigidly (wings swung out at the hips). Below
## the hips the gown's weights are made a skirt's (the hips', and down it more of the thighs': each side its own thigh,
## the middle between them, the shins a little at the hem), blended into its own over the hips; a sleeve's drape hangs
## partly from the chest, more of it the lower it hangs below the forearm. The skin's buffer is rewritten in place once
## per mesh (every person wearing it shares it).
static var skirt_weights := true
const SKIRT_GARMENTS := ["goddess_dress"]
static var skirt_leg_top := 1.0 # the thighs' share (the rest the hips') at the hip joints (less: the thigh through it)
static var skirt_leg_hem := 1.0 # ... at the floor
static var skirt_band := 0.06 # m: across the middle the share goes from one thigh to the other within this of it
static var skirt_shin := 0.6 # the shins' share of the legs' at the floor (from the knees down)
static var drape_body := 0.8 # the share of a sleeve's lowest point that hangs from the chest
const DRAPE_LENGTH := 0.3 # m below the forearm where drape_body is reached
static var _reweighted := {}

static func _skirt_weights(p_mi: MeshInstance3D) -> void:
	var mesh := p_mi.mesh as ArrayMesh
	var skin := p_mi.skin
	if mesh == null or skin == null or _reweighted.has(mesh.get_rid()):
		return
	_reweighted[mesh.get_rid()] = true
	var skel := p_mi.get_node_or_null(p_mi.skeleton) as Skeleton3D
	# The binds: their bones' names and rests in the mesh's space.
	var nb := skin.get_bind_count()
	var bind := {}
	var arm := PackedByteArray()
	arm.resize(nb)
	var rest := PackedVector3Array()
	rest.resize(nb)
	for i in nb:
		var n := String(skin.get_bind_name(i))
		if n.is_empty() and skel and skin.get_bind_bone(i) >= 0:
			n = skel.get_bone_name(skin.get_bind_bone(i))
		bind[n] = i
		rest[i] = skin.get_bind_pose(i).affine_inverse().origin
		for k in ["Arm", "Hand", "Thumb", "Index", "Middle", "Ring", "Little"]:
			if n.contains(k):
				arm[i] = 1
	for n in ["Hips", "LeftUpperLeg", "RightUpperLeg", "LeftLowerLeg", "RightLowerLeg", "UpperChest", "LeftLowerArm",
			"RightLowerArm", "LeftHand", "RightHand"]:
		if not bind.has(n):
			return
	var hips: int = bind["Hips"]
	var thigh := [bind["LeftUpperLeg"], bind["RightUpperLeg"]]
	var shin := [bind["LeftLowerLeg"], bind["RightLowerLeg"]]
	var forearm := [[rest[bind["LeftLowerArm"]], rest[bind["LeftHand"]]], [rest[bind["RightLowerArm"]], rest[bind["RightHand"]]]]
	var chest: int = bind["UpperChest"]
	var hip_y := (rest[thigh[0]].y + rest[thigh[1]].y) * 0.5
	var knee_y := (rest[shin[0]].y + rest[shin[1]].y) * 0.5
	var left_x := signf(rest[thigh[0]].x - rest[thigh[1]].x) # (the left side's sign along x)
	for s in mesh.get_surface_count():
		var verts: PackedVector3Array = mesh.surface_get_arrays(s)[Mesh.ARRAY_VERTEX]
		var data: PackedByteArray = RenderingServer.mesh_get_surface(mesh.get_rid(), s).get("skin_data", PackedByteArray())
		var count := verts.size()
		if count == 0 or data.size() % count != 0:
			continue
		var stride := data.size() / count # (the bones' u16s, then the weights' unorm16s)
		var per := stride / 4
		for v in count:
			var o := v * stride
			var w := {}
			var arm_share := 0.0
			for j in per:
				var wj := float(data.decode_u16(o + 2 * per + 2 * j)) / 65535.0
				if wj > 0.0:
					var b := data.decode_u16(o + 2 * j)
					w[b] = w.get(b, 0.0) + wj
					if arm[b]:
						arm_share += wj
			var p := verts[v]
			var mix := {}
			if arm_share < 0.5:
				# The skirt: blended in over the hips, from 5 cm above their joints to 10 cm below.
				var s_in := clampf((hip_y + 0.05 - p.y) / 0.15, 0.0, 1.0)
				if s_in <= 0.0:
					continue
				var u := clampf((hip_y - p.y) / hip_y, 0.0, 1.0)
				var t := lerpf(skirt_leg_top, skirt_leg_hem, u)
				var side := clampf(0.5 + left_x * p.x / (2.0 * skirt_band), 0.0, 1.0)
				var sh := skirt_shin * clampf((knee_y - p.y) / knee_y, 0.0, 1.0)
				for b in w:
					mix[b] = w[b] * (1.0 - s_in)
				var scheme := {hips: 1.0 - t}
				for k in 2:
					var share := t * (side if k == 0 else 1.0 - side)
					scheme[thigh[k]] = scheme.get(thigh[k], 0.0) + share * (1.0 - sh)
					scheme[shin[k]] = scheme.get(shin[k], 0.0) + share * sh
				for b in scheme:
					mix[b] = mix.get(b, 0.0) + scheme[b] * s_in
			else:
				# A sleeve: below its forearm (at rest) a share hangs from the chest.
				var fa: Array = forearm[0 if p.x * left_x > 0.0 else 1]
				var seg: Vector3 = fa[1] - fa[0]
				var q: Vector3 = fa[0] + seg * clampf((p - fa[0]).dot(seg) / seg.length_squared(), 0.0, 1.0)
				var hang := drape_body * clampf((q.y - p.y) / DRAPE_LENGTH, 0.0, 1.0)
				if hang <= 0.0:
					continue
				for b in w:
					mix[b] = w[b] * (1.0 - hang)
				mix[chest] = mix.get(chest, 0.0) + hang
			# The four heaviest kept, normalised.
			var keys := mix.keys()
			keys.sort_custom(func(a, b) -> bool: return mix[a] > mix[b])
			var total := 0.0
			for j in mini(per, keys.size()):
				total += mix[keys[j]]
			for j in per:
				var b: int = keys[j] if j < keys.size() else 0
				var wj: float = mix[keys[j]] / total if j < keys.size() and total > 0.0 else 0.0
				data.encode_u16(o + 2 * j, b)
				data.encode_u16(o + 2 * per + 2 * j, int(roundf(wj * 65535.0)))
		RenderingServer.mesh_surface_update_skin_region(mesh.get_rid(), s, 0, data)


## Milestone 247: the person's small parts — eyes, eyebrows, eyelashes, teeth, tongue: five of its nine meshes, each a
## draw call in every pass. The eyes, brows, teeth and tongue cast no shadow (inside the head, or flat on the skin; the
## lashes still do: they shade the eyes), the mouth's are not drawn beyond MOUTH_RANGE (behind the lips), the brows'
## and lashes' beyond FACE_RANGE (under a pixel).
static var parts_lod := true
const MOUTH_RANGE := 8.0 # m
const FACE_RANGE := 30.0 # m

static func _small_parts(p_person: Skeleton3D) -> void:
	for mi in p_person.find_children("*", "MeshInstance3D", true, false):
		var m := mi as MeshInstance3D
		var n := String(m.name).to_lower()
		var mouth := n.contains("teeth") or n.contains("tongue")
		var face := n.contains("eyebrow") or n.contains("eyelash")
		var eyes := n.contains("high-poly") or n.contains("low-poly")
		if not (mouth or face or eyes):
			continue
		if not n.contains("eyelash"):
			m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF # (the lashes shade the eyes: kept)
		if mouth:
			m.visibility_range_end = MOUTH_RANGE
		elif face:
			m.visibility_range_end = FACE_RANGE


## Milestone 244: the hair as strands (FellowHair3D, decision 0386) over its cards, from the guides traced from the
## person's MakeHuman hair (<name>_hair.json: tools/fellow_characters/hair_guides.py). The guides are in the model's
## space; the head bone's bind pose takes them into its own, so that they ride the head as its skin does. The cards stay
## under them, darker (the hair's inner layers, which the strands shade), and are what is left of it far away
## (STRAND_LOD: the strands thin out beyond it).
static var strand_hair := false # (milestone 244: FellowHair3D with traced guides — not yet better than the cards at play distances)
## Milestone 286: the strands drawn by the strand rasterizer (FellowHair3D.render_mode STRANDS, decision 0418) instead
## of its ribbons (which then cast the shadows only).
static var strand_rasterized := false
static var strand_simulated := true # (milestone 286: off, the strands keep their traced shape — person_look.gd --strand_sim=0)
## Milestone 330 (decision 0482): the strands' clump (locks towards their tips) and frizz (m), person_look.gd --clump=,
## --frizz=; 0: as before.
static var strand_clump := 0.0
static var strand_frizz := 0.0
const STRANDS := 24000
const STRAND_LOD := 3.0 # m
const STRAND_SIMULATION := 12.0 # m
const CARD_UNDER := 0.75 # the cards' albedo under the strands
const STRAND_HOLD := 0.05 # m (milestone 286: the strands within it of the head move with it — FellowHair3D.hold_distance)
static var _hair_cache := {}

## Milestone 455 (decision 0613): each guide's colour from the hair cards it was traced from, at its root and at its tip
## (FellowHair3D.guide_colors): the cards' texture at the nearest of their vertices to the guide's first and last thirds.
## One colour for the whole hair (the json's root and tip colours, medians) drew Rosa's white crown mid-grey.
static var strand_card_colors := true
## Milestone 456 (decision 0614): the rasterized strands lit as the cards are, as fibres (FellowHair3D.shading).
static var strand_fibres := true
const GUIDE_COLOR_REACH := 0.03 # m


static func _guide_colors(p_person: Skeleton3D, p_data: Dictionary, p_tint: Color) -> PackedColorArray:
	# The hair cards: the surface whose material blends (not the brows, lashes or eyes), and its texture's colours at its
	# vertices (the texture's colour under its transparent texels filled at import: decision 0610).
	var verts := PackedVector3Array()
	var cols := PackedColorArray()
	for mi in p_person.find_children("*", "MeshInstance3D", true, false):
		var mesh := (mi as MeshInstance3D).mesh
		if mesh == null:
			continue
		for i in mesh.get_surface_count():
			var m := mesh.surface_get_material(i) as BaseMaterial3D
			if m == null or m.transparency == BaseMaterial3D.TRANSPARENCY_DISABLED or m.albedo_texture == null:
				continue
			var n := m.resource_name
			if n.contains("eyebrow") or n.contains("eyelash") or n.contains("high-poly") or n.contains("low-poly"):
				continue
			var img := m.albedo_texture.get_image()
			if img == null:
				continue
			if img.is_compressed():
				img.decompress()
			var arrays := mesh.surface_get_arrays(i)
			var vs: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
			var uvs: PackedVector2Array = arrays[Mesh.ARRAY_TEX_UV]
			if uvs.size() != vs.size():
				continue
			var w := img.get_width()
			var h := img.get_height()
			for v in vs.size():
				var uv := uvs[v]
				var c := img.get_pixel(clampi(int(fposmod(uv.x, 1.0) * w), 0, w - 1), clampi(int(fposmod(uv.y, 1.0) * h), 0, h - 1))
				verts.append(vs[v])
				cols.append(Color(c.r, c.g, c.b) * m.albedo_color)
	if verts.is_empty():
		return PackedColorArray()
	var grid := {}
	for v in verts.size():
		var k := Vector3i((verts[v] / GUIDE_COLOR_REACH).floor())
		if not grid.has(k):
			grid[k] = PackedInt32Array()
		grid[k].append(v)
	var out := PackedColorArray()
	var r2 := GUIDE_COLOR_REACH * GUIDE_COLOR_REACH
	for g in p_data["guides"]:
		var n: int = g.size()
		var ends := [Color(), Color()]
		var weights := [0.0, 0.0]
		for k in n:
			var q := Vector3(g[k][0], g[k][1], g[k][2])
			var end := 0 if k < n / 3 else (1 if k >= n - n / 3 else -1)
			if end < 0:
				continue
			var home := Vector3i((q / GUIDE_COLOR_REACH).floor())
			for dx in range(-1, 2):
				for dy in range(-1, 2):
					for dz in range(-1, 2):
						var list: Variant = grid.get(home + Vector3i(dx, dy, dz))
						if list == null:
							continue
						for j: int in list:
							var d2 := q.distance_squared_to(verts[j])
							if d2 < r2:
								var wt := 1.0 / (d2 + 1e-6)
								ends[end] += cols[j] * wt
								weights[end] += wt
		for e in 2:
			var fallback: Array = p_data["root_color" if e == 0 else "tip_color"] # (no card within reach)
			var c: Color = ends[e] / weights[e] if weights[e] > 0.0 else Color(fallback[0], fallback[1], fallback[2])
			out.append(Color(c.r, c.g, c.b, 1.0) * p_tint)
	return out


static func _strands(p_person: Skeleton3D, p_json: String, p_tint: Color, p_player: bool) -> void:
	if not ClassDB.class_exists(&"FellowHair3D") or not FileAccess.file_exists(p_json):
		return
	var data: Dictionary = _hair_cache.get(p_json, {})
	if data.is_empty():
		var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(p_json))
		if not parsed is Dictionary or int(parsed.get("points", 0)) < 2:
			return
		data = parsed
		_hair_cache[p_json] = data
	var head := p_person.find_bone("Head")
	if head < 0:
		return
	# The head's bind pose (model space to the bone's) from a skinned mesh of the person.
	var bind := Transform3D()
	var found := false
	for mi in p_person.find_children("*", "MeshInstance3D", true, false):
		var skin := (mi as MeshInstance3D).skin
		if skin == null:
			continue
		for i in skin.get_bind_count():
			if skin.get_bind_name(i) == &"Head" or skin.get_bind_bone(i) == head:
				bind = skin.get_bind_pose(i)
				found = true
				break
		if found:
			break
	if not found:
		return
	var pts := PackedVector3Array()
	for g in data["guides"]:
		for q in g:
			pts.append(bind * Vector3(q[0], q[1], q[2]))
	var att := BoneAttachment3D.new()
	att.name = "HairAttachment"
	att.bone_name = "Head"
	p_person.add_child(att)
	var hair: Node3D = ClassDB.instantiate(&"FellowHair3D")
	hair.name = "Strands"
	var hc: Array = data["head_center"]
	hair.set("scalp_center", bind * Vector3(hc[0], hc[1], hc[2]))
	hair.set("scalp_radius", float(data.get("head_radius", 0.085)))
	hair.set("collision_margin", 0.004)
	hair.set("segments", int(data["points"]) - 1)
	hair.set("guide_shape_points", int(data["points"]))
	hair.set("guide_shapes", pts)
	hair.set("strand_count", STRANDS)
	hair.set("spread", 1.0)
	hair.set("length_variation", 0.15)
	hair.set("stiffness", 0.7)
	hair.set("hold_distance", STRAND_HOLD)
	hair.set("lod_distance", STRAND_LOD)
	hair.set("simulation_distance", STRAND_SIMULATION)
	var rc: Array = data["root_color"]
	var tc: Array = data["tip_color"]
	hair.set("root_color", Color(rc[0], rc[1], rc[2]) * p_tint * 0.8)
	hair.set("tip_color", Color(tc[0], tc[1], tc[2]) * p_tint)
	if strand_card_colors:
		var colors := _guide_colors(p_person, data, p_tint)
		if not colors.is_empty():
			hair.set("guide_colors", colors)
	hair.set("root_width", 0.2)
	hair.set("tip_width", 0.08)
	hair.set("self_shadow", 0.6 if p_player else 0.0)
	if strand_clump > 0.0:
		hair.set("clump", strand_clump)
	if strand_frizz > 0.0:
		hair.set("frizz", strand_frizz)
	if strand_rasterized:
		hair.set("render_mode", 1) # FellowHair3D.RENDER_MODE_STRANDS
		if strand_fibres:
			hair.set("shading", 1) # FellowHair3D.SHADING_FIBRES (milestone 456: as the cards, decision 0607)
			hair.set("fibre_roughness", HAIR_FIBRE_ROUGHNESS)
	if not strand_simulated:
		hair.set("simulating", false)
	att.add_child(hair)
	# The cards under the strands, darker.
	for mi in p_person.find_children("*", "MeshInstance3D", true, false):
		var m := mi as MeshInstance3D
		for i in m.get_surface_override_material_count():
			var mat := m.get_surface_override_material(i) as StandardMaterial3D
			if mat and mat.transparency == BaseMaterial3D.TRANSPARENCY_ALPHA_DEPTH_PRE_PASS:
				mat.albedo_color *= Color(CARD_UNDER, CARD_UNDER, CARD_UNDER)
				if strand_rasterized:
					# (milestone 286: the rasterized strands are composited before the transparent pass, and write their
					# depth where they cover half a pixel: cards drawn after them with a depth pre-pass would be hidden
					# there, the colour behind them the sky's — cut by their alpha instead, opaque under the strands)
					mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA_SCISSOR
					mat.alpha_scissor_threshold = 0.5


## Milestone 234: a face for a person made with the face's shapes (ARKit's 52, MakeHuman's Faceunits): a
## FellowFaceAnimator named "Face" on the body, the eyebrows, eyelashes, teeth and tongue following it; blinking, its
## mouth talking when `talking` is set. Milestone 235: with the rig's eye bones, its gaze (the face's `look_target_path`,
## saccades without one) turns the eyes (fellow_person_eyes.gd on the mannequin's skeleton, after the hand-over), and
## a "pain" expression beside the built-in ones.
const PAIN := {"brow_down_left": 0.8, "brow_down_right": 0.8, "brow_inner_up": 0.35, "eye_squint_left": 0.7,
		"eye_squint_right": 0.7, "cheek_squint_left": 0.6, "cheek_squint_right": 0.6, "nose_sneer_left": 0.5,
		"nose_sneer_right": 0.5, "mouth_wide": 0.45}

static func _face(p_person: Skeleton3D, p_mannequin: Skeleton3D, p_rng: RandomNumberGenerator) -> void:
	var body: MeshInstance3D = null
	var followers: Array = []
	for mi in p_person.find_children("*", "MeshInstance3D", true, false):
		var m := (mi as MeshInstance3D)
		if m.mesh == null or m.find_blend_shape_by_name(&"jawOpen") < 0 and m.find_blend_shape_by_name(&"eyeBlinkLeft") < 0:
			continue
		var mat := m.mesh.surface_get_material(0)
		if body == null and mat and mat.resource_name.ends_with(".body"):
			body = m
		else:
			followers.append(m)
	if body == null or not ClassDB.class_exists(&"FellowFaceAnimator"):
		return
	var face: Node = ClassDB.instantiate(&"FellowFaceAnimator")
	face.name = "Face"
	p_person.add_child(face)
	face.set("mesh_path", face.get_path_to(body))
	var paths: Array[NodePath] = []
	for f in followers:
		paths.append(face.get_path_to(f))
	face.set("follower_paths", paths)
	face.set("seed", p_rng.randi() if p_rng else 0)
	face.set("expressions", {"pain": PAIN})
	var eyes: SkeletonModifier3D = load("res://scripts/fellow_person_eyes.gd").new()
	eyes.name = "PersonEyes"
	if eyes.call("setup", p_person, face):
		face.set("gaze", true)
		p_mannequin.add_child(eyes)
	else:
		face.set("gaze", false)
		eyes.free()


## The player's hands and feet put where the mannequin's are (milestone 233): the arms' and legs' proportions differ (the
## hands hanging from a ledge 11-16 cm off it), so right after the pose is handed over a two-bone IK takes each of the
## person's limbs to the mannequin's hand or foot (fellow_person_contacts.gd, on the mannequin's skeleton after the
## RetargetModifier3D).
static func _contact_ik(p_person: Skeleton3D, p_mannequin: Skeleton3D) -> void:
	var contacts: SkeletonModifier3D = load("res://scripts/fellow_person_contacts.gd").new()
	contacts.name = "PersonContacts"
	contacts.call("setup", p_person, p_mannequin)
	p_mannequin.add_child(contacts)


## The person's retargeting runs after the mannequin's other modifiers (added later: a head's look, the falling bodies):
## moved back to the last place.
static func keep_last(p_skeleton: Skeleton3D) -> void:
	for n in [^"Person", ^"PersonContacts", ^"PersonEyes"]:
		var r := p_skeleton.get_node_or_null(n)
		if r:
			p_skeleton.move_child(r, -1)


## The person's limbs' rests turned bone by bone (parents first) so that each points where the mannequin's does: MPFB's
## rest is an A-pose (arms 45 degrees down, legs apart), the mannequin's a T-pose, and RetargetModifier3D hands over each
## bone's turn from its rest — from different rests the arms end up 45 degrees off (crossed over the body). The trunk,
## neck and head keep theirs (their small tilts are the body's own), and so do the clavicles (milestone 253, decision
## 0394: the mannequin's rise 9 degrees, MPFB's fall 6-10 — turned to the mannequin's, every person's shoulders were
## shrugged 16-20 degrees, about 5 cm). Only the rests change, not the skin's binds: at rest the person stands as the
## mannequin does.
const LIMB_TAILS := {"UpperArm": "LowerArm", "LowerArm": "Hand", "Hand": "MiddleProximal",
		"ThumbMetacarpal": "ThumbProximal", "ThumbProximal": "ThumbDistal", "IndexProximal": "IndexIntermediate",
		"IndexIntermediate": "IndexDistal", "MiddleProximal": "MiddleIntermediate", "MiddleIntermediate": "MiddleDistal",
		"RingProximal": "RingIntermediate", "RingIntermediate": "RingDistal", "LittleProximal": "LittleIntermediate",
		"LittleIntermediate": "LittleDistal", "UpperLeg": "LowerLeg", "LowerLeg": "Foot", "Foot": "Toes"}


static func _match_silhouette(p_person: Skeleton3D, p_mannequin: Skeleton3D) -> void:
	var n := p_person.get_bone_count()
	var global := []
	global.resize(n)
	for b in n:
		global[b] = p_person.get_bone_global_rest(b)
	for b in n: # (bones are listed after their parents)
		var bname := p_person.get_bone_name(b)
		var side := "Left" if bname.begins_with("Left") else "Right" if bname.begins_with("Right") else ""
		var part := bname.trim_prefix(side)
		if side == "" or not LIMB_TAILS.has(part):
			continue
		var tail := side + String(LIMB_TAILS[part])
		var mb := p_mannequin.find_bone(bname)
		var pt := p_person.find_bone(tail)
		var mt := p_mannequin.find_bone(tail)
		if mb < 0 or pt < 0 or mt < 0:
			continue
		var g: Transform3D = global[b]
		var dir_p := ((global[pt] as Transform3D).origin - g.origin).normalized() # (the tail where the parents' turns left it)
		var dir_m := (p_mannequin.get_bone_global_rest(mt).origin - p_mannequin.get_bone_global_rest(mb).origin).normalized()
		if dir_p.length_squared() < 0.5 or dir_m.length_squared() < 0.5 or dir_p.dot(dir_m) > 0.99999:
			continue
		g.basis = Basis(Quaternion(dir_p, dir_m)) * g.basis
		global[b] = g
		# The descendants follow (their local rests unchanged).
		for c in range(b + 1, n):
			if _descends(p_person, c, b):
				global[c] = (global[p_person.get_bone_parent(c)] as Transform3D) * p_person.get_bone_rest(c)
	for b in n:
		var parent := p_person.get_bone_parent(b)
		var local: Transform3D = (global[b] as Transform3D) if parent < 0 else (global[parent] as Transform3D).affine_inverse() * (global[b] as Transform3D)
		p_person.set_bone_rest(b, local)
	p_person.reset_bone_poses()


static func _descends(p_skel: Skeleton3D, p_bone: int, p_ancestor: int) -> bool:
	var b := p_skel.get_bone_parent(p_bone)
	while b >= 0:
		if b == p_ancestor:
			return true
		b = p_skel.get_bone_parent(b)
	return false


## Milestone 253: the people dressed for the city's age (decision 0394): tunics, hose and boots, gowns, skirts with
## blouses and aprons, a friar's habit (MakeHuman's community packs, make_characters.py), each garment dyed from what a
## 15th-century Tuscan dyer had — madder's reds, woad's blues, weld's yellows, walnut's browns, greens of woad over weld,
## black for the well-off — its linen (shirts, blouses, aprons, undershifts) undyed or bleached, its leather and the
## friar's habit as they are. A garment's dye comes from the person's seed and its own name, so a crowd's twins dress
## apart and one person's pieces differ.
const PERIOD_DYES: Array[Color] = [
	Color(0.66, 0.22, 0.18), # madder red
	Color(0.52, 0.16, 0.15), # deep madder
	Color(0.30, 0.38, 0.55), # woad blue
	Color(0.22, 0.26, 0.40), # deep woad
	Color(0.78, 0.63, 0.32), # weld yellow
	Color(0.47, 0.34, 0.23), # walnut brown
	Color(0.62, 0.45, 0.30), # russet
	Color(0.38, 0.43, 0.26), # green (woad over weld)
	Color(0.18, 0.17, 0.16), # black
	Color(0.56, 0.53, 0.49), # undyed grey wool
]
const UNDYED: Array[Color] = [Color(0.95, 0.92, 0.84), Color(0.99, 0.98, 0.94), Color(0.86, 0.81, 0.70)]
const LINEN_GARMENTS := ["blouse", "apron", "mycenaean"]
const UNDYED_GARMENTS := ["boots", "shoes", "monk_robe"]


static func _dye(p_seed: int, p_garment: String) -> Color:
	var n := absi(hash(p_garment) + p_seed * 7919)
	if UNDYED_GARMENTS.any(func(g: String) -> bool: return p_garment.contains(g)):
		return Color.WHITE.darkened(float(n % 5) * 0.04)
	if LINEN_GARMENTS.any(func(g: String) -> bool: return p_garment.contains(g)):
		return UNDYED[n % UNDYED.size()]
	return PERIOD_DYES[n % PERIOD_DYES.size()]


## Wool's fuzz (the sheen): the tunics, gowns, skirts, hose and the habit, not linen or leather.
static func _wool(p_garment: String) -> bool:
	var other := ["boots", "shoes"] + LINEN_GARMENTS
	return not other.any(func(g: String) -> bool: return p_garment.contains(g))


static func _materials(p_mesh: MeshInstance3D, p_dye_seed: int, p_hair_tint: Color, p_base := "") -> void:
	if p_mesh.mesh == null:
		return
	for i in p_mesh.mesh.get_surface_count():
		var m := p_mesh.mesh.surface_get_material(i) as StandardMaterial3D
		if m == null:
			continue
		var n := m.resource_name
		m = m.duplicate() as StandardMaterial3D
		if n.ends_with(".body"):
			m.subsurf_scatter_enabled = true
			m.subsurf_scatter_skin_mode = true
			m.subsurf_scatter_strength = SKIN_SSS_REAL_SIZE if ProjectSettings.get_setting("rendering/fellow/shading/sss_real_size", false) else SKIN_SSS
			m.roughness = 0.55
			m.metallic_specular = 0.4
			if skin_maps:
				_skin_regions(m)
			if skin_relief:
				_skin_relief(m, p_base, (p_mesh.mesh.surface_get_format(i) & Mesh.ARRAY_FORMAT_TEX_UV2) != 0)
		elif n.contains("high-poly") or n.contains("low-poly"):
			# The eyes. Milestone 454 (decision 0612): before the cards' branch, as their glTF material blends by its alpha
			# as the hair's does (the cornea's island is transparent): from milestone 243 to 453 they took the hair's
			# branch, drawn as hair (dull, no clear coat, no lid occlusion, no cornea, tinted with the hair).
			m.roughness = 0.12
			if n.contains("high-poly"):
				_wet_eyes(m)
		elif m.transparency != BaseMaterial3D.TRANSPARENCY_DISABLED:
			# Hair cards, eyebrows, eyelashes: both sides drawn. The eyebrows and eyelashes cut by their alpha; the hair
			# (milestone 236) drawn where it is opaque before the other passes and blended at its edges after them
			# (soft strands instead of hard cut ones), duller (black hair shone like plastic).
			var brow := n.contains("eyebrow") or n.contains("eyelash")
			if hair_mode == 1 and not brow:
				m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA_DEPTH_PRE_PASS
				m.roughness = HAIR_ROUGHNESS
				m.metallic_specular = HAIR_SPECULAR
				if hair_flow:
					_hair_highlights(m, n.get_extension() if n.contains(".") else n)
				if m.hair and hair_traced_fibres and not _baking and _traced_fibres(p_mesh, i, p_base + "_hair.json"):
					m.anisotropy_flowmap = null # (the fibres along the mesh's binormal, now the traced strands')
			else:
				m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA_SCISSOR
				m.alpha_scissor_threshold = ALPHA_CUT
				m.roughness = 0.6
				if alpha_coverage and not _baking:
					m.albedo_texture = _keep_coverage(m.albedo_texture, ALPHA_CUT)
			m.cull_mode = BaseMaterial3D.CULL_DISABLED
			m.albedo_color *= p_hair_tint
		elif n.contains("eye"):
			m.roughness = 0.12
		else:
			m.roughness = maxf(m.roughness, 0.75) # cloth
			m.metallic = 0.0
			var dye := _dye(p_dye_seed, n)
			m.albedo_color *= dye
			if cloth_sheen and _wool(n):
				m.sheen = true
				m.sheen_color = Color(CLOTH_SHEEN, CLOTH_SHEEN, CLOTH_SHEEN) * dye
				m.sheen_roughness = CLOTH_SHEEN_ROUGHNESS
		p_mesh.set_surface_override_material(i, m)


## Milestone 447 (decision 0605): the eyebrows' and eyelashes' mipmaps keep the share of them above ALPHA_CUT
## (Image.preserve_alpha_coverage): averaged, the hairs' alpha fell under the cut at each smaller level, and the brows
## thinned to black strokes a few metres away. Made once per texture, uncompressed (512 x 512 with its levels: 1.4 MB).
static var alpha_coverage := true
static var _coverage_textures := {}


static func _keep_coverage(p_texture: Texture2D, p_cut: float) -> Texture2D:
	if p_texture == null:
		return p_texture
	var key := p_texture.get_rid()
	if _coverage_textures.has(key):
		return _coverage_textures[key]
	var img := p_texture.get_image()
	if img == null:
		return p_texture
	if img.is_compressed():
		img.decompress()
	if img.get_format() != Image.FORMAT_RGBA8:
		img.convert(Image.FORMAT_RGBA8)
	img.clear_mipmaps()
	img.generate_mipmaps()
	if img.preserve_alpha_coverage(p_cut) != OK:
		return p_texture
	var t := ImageTexture.create_from_image(img)
	_coverage_textures[key] = t
	return t


## Milestone 244: the hair's highlights stretched along its painted strands — BaseMaterial3D's anisotropy with the
## hairstyle's flow map (hair_<name>_flow.png, make_skin_maps.py: the texture's own strand direction), a little
## glossier than 236's flat hair (a highlight that runs across the strands reads as hair; a round one as plastic).
static var hair_flow := true
const HAIR_FLOW_ROUGHNESS := 0.55
const HAIR_FLOW_SPECULAR := 0.3
const HAIR_ANISOTROPY := 0.85
## Milestone 449 (decision 0607): the cards lit as their fibres reflect light (BaseMaterial3D.hair: Marschner's R, TT and
## TRT) along the flow map's strands, in place of 244's anisotropic lobe — a band of white light on dark hair, the
## hair's colour in its second, light through it at its rims; the painted strands' brightness against their surroundings
## scales the highlights (BaseMaterial3D.hair_strand_contrast), so they fall on the strands and not on the gaps.
static var hair_fibres := true
## The fibres' longitudinal roughness: human hair's 0.2-0.3; at 0.3 the band spread over the cards' flat stretches.
const HAIR_FIBRE_ROUGHNESS := 0.2
## Curly hair has no band of light (its strands point every way): kept as 236 made it (an afro's top went grey).
const HAIR_CURLY := ["afro"]

## Milestone 450 (decision 0608): the hair cards' fibres along the strands traced over them (<name>_hair.json:
## tools/fellow_characters/hair_guides.py, the guides FellowHair3D's strands grow from) in place of the flow map's
## direction, which flipped and mirrored between the cards' UV islands: patches of the fibres' highlight with the cards'
## edges for borders. Each vertex's tangent turned so its binormal runs along its nearest guides (root to tip, the
## TRACE_NEAREST nearest segments within TRACE_REACH; a vertex beyond keeps the importer's frame), on a copy of the mesh
## made once per hairstyle (without the imported mesh's LODs). Not done where fewer than half its vertices are near a
## guide, nor without the guides' file (it is generated: the flow map's direction then).
static var hair_traced_fibres := true
const TRACE_REACH := 0.03 # m: the guides' segments looked for within it (its cells: the 27 round a vertex)
const TRACE_NEAREST := 4
const TRACE_SMOOTH := 2 # passes of each vertex's direction averaged with its neighbours' (a few traced across a layer)
static var _traced_meshes := {}


static func _traced_fibres(p_mi: MeshInstance3D, p_surface: int, p_json: String) -> bool:
	var mesh := p_mi.mesh as ArrayMesh
	if mesh == null or not FileAccess.file_exists(p_json):
		return false
	var key := "%d/%d" % [mesh.get_instance_id(), p_surface]
	if _traced_meshes.has(key):
		var done: ArrayMesh = _traced_meshes[key]
		if done != null:
			p_mi.mesh = done
		return done != null
	_traced_meshes[key] = null
	var data: Dictionary = _hair_cache.get(p_json, {})
	if data.is_empty():
		var parsed: Variant = JSON.parse_string(FileAccess.get_file_as_string(p_json))
		if not parsed is Dictionary or int(parsed.get("points", 0)) < 2:
			return false
		data = parsed
		_hair_cache[p_json] = data
	# The guides' segments (model space, as the mesh's vertices; root to tip), hashed by their midpoints.
	var mids := PackedVector3Array()
	var dirs := PackedVector3Array()
	var grid := {}
	for g in data["guides"]:
		for k in range(g.size() - 1):
			var a := Vector3(g[k][0], g[k][1], g[k][2])
			var b := Vector3(g[k + 1][0], g[k + 1][1], g[k + 1][2])
			if a.distance_squared_to(b) < 1e-12:
				continue
			var c := (a + b) * 0.5
			var cell := Vector3i((c / TRACE_REACH).floor())
			if not grid.has(cell):
				grid[cell] = PackedInt32Array()
			grid[cell].append(mids.size())
			mids.append(c)
			dirs.append((b - a).normalized())
	var arrays := mesh.surface_get_arrays(p_surface)
	var verts: PackedVector3Array = arrays[Mesh.ARRAY_VERTEX]
	var normals: PackedVector3Array = arrays[Mesh.ARRAY_NORMAL]
	var indices: PackedInt32Array = arrays[Mesh.ARRAY_INDEX] if arrays[Mesh.ARRAY_INDEX] != null else PackedInt32Array()
	var tangents: PackedFloat32Array = arrays[Mesh.ARRAY_TANGENT] if arrays[Mesh.ARRAY_TANGENT] != null else PackedFloat32Array()
	if normals.size() != verts.size():
		return false
	if tangents.size() != verts.size() * 4:
		tangents.resize(verts.size() * 4)
		tangents.fill(0.0)
	# Each vertex: its nearest segments' directions, weighted by the inverse square of their distance.
	var fibre := PackedVector3Array()
	fibre.resize(verts.size())
	var traced := 0
	var reach2 := TRACE_REACH * TRACE_REACH
	for v in verts.size():
		var p := verts[v]
		var home := Vector3i((p / TRACE_REACH).floor())
		var bd := PackedFloat32Array([reach2, reach2, reach2, reach2])
		var bi := PackedInt32Array([-1, -1, -1, -1])
		for dx in range(-1, 2):
			for dy in range(-1, 2):
				for dz in range(-1, 2):
					var list: Variant = grid.get(home + Vector3i(dx, dy, dz))
					if list == null:
						continue
					for idx: int in list:
						var d2 := p.distance_squared_to(mids[idx])
						if d2 >= bd[TRACE_NEAREST - 1]:
							continue
						var j := TRACE_NEAREST - 1
						while j > 0 and d2 < bd[j - 1]:
							bd[j] = bd[j - 1]
							bi[j] = bi[j - 1]
							j -= 1
						bd[j] = d2
						bi[j] = idx
		var dir := Vector3()
		for j in TRACE_NEAREST:
			if bi[j] >= 0:
				dir += dirs[bi[j]] / pow(sqrt(bd[j]) + 0.002, 2.0)
		if dir.length_squared() > 0.0:
			fibre[v] = dir.normalized()
			traced += 1
	if traced < verts.size() / 2:
		return false # (too few vertices near a guide: the flow map's direction is better)
	# Smoothed over the mesh: each vertex's plus its neighbours' (by its triangles' edges).
	for pass_i in TRACE_SMOOTH:
		var acc := fibre.duplicate()
		for t in range(0, indices.size() - 2, 3):
			var a := indices[t]
			var b := indices[t + 1]
			var c := indices[t + 2]
			acc[a] += fibre[b] + fibre[c]
			acc[b] += fibre[c] + fibre[a]
			acc[c] += fibre[a] + fibre[b]
		for v in verts.size():
			if fibre[v] != Vector3():
				fibre[v] = acc[v].normalized()
	# The tangent whose binormal (Godot's: normal x tangent, times its w) is the fibre's direction in the surface.
	for v in verts.size():
		var n := normals[v]
		var dir := fibre[v] - n * n.dot(fibre[v])
		if dir.length_squared() < 1e-12:
			continue
		var t := dir.normalized().cross(n).normalized()
		tangents[v * 4] = t.x
		tangents[v * 4 + 1] = t.y
		tangents[v * 4 + 2] = t.z
		tangents[v * 4 + 3] = 1.0
	arrays[Mesh.ARRAY_TANGENT] = tangents
	var out := ArrayMesh.new()
	out.blend_shape_mode = mesh.blend_shape_mode
	for b in mesh.get_blend_shape_count():
		out.add_blend_shape(mesh.get_blend_shape_name(b))
	for i in mesh.get_surface_count():
		var a: Array = arrays if i == p_surface else mesh.surface_get_arrays(i)
		out.add_surface_from_arrays(mesh.surface_get_primitive_type(i), a, mesh.surface_get_blend_shape_arrays(i))
		out.surface_set_material(i, mesh.surface_get_material(i))
		out.surface_set_name(i, mesh.surface_get_name(i))
	_traced_meshes[key] = out
	p_mi.mesh = out
	return true


static func _hair_highlights(p_mat: StandardMaterial3D, p_style: String) -> void:
	var path := "res://people/hair_%s_flow.png" % p_style
	if not ResourceLoader.exists(path) or HAIR_CURLY.any(func(c: String) -> bool: return p_style.contains(c)):
		return
	p_mat.anisotropy_enabled = true
	p_mat.anisotropy = HAIR_ANISOTROPY
	p_mat.anisotropy_flowmap = load(path) as Texture2D
	p_mat.roughness = HAIR_FLOW_ROUGHNESS
	p_mat.metallic_specular = HAIR_FLOW_SPECULAR
	if hair_fibres:
		p_mat.hair = true
		p_mat.roughness = HAIR_FIBRE_ROUGHNESS


## Milestone 243: the high-poly eyes — their cornea's island is transparent in the texture (cut), the eyeball wet (a
## sharp clearcoat over a duller sclera), darkened towards the lids (eye_occlusion.png, also for the direct light).
static func _wet_eyes(p_mat: StandardMaterial3D) -> void:
	p_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA_SCISSOR
	p_mat.alpha_scissor_threshold = 0.5
	p_mat.roughness = 0.3
	p_mat.clearcoat_enabled = true
	p_mat.clearcoat = 1.0
	p_mat.clearcoat_roughness = 0.04
	var occ := load("res://people/eye_occlusion.png") as Texture2D
	if occ:
		p_mat.ao_enabled = true
		p_mat.ao_texture = occ
		p_mat.ao_texture_channel = BaseMaterial3D.TEXTURE_CHANNEL_RED
		p_mat.ao_light_affect = 0.85
	if eye_cornea:
		p_mat.next_pass = _cornea_material()
		p_mat.clearcoat_texture = _sclera_coat() # (the irises reflect through the cornea only)


## Milestone 454 (decision 0612): the eyes' corneas, which _wet_eyes cuts away, drawn over the eyes as a second pass
## that only reflects (fellow_cornea.gdshader): the sun's and the lamps' reflection a sharp point on the bulge over the
## iris, the catchlight, and the sky's a sheen across it, brightest towards its rim. The eyeball's clear coat lies
## under the cornea, the iris recessed in it, and gives no catchlight where a cornea would.
static var eye_cornea := true
static var _cornea: ShaderMaterial


static func _cornea_material() -> ShaderMaterial:
	if _cornea == null:
		_cornea = ShaderMaterial.new()
		_cornea.shader = load("res://shaders/fellow_cornea.gdshader") as Shader
	return _cornea


## The eyeball's clear coat (its tear film) on the whites only: the irises lie under the cornea, which reflects for
## them, and with the coat over them too each iris took a second, misplaced reflection. MakeHuman's eye textures put
## the irises at these UVs (measured on the showcase's four eye colours: within 0.002 of each other).
const IRIS_UV := [Vector2(0.293, 0.702), Vector2(0.707, 0.296)]
const IRIS_RADIUS := 0.115
static var _sclera_coat_texture: ImageTexture


static func _sclera_coat() -> ImageTexture:
	if _sclera_coat_texture == null:
		var size := 128
		var img := Image.create_empty(size, size, false, Image.FORMAT_RGB8)
		for y in size:
			for x in size:
				var uv := Vector2((x + 0.5) / size, (y + 0.5) / size)
				var d := minf(uv.distance_to(IRIS_UV[0]), uv.distance_to(IRIS_UV[1]))
				# R the coat's strength, 0 over the iris and 1 beyond its rim; G its roughness's scale, kept.
				img.set_pixel(x, y, Color(smoothstep(IRIS_RADIUS, IRIS_RADIUS + 0.015, d), 1.0, 0.0))
		img.generate_mipmaps()
		_sclera_coat_texture = ImageTexture.create_from_image(img)
	return _sclera_coat_texture


## Milestone 249: the skin's crevices and micro-relief (decision 0391). Each person's ambient occlusion baked in its
## body's UV layout (<name>_ao.png, make_characters.py): the eye sockets round the eyes, the nostrils, the mouth's
## corners, the ears, between the fingers — what the screen's occlusion misses at a person's scale; it darkens the
## ambient light and its reflections, and SKIN_AO_LIGHT of the direct light. And the skin's pores and fine furrows
## (skin_pores_normal.png, make_skin_maps.py) tiled over the body's second UV map at one density (20 mm of skin a
## repeat), where skin_relief_mask.png lets them show (the T-zone most, the lips and lids little, the nails not):
## close up they break the skin's highlights as real skin does; a few metres away their mipmaps are flat.
static var skin_relief := true
const SKIN_AO_LIGHT := 0.35
static var _relief_textures: Array[Texture2D] = []


static func _skin_relief(p_mat: StandardMaterial3D, p_base: String, p_has_uv2: bool) -> void:
	var ao_path := p_base + "_ao.png"
	if p_base != "" and ResourceLoader.exists(ao_path):
		p_mat.ao_enabled = true
		p_mat.ao_texture = load(ao_path) as Texture2D
		p_mat.ao_texture_channel = BaseMaterial3D.TEXTURE_CHANNEL_RED
		p_mat.ao_light_affect = SKIN_AO_LIGHT
	if not p_has_uv2:
		return # (a body exported before 249: no second UV map to tile the relief over)
	if _relief_textures.is_empty():
		for f in ["skin_pores_normal", "skin_relief_mask"]:
			_relief_textures.append(load("res://people/%s.png" % f) as Texture2D)
	if _relief_textures[0] == null or _relief_textures[1] == null:
		return
	p_mat.detail_enabled = true
	p_mat.detail_uv_layer = BaseMaterial3D.DETAIL_UV_2
	p_mat.detail_blend_mode = BaseMaterial3D.BLEND_MODE_MUL # (no detail albedo: white, the skin's colour kept)
	p_mat.detail_normal = _relief_textures[0]
	p_mat.detail_mask = _relief_textures[1]


## Milestone 448 (decision 0606): the ears' transmittance mask in the texture's alpha. In skin mode Godot's transmittance
## takes only the alpha of SSS_TRANSMITTANCE_COLOR (its colour is the skin profile's); skin_transmittance.png is grey, so
## its alpha was 1 everywhere and the whole face transmitted: with a depth of 0.25 m, every shadow on the face glowed
## orange (light "through" the air between the nose and the cheek it shadows, measured by the shadow map). Off: as
## 243-447.
static var transmittance_in_alpha := true
static var _transmittance_alpha: Texture2D


static func _transmittance_mask() -> Texture2D:
	if _transmittance_alpha == null:
		var img := _skin_textures[2].get_image()
		if img.is_compressed():
			img.decompress()
		img.clear_mipmaps()
		img.convert(Image.FORMAT_L8)
		var la := Image.create_empty(img.get_width(), img.get_height(), false, Image.FORMAT_LA8)
		var src := img.get_data()
		var dst := PackedByteArray()
		dst.resize(src.size() * 2)
		for i in src.size():
			dst[i * 2] = 255
			dst[i * 2 + 1] = src[i]
		la.set_data(img.get_width(), img.get_height(), false, Image.FORMAT_LA8, dst)
		la.generate_mipmaps()
		_transmittance_alpha = ImageTexture.create_from_image(la)
	return _transmittance_alpha


static func _skin_regions(p_mat: StandardMaterial3D) -> void:
	if _skin_textures.is_empty():
		for f in ["skin_roughness", "skin_oil", "skin_transmittance"]:
			_skin_textures.append(load("res://people/%s.png" % f) as Texture2D)
	if _skin_textures[0] == null:
		return
	p_mat.roughness = 1.0 # (the map's values are the roughness)
	p_mat.roughness_texture = _skin_textures[0]
	p_mat.roughness_texture_channel = BaseMaterial3D.TEXTURE_CHANNEL_RED
	if skin_dual_specular:
		p_mat.dual_specular = true
	elif _skin_textures[1] != null:
		p_mat.clearcoat_enabled = true
		p_mat.clearcoat = SKIN_OIL
		p_mat.clearcoat_roughness = SKIN_OIL_ROUGHNESS
		p_mat.clearcoat_texture = _skin_textures[1]
	if _skin_textures[2] != null:
		p_mat.subsurf_scatter_transmittance_enabled = true
		p_mat.subsurf_scatter_transmittance_color = SKIN_TRANSMITTANCE
		p_mat.subsurf_scatter_transmittance_texture = _transmittance_mask() if transmittance_in_alpha else _skin_textures[2]
		p_mat.subsurf_scatter_transmittance_depth = 0.25
		p_mat.subsurf_scatter_transmittance_boost = 0.2
