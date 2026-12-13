extends Node3D
## FellowEngine's image regression suite: a panorama sky from a texture (milestone 417, decision 0574) — an equirectangular
## image made here (bands of colour over the horizon, a ramp to a dark ground), shown at 1.5 times its energy, with a
## glossy and a rough sphere reflecting it. Its texture is source_color: on Compatibility with
## shading/compatibility_linear_sky it is decoded where sampled, as the other renderers' sRGB views return it.


func _ready() -> void:
	var img := Image.create(256, 128, false, Image.FORMAT_RGBA8)
	for y in 128:
		for x in 256:
			var v := float(y) / 127.0
			var c: Color
			if v < 0.5:
				var band := int(float(x) / 32.0) % 4
				var hues := [Color(0.85, 0.55, 0.3), Color(0.35, 0.6, 0.9), Color(0.95, 0.9, 0.7), Color(0.5, 0.8, 0.5)]
				c = (hues[band] as Color).lerp(Color(0.2, 0.3, 0.6), 1.0 - v * 2.0)
			else:
				c = Color(0.55, 0.5, 0.45).lerp(Color(0.08, 0.07, 0.06), (v - 0.5) * 2.0)
			img.set_pixel(x, y, c)
	var mat := PanoramaSkyMaterial.new()
	mat.panorama = ImageTexture.create_from_image(img)
	mat.energy_multiplier = 1.5
	var sky := Sky.new()
	sky.sky_material = mat
	var env := Environment.new()
	env.background_mode = Environment.BG_SKY
	env.sky = sky
	env.tonemap_mode = Environment.TONE_MAPPER_FILMIC
	var we := WorldEnvironment.new()
	we.environment = env
	add_child(we)
	for i in 2:
		var mi := MeshInstance3D.new()
		var sm := SphereMesh.new()
		mi.mesh = sm
		var m := StandardMaterial3D.new()
		m.albedo_color = Color(0.9, 0.9, 0.9)
		m.metallic = 1.0
		m.roughness = 0.05 if i == 0 else 0.6
		mi.material_override = m
		mi.position = Vector3(-0.7 + 1.4 * i, 1.5, -3.0)
		add_child(mi)
