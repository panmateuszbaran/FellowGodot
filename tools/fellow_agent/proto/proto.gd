extends RefCounted
## FellowEngine's prototyping kit (milestone 342, decision 0499): what a small 3D game written from code needs besides
## its rules, so that its script is about its rules. `fellow_agent.py init --proto <project>` copies the kit into the
## project's res://proto/; a game then is
##
##     extends "res://proto/game.gd"               # title -> play -> end, restart, pause (game.gd)
##     const P = preload("res://proto/proto.gd")   # the builders below
##
## (a preload, not a class_name: a project that was never opened in the editor has no global class cache).
##
## Every builder adds what it makes to `parent` and returns it, so the game keeps what it needs and changes the rest.
##
##   input      P.input(P.DEFAULT_INPUT)          actions from key names ("W", "Space", "Shift", "Enter"), "joy:a",
##                                                "axis:left_x-" (game.gd registers DEFAULT_INPUT itself)
##   look       P.environment(parent, "day")      a WorldEnvironment ("day", "dusk", "night", "studio"), its sun or
##                                                moon a child named "Sun"
##              P.mat(color, roughness, {opts})   a StandardMaterial3D: {"flat": true} (faceted), {"unshaded": true},
##                                                {"emission": Color, "emission_energy": 2.0}, alpha from the colour,
##                                                any other key a property of the material
##              P.glow(parent, color, size)       an additive billboard (a halo, a spark, a wisp)
##              P.omni(parent, pos, color, energy, range)
##              P.burst(parent, color)            one-shot sparks: P.burst_at(burst, position)
##              P.weather(parent, "rain")         FellowEngine's rain, "drizzle", "storm" (lightning), "snow" (it keeps
##                                                the people's, cars' and balls' tracks), "blizzard", "wind" (a breeze)
##              P.fire(parent, pos, "campfire")   FellowEngine's flames and smoke, lighting and heard round them ("torch",
##                                                "bonfire", "smoke": a smouldering heap)
##   world      P.terrain(parent, height_fn, size, color_fn)   a heightfield mesh and its collider, 1 m cells,
##                                                centred on the origin; height_fn(x, z) -> float
##              P.water(parent, center, radius)   a still pond's surface (a disc)
##              P.box / P.cylinder / P.sphere     a shape, solid (a StaticBody3D) or not
##              P.cylinder_mesh / P.sphere_mesh   meshes (for multimesh())
##              P.sample(count, candidate)        call candidate() (or candidate(so_far)) until it gave `count`
##                                                non-null results
##              P.spaced(points, p, distance)     p at least `distance` from every point (on the ground plane)
##              P.multimesh(parent, mesh, material, transforms)   many copies in one draw
##              P.path(points, step)              a smooth loop through points: a frame every `step` m along it
##              P.road(parent, frames, width)     a road strip along a path (P.path)
##              P.grass(parent, transforms)       clumps of blades that sway in a FellowWind3D and part round the
##                                                characters (each P.Character and P.Enemy pushes them aside)
##              P.solids(parent, transforms, {"cylinder": [r, h], "y": 1.0})   a collider at each (scaled with it);
##                                                "layer": P.LAYER_CAMERA blocks the camera only (tree crowns)
##              P.navigation(parent)              a navigation mesh baked from the solid world: enemies walk round walls
##   people     P.Character.new()                 a third-person CharacterBody3D (character.gd)
##              P.FollowCamera.new()              a camera behind it that stays out of walls (follow_camera.gd);
##                                                .top_down(): from high above, looking down
##              P.FirstPersonCamera.new()         at its eyes, the mouse and the right stick (first_person_camera.gd)
##              P.Enemy.new()                     wanders round its home, chases a target it sees, goes back (enemy.gd)
##              P.figure(parent, body_color)      a capsule person with a head (and a hood)
##              P.crate(parent, center, size, mass)   a box that falls and is pushed (a RigidBody3D)
##              P.car(parent, position, color)    a car driven by the movement actions (FellowEngine's vehicle: car.gd)
##   sound      P.sound(parent, "coin")           an AudioStreamPlayer of a sound made from code (sfx.gd: coin, jump,
##                                                hit, explosion, blip, powerup, laser, alarm, step, win, lose, or a
##                                                spec); at: a Node3D: positional, from there
##   rules      P.Group.new()                     things to collect: add(node), touch(pos, radius), reset()
##              P.flat_distance(a, b)             the distance on the ground plane
##   interface  P.ui(parent)                      a CanvasLayer's root Control with the kit's theme (game.gd makes one)
##              P.hud(ui)                         a top bar: hud.left (an HBox) and hud.right (a VBox) in panels that
##                                                go under each other on a narrow (phone) window
##              P.label(parent, text, size, color)   P.bar(parent, color)   P.hearts(n, of)
##              P.screen(ui, title, text, button, callback)   a title / end screen (game.gd makes them)

const Character = preload("character.gd")
const FollowCamera = preload("follow_camera.gd")
const FirstPersonCamera = preload("first_person_camera.gd")
const Enemy = preload("enemy.gd")
const Sfx = preload("sfx.gd")

const LAYER_WORLD := 1 ## what bodies stand on and bump into
const LAYER_CAMERA := 1 << 19 ## layer 20: blocks the follow camera only (tree crowns, foliage)
## Render layer 20 (milestone 374): what the kit's moving things (people, enemies, cars, balls) are drawn on, alone —
## P.weather's rain and snow do not take them for roofs (its shelter's heightfield leaves the layer out, and the first-
## person camera's layer 19).
const RENDER_MOVING := 1 << 19
const Feet = preload("feet.gd")

const DEFAULT_INPUT := {
	"move_left": ["A", "Left", "axis:left_x-"],
	"move_right": ["D", "Right", "axis:left_x+"],
	"move_forward": ["W", "Up", "axis:left_y-"],
	"move_back": ["S", "Down", "axis:left_y+"],
	"jump": ["Space", "joy:a"],
	"sprint": ["Shift", "joy:x"],
	"cam_left": ["Q", "axis:right_x-"],
	"cam_right": ["E", "axis:right_x+"],
	"cam_up": ["axis:right_y-"],
	"cam_down": ["axis:right_y+"],
	"start": ["Enter", "Kp Enter", "joy:start"],
	"restart": ["R", "joy:back"],
	"pause": ["Escape", "P"],
}

const _JOY := {"a": JOY_BUTTON_A, "b": JOY_BUTTON_B, "x": JOY_BUTTON_X, "y": JOY_BUTTON_Y, "back": JOY_BUTTON_BACK,
		"start": JOY_BUTTON_START, "l": JOY_BUTTON_LEFT_SHOULDER, "r": JOY_BUTTON_RIGHT_SHOULDER,
		"ls": JOY_BUTTON_LEFT_STICK, "rs": JOY_BUTTON_RIGHT_STICK, "up": JOY_BUTTON_DPAD_UP, "down": JOY_BUTTON_DPAD_DOWN,
		"left": JOY_BUTTON_DPAD_LEFT, "right": JOY_BUTTON_DPAD_RIGHT}
const _AXES := {"left_x": JOY_AXIS_LEFT_X, "left_y": JOY_AXIS_LEFT_Y, "right_x": JOY_AXIS_RIGHT_X,
		"right_y": JOY_AXIS_RIGHT_Y, "lt": JOY_AXIS_TRIGGER_LEFT, "rt": JOY_AXIS_TRIGGER_RIGHT}

const NIGHT_SKY := """shader_type sky;
uniform vec3 moon_dir = vec3(-0.5, 0.75, -0.45);
uniform vec3 top_color : source_color = vec3(0.012, 0.02, 0.05);
uniform vec3 horizon_color : source_color = vec3(0.07, 0.12, 0.22);
float hash(vec3 p) { p = fract(p * 0.3183099 + 0.1); p *= 17.0; return fract(p.x * p.y * p.z * (p.x + p.y + p.z)); }
void sky() {
	float t = clamp(EYEDIR.y * 1.4 + 0.1, 0.0, 1.0);
	vec3 c = mix(horizon_color, top_color, t);
	vec3 d = normalize(EYEDIR) * 220.0;
	c += vec3(0.8, 0.86, 1.0) * step(0.996, hash(floor(d))) * smoothstep(0.0, 0.25, EYEDIR.y) * 1.6;
	float m = max(dot(normalize(EYEDIR), normalize(moon_dir)), 0.0);
	c += vec3(0.75, 0.82, 1.0) * (smoothstep(0.9993, 0.9996, m) * 6.0 + pow(m, 300.0) * 0.6);
	COLOR = c;
}"""

static var _glow_texture: GradientTexture2D


# ------------------------------------------------------------------ input

## Adds the actions (an action the project already has keeps its events and gets these too). An event is a key's name
## as OS.find_keycode_from_string() knows it ("W", "Space", "Shift", "Enter", "Left"; physical: the same key on any
## layout), "joy:<a|b|x|y|back|start|l|r|ls|rs|up|down|left|right or a number>" or "axis:<left_x|left_y|right_x|
## right_y|lt|rt><+|->".
static func input(actions: Dictionary) -> void:
	for action in actions:
		if not InputMap.has_action(action):
			InputMap.add_action(action, 0.2)
		for spec in actions[action]:
			var e := _event(str(spec))
			if e != null and not InputMap.action_has_event(action, e):
				InputMap.action_add_event(action, e)


static func _event(spec: String) -> InputEvent:
	if spec.begins_with("joy:"):
		var b := InputEventJoypadButton.new()
		var n := spec.substr(4)
		b.button_index = _JOY.get(n, int(n) if n.is_valid_int() else JOY_BUTTON_INVALID)
		return b
	if spec.begins_with("axis:"):
		var a := InputEventJoypadMotion.new()
		var n := spec.substr(5)
		if not _AXES.has(n.left(-1)):
			push_error("proto: no joypad axis '%s'" % spec)
			return null
		a.axis = _AXES[n.left(-1)]
		a.axis_value = -1.0 if n.ends_with("-") else 1.0
		return a
	var code := OS.find_keycode_from_string(spec)
	if code == KEY_NONE:
		push_error("proto: no key named '%s'" % spec)
		return null
	var k := InputEventKey.new()
	k.physical_keycode = code
	return k


# ------------------------------------------------------------------ look

## A WorldEnvironment for a preset — "day" (a high sun, blue sky), "dusk" (a low warm sun), "night" (a moon, stars,
## blue fog), "overcast" (a grey sky, soft light: for P.weather's rain and snow, milestone 374) or "studio" (a grey
## background and a sun, for looking at things) — with SDFGI, SSAO and glow as the preset
## wants them (on Mobile and Compatibility, which have no SDFGI, a dim fill of the sky's colour instead: milestone 367). Its light is the child "Sun" (a DirectionalLight3D with shadows): `env.get_node("Sun")`, its
## Environment `env.environment`.
static func environment(parent: Node, preset := "day") -> WorldEnvironment:
	var env := Environment.new()
	var sun := DirectionalLight3D.new()
	sun.name = "Sun"
	sun.shadow_enabled = true
	sun.directional_shadow_max_distance = 80.0
	var elevation := 50.0
	var azimuth := 35.0
	env.ssao_enabled = true
	env.glow_enabled = true
	env.tonemap_mode = Environment.TONE_MAPPER_ACES
	match preset:
		"night":
			var sky_mat := ShaderMaterial.new()
			sky_mat.shader = Shader.new()
			sky_mat.shader.code = NIGHT_SKY
			env.background_mode = Environment.BG_SKY
			env.sky = Sky.new()
			env.sky.sky_material = sky_mat
			env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
			env.ambient_light_color = Color(0.23, 0.32, 0.55)
			env.ambient_light_energy = 0.55
			env.tonemap_exposure = 1.25
			env.fog_enabled = true
			env.fog_light_color = Color(0.07, 0.11, 0.2)
			env.fog_density = 0.02
			env.fog_sky_affect = 0.15
			env.volumetric_fog_enabled = true
			env.volumetric_fog_density = 0.012
			env.volumetric_fog_albedo = Color(0.6, 0.68, 0.9)
			env.volumetric_fog_length = 48.0
			env.glow_intensity = 0.9
			env.glow_bloom = 0.08
			env.glow_hdr_threshold = 0.9
			env.glow_blend_mode = Environment.GLOW_BLEND_MODE_ADDITIVE
			env.sdfgi_enabled = true
			env.sdfgi_use_occlusion = true
			sun.light_color = Color(0.66, 0.75, 1.0)
			sun.light_energy = 0.9
			sun.directional_shadow_max_distance = 60.0
			elevation = rad_to_deg(asin(0.75 / Vector3(-0.5, 0.75, -0.45).length())) # where the sky's moon is
			azimuth = rad_to_deg(atan2(-0.5, -0.45))
		"dusk":
			env.background_mode = Environment.BG_SKY
			env.sky = Sky.new()
			var sky := ProceduralSkyMaterial.new()
			sky.sky_top_color = Color(0.2, 0.26, 0.45)
			sky.sky_horizon_color = Color(0.98, 0.6, 0.38)
			sky.ground_horizon_color = Color(0.55, 0.42, 0.36)
			sky.ground_bottom_color = Color(0.12, 0.1, 0.1)
			env.sky.sky_material = sky
			env.fog_enabled = true
			env.fog_light_color = Color(0.78, 0.55, 0.42)
			env.fog_density = 0.004
			env.fog_sky_affect = 0.3
			env.sdfgi_enabled = true
			sun.light_color = Color(1.0, 0.62, 0.38)
			sun.light_energy = 1.1
			elevation = 10.0
			azimuth = -60.0
		"overcast":
			# (milestone 374: a grey sky for P.weather's rain and snow; soft light, the horizon in haze)
			env.background_mode = Environment.BG_SKY
			env.sky = Sky.new()
			var sky := ProceduralSkyMaterial.new()
			sky.sky_top_color = Color(0.52, 0.56, 0.6)
			sky.sky_horizon_color = Color(0.72, 0.74, 0.76)
			sky.ground_horizon_color = Color(0.6, 0.62, 0.62)
			sky.ground_bottom_color = Color(0.3, 0.32, 0.32)
			sky.sun_angle_max = 0.0 # (no sun disc through the cloud)
			env.sky.sky_material = sky
			env.fog_enabled = true
			env.fog_light_color = Color(0.68, 0.7, 0.73)
			env.fog_density = 0.008
			env.fog_sky_affect = 0.4
			env.sdfgi_enabled = true
			env.tonemap_exposure = 1.1
			sun.light_color = Color(0.86, 0.9, 0.96)
			sun.light_energy = 0.55
			sun.shadow_blur = 3.0
			elevation = 62.0
		"studio":
			env.background_mode = Environment.BG_COLOR
			env.background_color = Color(0.35, 0.37, 0.42)
			env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
			env.ambient_light_color = Color(0.55, 0.57, 0.62)
			env.glow_enabled = false
			elevation = 45.0
		_:
			if preset != "day":
				push_error("proto: no environment preset '%s' (day, dusk, night, overcast, studio): day" % preset)
			env.background_mode = Environment.BG_SKY
			env.sky = Sky.new()
			var sky := ProceduralSkyMaterial.new()
			sky.sky_top_color = Color(0.3, 0.5, 0.82)
			sky.sky_horizon_color = Color(0.68, 0.78, 0.88)
			sky.ground_horizon_color = Color(0.62, 0.66, 0.6) # below the horizon: far land, not a dark band past the terrain
			sky.ground_bottom_color = Color(0.32, 0.36, 0.3)
			env.sky.sky_material = sky
			env.fog_enabled = true
			env.fog_light_color = Color(0.7, 0.78, 0.88)
			env.fog_density = 0.002
			env.fog_sky_affect = 0.0
			env.sdfgi_enabled = true
			env.tonemap_exposure = 0.95
			sun.light_color = Color(1.0, 0.96, 0.9)
			sun.light_energy = 1.3
	# Milestone 367: the presets with SDFGI take their ambient light from it on Forward+. Mobile and Compatibility (the
	# web's renderer) have none, and the whole sky lit every surface unoccluded (Compatibility's examples washed out):
	# there a dim fill of the sky's horizon colour instead.
	if env.sdfgi_enabled and env.ambient_light_source != Environment.AMBIENT_SOURCE_COLOR \
			and RenderingServer.get_current_rendering_method() != "forward_plus":
		env.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
		var horizon := Color(0.68, 0.78, 0.88)
		if env.sky and env.sky.sky_material is ProceduralSkyMaterial:
			horizon = (env.sky.sky_material as ProceduralSkyMaterial).sky_horizon_color
		env.ambient_light_color = horizon
		env.ambient_light_energy = 0.25
	sun.rotation_degrees = Vector3(-elevation, azimuth, 0.0)
	var we := _world_environment(env, sun)
	parent.add_child(we)
	return we


static func _world_environment(env: Environment, sun: DirectionalLight3D) -> WorldEnvironment:
	var we := WorldEnvironment.new()
	we.name = "Environment"
	we.environment = env
	we.add_child(sun)
	return we


## A StandardMaterial3D. Options: "flat" (lit per vertex: a faceted, low-poly look), "unshaded", "emission" (a Color)
## and "emission_energy", "vertex_color" (the mesh's colours as albedo), and any property of StandardMaterial3D by its
## name ({"metallic": 0.3, "rim_enabled": true}). A colour with alpha below 1 makes it transparent.
static func mat(color: Color, roughness := 0.9, opts := {}) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = color
	m.roughness = roughness
	if color.a < 1.0:
		m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	for k in opts:
		match k:
			"flat":
				if opts[k]:
					m.shading_mode = BaseMaterial3D.SHADING_MODE_PER_VERTEX
			"unshaded":
				if opts[k]:
					m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
			"emission":
				m.emission_enabled = true
				m.emission = opts[k]
			"emission_energy":
				m.emission_energy_multiplier = opts[k]
			"vertex_color":
				m.vertex_color_use_as_albedo = opts[k]
			_:
				if k in m:
					m.set(k, opts[k])
				else:
					push_error("proto: StandardMaterial3D has no property '%s'" % k)
	return m


## A glow: a camera-facing quad, added light, a soft round falloff — a halo round a lamp, a firefly, a spark.
static func glow(parent: Node, color: Color, size: float, energy := 1.0, position := Vector3.ZERO) -> MeshInstance3D:
	var m := MeshInstance3D.new()
	var q := QuadMesh.new()
	q.size = Vector2(size, size)
	m.mesh = q
	m.material_override = _glow_material(color, energy, BaseMaterial3D.BILLBOARD_ENABLED)
	m.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	m.position = position
	parent.add_child(m)
	return m


static func _glow_material(color: Color, energy: float, billboard: BaseMaterial3D.BillboardMode) -> StandardMaterial3D:
	if _glow_texture == null:
		var g := Gradient.new()
		g.set_color(0, Color(1, 1, 1, 1))
		g.set_color(1, Color(1, 1, 1, 0))
		g.add_point(0.25, Color(1, 1, 1, 0.45))
		_glow_texture = GradientTexture2D.new()
		_glow_texture.gradient = g
		_glow_texture.fill = GradientTexture2D.FILL_RADIAL
		_glow_texture.fill_from = Vector2(0.5, 0.5)
		_glow_texture.fill_to = Vector2(1.0, 0.5)
		_glow_texture.width = 128
		_glow_texture.height = 128
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.billboard_mode = billboard
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	mat.albedo_texture = _glow_texture
	mat.albedo_color = Color(color.r * energy, color.g * energy, color.b * energy, 1.0)
	mat.disable_receive_shadows = true
	return mat


## A point light.
static func omni(parent: Node, position: Vector3, color: Color, energy := 1.0, light_range := 5.0, shadow := false) -> OmniLight3D:
	var l := OmniLight3D.new()
	l.position = position
	l.light_color = color
	l.light_energy = energy
	l.omni_range = light_range
	l.shadow_enabled = shadow
	parent.add_child(l)
	return l


## One-shot sparks (GPU particles) thrown up and falling: P.burst_at(burst, position) sets one off there.
static func burst(parent: Node, color: Color, amount := 60, size := 0.14) -> GPUParticles3D:
	var p := GPUParticles3D.new()
	p.amount = amount
	p.lifetime = 1.2
	p.one_shot = true
	p.explosiveness = 1.0
	p.emitting = false
	var pm := ParticleProcessMaterial.new()
	pm.direction = Vector3.UP
	pm.spread = 180.0
	pm.initial_velocity_min = 2.0
	pm.initial_velocity_max = 5.0
	pm.gravity = Vector3(0, -3, 0)
	pm.scale_min = 0.6
	pm.scale_max = 1.2
	p.process_material = pm
	var q := QuadMesh.new()
	q.size = Vector2(size, size)
	p.draw_pass_1 = q
	p.material_override = _glow_material(color, 2.0, BaseMaterial3D.BILLBOARD_PARTICLES)
	parent.add_child(p)
	return p


static func burst_at(p: GPUParticles3D, position: Vector3) -> void:
	p.global_position = position
	p.restart()


# ------------------------------------------------------------------ world

## A terrain of `size` metres square (even), 1 m cells, centred on the origin: height_fn(x, z) -> float its height,
## color_fn(x, z, y) -> Color its colour per vertex (as any Color: sRGB; none: the material's). Faceted (each triangle
## flat) unless `smooth`. A StaticBody3D named "Terrain" with its mesh ("Mesh") and a HeightMapShape3D collider.
static func terrain(parent: Node, height_fn: Callable, size := 100, color_fn := Callable(), material: Material = null, smooth := false) -> StaticBody3D:
	var half := size / 2
	var n := half * 2 + 1
	var data := PackedFloat32Array()
	data.resize(n * n)
	for j in n:
		for i in n:
			data[j * n + i] = height_fn.call(float(i - half), float(j - half))
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var corners := [Vector2i(0, 0), Vector2i(1, 0), Vector2i(1, 1), Vector2i(0, 0), Vector2i(1, 1), Vector2i(0, 1)]
	for j in n - 1:
		for i in n - 1:
			for c in corners:
				var gi: int = i + c.x
				var gj: int = j + c.y
				var x := float(gi - half)
				var z := float(gj - half)
				var y := data[gj * n + gi]
				if color_fn.is_valid():
					st.set_color(color_fn.call(x, z, y))
				st.add_vertex(Vector3(x, y, z))
	if smooth:
		st.index()
	st.generate_normals()
	var body := StaticBody3D.new()
	body.name = "Terrain"
	var mi := MeshInstance3D.new()
	mi.name = "Mesh"
	mi.mesh = st.commit()
	if material == null:
		material = mat(Color(0.3, 0.42, 0.25) if not color_fn.is_valid() else Color.WHITE, 0.95,
				{"vertex_color": color_fn.is_valid(), "vertex_color_is_srgb": true})
	mi.material_override = material
	body.add_child(mi)
	var cs := CollisionShape3D.new()
	var hm := HeightMapShape3D.new()
	hm.map_width = n
	hm.map_depth = n
	hm.map_data = data
	cs.shape = hm
	body.add_child(cs)
	parent.add_child(body)
	return body


## A still pond's surface: a thin disc of transparent water at `center` (its height the water's).
static func water(parent: Node, center: Vector3, radius: float, color := Color(0.055, 0.165, 0.27, 0.86)) -> MeshInstance3D:
	var w := MeshInstance3D.new()
	var disc := CylinderMesh.new()
	disc.top_radius = radius
	disc.bottom_radius = radius
	disc.height = 0.02
	disc.radial_segments = 64
	w.mesh = disc
	w.material_override = mat(color, 0.05, {"metallic": 0.3})
	w.position = center
	parent.add_child(w)
	return w


## A cylinder's mesh (a cone: top_radius 0), standing on its middle: for multimesh().
static func cylinder_mesh(radius: float, height: float, top_radius := -1.0, segments := 12, rings := 4) -> CylinderMesh:
	var m := CylinderMesh.new()
	m.bottom_radius = radius
	m.top_radius = radius if top_radius < 0.0 else top_radius
	m.height = height
	m.radial_segments = segments
	m.rings = rings
	return m


static func sphere_mesh(radius: float, segments := 16, rings := 8) -> SphereMesh:
	var m := SphereMesh.new()
	m.radius = radius
	m.height = radius * 2.0
	m.radial_segments = segments
	m.rings = rings
	return m


## Grass (milestone 358): a clump of thin blades at each transform (P.sample() places them on the ground), bending in a
## FellowWind3D's wind and pushed aside by the kit's characters (P.Character and P.Enemy carry a FellowFoliagePusher3D:
## decision 0515); no collider, no shadow. `height` the blades' tallest (m).
static func grass(parent: Node, transforms: Array, color := Color(0.32, 0.55, 0.2), height := 0.45) -> MultiMeshInstance3D:
	var m := mat(color, 0.9, {"cull_mode": BaseMaterial3D.CULL_DISABLED, "wind": true, "wind_height": height,
			"wind_bend": 1.0, "wind_sheen": 0.5})
	return multimesh(parent, grass_mesh(height), m, transforms, false)


## A clump of nine thin, curved blades about the origin, up to `height` tall, leaning out: for grass().
static func grass_mesh(height := 0.45) -> ArrayMesh:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var rng := RandomNumberGenerator.new()
	rng.seed = 11
	for i in 9:
		var a := rng.randf() * TAU
		var at := Vector3(cos(a), 0, sin(a)) * rng.randf_range(0.0, 0.06)
		var out := Vector3(cos(a + 0.4), 0, sin(a + 0.4))
		var side := Vector3(-out.z, 0, out.x) * 0.012
		var h := height * rng.randf_range(0.7, 1.0)
		var lean := height * rng.randf_range(0.1, 0.33)
		var prev_l := at - side
		var prev_r := at + side
		for k in range(1, 5):
			var t := k / 4.0
			var c := at + Vector3(0, h * t, 0) + out * (lean * t * t)
			var l := c - side * (1.0 - t * 0.85)
			var r := c + side * (1.0 - t * 0.85)
			var n := (Vector3.UP + out * 0.4).normalized()
			for v in [prev_l, prev_r, r, prev_l, r, l]:
				st.set_normal(n)
				st.add_vertex(v)
			prev_l = l
			prev_r = r
	return st.commit()


## Milestone 358: a FellowFoliagePusher3D under `body`, `y` above its origin (FellowEngine's; null elsewhere): the plants
## of grass() part round it, `radius` (m); with `trample` (0..1, milestone 363) they lie down along its path and stand up
## over 20 s. P.Character (trample 0.6), P.Enemy and P.ball() (0.8) have one.
## The weather (milestone 374): FellowEngine's rain or snow round the camera, its wind and, in a storm, lightning, under
## a Node3D "Weather" — "rain", "drizzle", "storm" (heavy rain, a gale, lightning), "snow" (8 cm of it, keeping the tracks
## of the kit's people, cars and balls), "blizzard" (snow in a gale) or "wind" (a breeze alone), the wind from `wind_yaw`
## degrees. Wet streets, puddles and the snow's cover on Forward+ and Mobile; the drops, the flakes and the wind on every
## renderer. Change it through its children: "Rain" (FellowRain3D: .rain, .wetness, .snow), "Wind" (FellowWind3D:
## .speed), "Lightning" (FellowLightning3D: .strike()). With P.environment(self, "overcast"). Null without FellowEngine.
static func weather(parent: Node, preset := "rain", wind_yaw := 30.0) -> Node3D:
	if not ClassDB.class_exists(&"FellowRain3D"):
		push_error("P.weather(): FellowEngine's FellowRain3D is not in this engine.")
		return null
	# [falling: rain (0) or snow (1), how hard, wetness, puddles, snow cover; the wind (m/s), lightning]
	var presets := {
		"rain": [0, 0.7, 1.0, 0.5, 0.0, 4.0, false],
		"drizzle": [0, 0.25, 0.6, 0.15, 0.0, 2.0, false],
		"storm": [0, 1.0, 1.0, 0.8, 0.0, 11.0, true],
		"snow": [1, 0.6, 0.0, 0.0, 1.0, 1.5, false],
		"blizzard": [1, 1.0, 0.0, 0.0, 1.0, 12.0, false],
		"wind": [-1, 0.0, 0.0, 0.0, 0.0, 7.0, false],
	}
	if not presets.has(preset):
		push_error("P.weather(): no preset '%s' (rain, drizzle, storm, snow, blizzard, wind): rain" % preset)
		preset = "rain"
	var w: Array = presets[preset]
	var root := Node3D.new()
	root.name = "Weather"
	if w[0] >= 0:
		var rain: Node3D = ClassDB.instantiate(&"FellowRain3D")
		rain.name = "Rain"
		rain.set("precipitation", w[0])
		rain.set("rain", w[1])
		rain.set("wetness", w[2])
		rain.set("puddles", w[3])
		rain.set("snow", w[4])
		root.add_child(rain)
		# (the kit's moving things are not roofs: the shelter's heightfield, made as the rain enters the tree, leaves out
		# their render layer)
		var shelter := func() -> void:
			var occ: Node = rain.call("get_occlusion")
			if occ:
				occ.set("heightfield_mask", 0xFFFFF & ~RENDER_MOVING & ~FirstPersonCamera.LAYER_SELF)
		rain.tree_entered.connect(shelter)
	var wind: Node3D = ClassDB.instantiate(&"FellowWind3D")
	wind.name = "Wind"
	wind.set("speed", w[5])
	wind.rotation_degrees.y = wind_yaw
	root.add_child(wind)
	if w[6] and ClassDB.class_exists(&"FellowLightning3D"):
		var bolt: Node3D = ClassDB.instantiate(&"FellowLightning3D")
		bolt.name = "Lightning"
		bolt.set("strikes_per_minute", 6.0)
		root.add_child(bolt)
	parent.add_child(root)
	return root


## A fire (milestone 377): FellowEngine's flames and smoke simulated in a box standing on `position` — "campfire" (knee
## high), "torch" (a flame for a pole's top), "bonfire" (a big one), "smoke" (a smouldering heap: smoke, no flame) — that
## lights the scene round it (its own light, flickering with the flames) and is heard (synthesised crackle and roar).
## Forward+ and Mobile draw it; Compatibility neither simulates nor draws it (the node's warning says so), and there a
## glow and a light stand in for the flames (milestone 387; not for "smoke"). The returned
## FellowGasVolume3D ("Fire") has the child "Emitter" (FellowGasEmitter3D: `emitting = false` puts it out). Null without
## FellowEngine.
static func fire(parent: Node, position: Vector3, preset := "campfire") -> Node3D:
	if not ClassDB.class_exists(&"FellowGasVolume3D"):
		push_error("P.fire(): FellowEngine's FellowGasVolume3D is not in this engine.")
		return null
	# [the box (m), cells along its longest side, the emitter's radius (m) and height above the floor (m), fuel, smoke,
	# temperature (K)]
	var presets := {
		"campfire": [Vector3(1.6, 2.5, 1.6), 32, 0.35, 0.12, 1.4, 0.4, 900.0],
		"torch": [Vector3(0.6, 1.2, 0.6), 24, 0.09, 0.06, 1.4, 0.2, 900.0],
		"bonfire": [Vector3(3.0, 6.0, 3.0), 48, 0.7, 0.3, 2.5, 1.0, 950.0],
		"smoke": [Vector3(1.5, 5.0, 1.5), 32, 0.3, 0.15, 0.0, 1.5, 420.0],
	}
	if not presets.has(preset):
		push_error("P.fire(): no preset '%s' (campfire, torch, bonfire, smoke): campfire" % preset)
		preset = "campfire"
	var f: Array = presets[preset]
	var volume: Node3D = ClassDB.instantiate(&"FellowGasVolume3D")
	volume.name = "Fire"
	volume.position = position
	volume.set("size", f[0])
	volume.set("resolution", f[1])
	volume.set("prewarm_steps", 60) # (burning already when the scene starts)
	if f[4] <= 0.0:
		volume.set("fire_light", false) # (smoke alone gives no light)
	var e: Node3D = ClassDB.instantiate(&"FellowGasEmitter3D")
	e.name = "Emitter"
	e.position.y = f[3]
	e.set("radius", f[2])
	e.set("fuel", f[4])
	e.set("smoke", f[5])
	e.set("temperature", f[6])
	volume.add_child(e)
	if f[4] > 0.0 and RenderingServer.get_current_rendering_method() == "gl_compatibility":
		# (milestone 387: the flames' stand-in where the volume is not drawn — a glow over the emitter and a light)
		glow(volume, Color(1.0, 0.5, 0.18), f[2] * 5.0, 2.0, Vector3(0, f[3] + f[2] * 1.6, 0))
		omni(volume, Vector3(0, f[3] + f[2] * 2.5, 0), Color(1.0, 0.6, 0.3), 1.5, f[2] * 20.0)
	parent.add_child(volume)
	return volume


static func foliage_pusher(body: Node3D, radius: float, y := 0.3, trample := 0.0) -> Node3D:
	if not ClassDB.class_exists(&"FellowFoliagePusher3D"):
		return null
	var p: Node3D = ClassDB.instantiate(&"FellowFoliagePusher3D")
	p.name = "FoliagePusher"
	p.position.y = y
	p.set("radius", radius)
	p.set("trample", trample)
	body.add_child(p)
	return p


## A box. Solid: a StaticBody3D at `center` with the mesh ("Mesh") and its collider; otherwise the MeshInstance3D.
static func box(parent: Node, center: Vector3, size: Vector3, material: Material, solid := true) -> Node3D:
	var m := BoxMesh.new()
	m.size = size
	var s := BoxShape3D.new()
	s.size = size
	return _shape(parent, center, m, s if solid else null, material)


## A cylinder standing on `base` (or a cone: top_radius 0).
static func cylinder(parent: Node, base: Vector3, radius: float, height: float, material: Material, solid := true, top_radius := -1.0, segments := 12) -> Node3D:
	var s := CylinderShape3D.new()
	s.radius = radius
	s.height = height
	return _shape(parent, base + Vector3(0, height * 0.5, 0), cylinder_mesh(radius, height, top_radius, segments),
			s if solid else null, material)


static func sphere(parent: Node, center: Vector3, radius: float, material: Material, solid := true, segments := 16) -> Node3D:
	var s := SphereShape3D.new()
	s.radius = radius
	return _shape(parent, center, sphere_mesh(radius, segments, maxi(segments / 2, 3)), s if solid else null, material)


static func _shape(parent: Node, center: Vector3, mesh: Mesh, shape: Shape3D, material: Material) -> Node3D:
	var mi := MeshInstance3D.new()
	mi.name = "Mesh"
	mi.mesh = mesh
	mi.material_override = material
	if shape == null:
		mi.position = center
		parent.add_child(mi)
		return mi
	var body := StaticBody3D.new()
	body.position = center
	body.add_child(mi)
	var cs := CollisionShape3D.new()
	cs.shape = shape
	body.add_child(cs)
	parent.add_child(body)
	return body


## Calls `candidate` until it gave `count` values (it returns null to reject one) or was called count × tries times:
## scattering. candidate() or candidate(so_far): the values accepted so far (to keep the next away from them).
static func sample(count: int, candidate: Callable, tries := 30) -> Array:
	var out := []
	var k := 0
	var with_so_far := candidate.get_argument_count() > 0
	while out.size() < count and k < count * tries:
		k += 1
		var v = candidate.call(out) if with_so_far else candidate.call()
		if v != null:
			out.append(v)
	return out


## Whether `p` is at least `distance` from every point of `points` (Vector3s or Transform3Ds) on the ground plane.
static func spaced(points: Array, p: Vector3, distance: float) -> bool:
	for q in points:
		var o: Vector3 = q.origin if q is Transform3D else q
		if Vector2(o.x - p.x, o.z - p.z).length() < distance:
			return false
	return true


static func flat_distance(a: Vector3, b: Vector3) -> float:
	return Vector2(a.x - b.x, a.z - b.z).length()


## Many copies of a mesh (trees, rocks, grass) in one MultiMeshInstance3D, one per transform.
static func multimesh(parent: Node, mesh: Mesh, material: Material, transforms: Array, shadow := true) -> MultiMeshInstance3D:
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.mesh = mesh
	mm.instance_count = transforms.size()
	for i in transforms.size():
		mm.set_instance_transform(i, transforms[i])
	var mmi := MultiMeshInstance3D.new()
	mmi.multimesh = mm
	mmi.material_override = material
	if not shadow:
		mmi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	parent.add_child(mmi)
	return mmi


## A collider at each transform (of a multimesh's copies), sized by its smallest scale: {"cylinder": [radius, height]},
## {"sphere": radius} or {"box": Vector3}, "y": its centre that far above the transform's origin (scaled too),
## "layer": its collision layer (P.LAYER_CAMERA: the camera's only, bodies pass through).
static func solids(parent: Node, transforms: Array, spec: Dictionary) -> Array[StaticBody3D]:
	var out: Array[StaticBody3D] = []
	for t: Transform3D in transforms:
		var sc := t.basis.get_scale()
		var s := minf(sc.x, minf(sc.y, sc.z))
		var shape: Shape3D
		if spec.has("cylinder"):
			var c := CylinderShape3D.new()
			c.radius = spec.cylinder[0] * s
			c.height = spec.cylinder[1] * s
			shape = c
		elif spec.has("sphere"):
			var sp := SphereShape3D.new()
			sp.radius = spec.sphere * s
			shape = sp
		elif spec.has("box"):
			var bx := BoxShape3D.new()
			bx.size = spec.box * s
			shape = bx
		else:
			push_error("proto: solids() needs cylinder, sphere or box")
			return out
		var body := StaticBody3D.new()
		body.position = t.origin + Vector3(0, spec.get("y", 0.0) * s, 0)
		body.collision_layer = spec.get("layer", LAYER_WORLD)
		body.collision_mask = 0
		var cs := CollisionShape3D.new()
		cs.shape = shape
		body.add_child(cs)
		parent.add_child(body)
		out.append(body)
	return out


## A navigation mesh baked now from the solid world under `parent` (its StaticBody3D colliders on LAYER_WORLD: terrain,
## boxes, solids; not the characters, not LAYER_CAMERA's crowns), for walkers `radius` wide and `height` tall that climb
## steps of `climb` m and slopes of `slope` degrees (heights in the mesh's 0.25 m cells): P.Enemy then finds its way
## round walls (NavigationServer3D's paths). Call it once the world is built. Returns the NavigationRegion3D ("Navigation").
static func navigation(parent: Node, radius := 0.5, height := 1.75, climb := 0.5, slope := 40.0) -> NavigationRegion3D:
	var nm := NavigationMesh.new()
	nm.geometry_parsed_geometry_type = NavigationMesh.PARSED_GEOMETRY_STATIC_COLLIDERS
	nm.geometry_collision_mask = LAYER_WORLD
	nm.agent_radius = radius
	nm.agent_height = height
	nm.agent_max_climb = climb
	nm.agent_max_slope = slope
	var source := NavigationMeshSourceGeometryData3D.new()
	NavigationServer3D.parse_source_geometry_data(nm, source, parent)
	NavigationServer3D.bake_from_source_geometry_data(nm, source)
	var region := NavigationRegion3D.new()
	region.name = "Navigation"
	region.navigation_mesh = nm
	parent.add_child(region)
	return region


## A crate: a RigidBody3D box of `mass` kg at `center` on the world's layer, which falls, tumbles and is pushed (the kit's
## character pushes with its push_force).
static func crate(parent: Node, center: Vector3, size := Vector3.ONE, mass := 10.0, material: Material = null) -> RigidBody3D:
	var body := RigidBody3D.new()
	body.name = "Crate"
	body.mass = mass
	body.position = center
	var mi := MeshInstance3D.new()
	mi.name = "Mesh"
	var m := BoxMesh.new()
	m.size = size
	mi.mesh = m
	mi.material_override = material if material != null else mat(Color(0.6, 0.42, 0.24), 0.85)
	body.add_child(mi)
	var cs := CollisionShape3D.new()
	var s := BoxShape3D.new()
	s.size = size
	cs.shape = s
	body.add_child(cs)
	parent.add_child(body)
	return body



## A rigid ball (milestone 355): a boulder to roll, a ball to kick. With FellowEngine's bodies it knocks the kit's
## characters and enemies it comes at (their `weight`, rigid_pushed_mass), and they push it. `rough` (0-1): a flat-shaded
## rock with fewer sides; 0 a smooth ball.
static func ball(parent: Node, center: Vector3, radius := 0.5, mass := 10.0, material: Material = null, rough := 0.6) -> RigidBody3D:
	var body := RigidBody3D.new()
	body.name = "Ball"
	body.mass = mass
	body.position = center
	var mi := MeshInstance3D.new()
	mi.name = "Mesh"
	var segments := int(lerpf(24.0, 7.0, clampf(rough, 0.0, 1.0)))
	mi.mesh = sphere_mesh(radius, segments, maxi(4, segments / 2))
	mi.material_override = material if material != null else mat(Color(0.5, 0.48, 0.44), 0.9, {"flat": rough > 0.3})
	body.add_child(mi)
	var cs := CollisionShape3D.new()
	var s := SphereShape3D.new()
	s.radius = radius
	cs.shape = s
	body.add_child(cs)
	foliage_pusher(body, radius + 0.1, 0.0, 0.8) # (milestones 358, 363: the grass parts round it, a path behind it)
	if ClassDB.class_exists(&"FellowSnowTracker3D"):
		# Milestone 374: a groove in the snow (P.weather), pressed from its centre while it touches the ground.
		var t: Node3D = ClassDB.instantiate(&"FellowSnowTracker3D")
		t.name = "SnowTracker"
		t.set("radius", radius * 0.6)
		t.set("contact_height", radius + 0.15)
		body.add_child(t)
	Feet.draw_as_moving(body)
	parent.add_child(body)
	return body


## A smooth path through `points` (Vector3s on the ground; a loop when `closed`): a Catmull-Rom curve with a frame every
## `step` metres along it — its origin on the path, its -Z along it, its X to the right (milestone 360). For P.road(),
## a track's barriers (each frame's origin moved along its X) and its checkpoints.
static func path(points: Array, step := 2.0, closed := true) -> Array[Transform3D]:
	var n := points.size()
	var dense: Array[Vector3] = []
	var segs := n if closed else n - 1
	for i in segs:
		var p0: Vector3 = points[(i - 1 + n) % n] if (closed or i > 0) else points[i]
		var p1: Vector3 = points[i]
		var p2: Vector3 = points[(i + 1) % n]
		var p3: Vector3 = points[(i + 2) % n] if (closed or i + 2 < n) else p2
		var k := maxi(2, int(ceil(p1.distance_to(p2) / (step * 0.25))))
		for j in k:
			var t := float(j) / k
			var t2 := t * t
			var t3 := t2 * t
			dense.append(0.5 * (2.0 * p1 + (p2 - p0) * t + (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3) * t2 + (3.0 * p1 - p0 - 3.0 * p2 + p3) * t3))
	if not closed:
		dense.append(points[n - 1])
	# Evenly spaced along the dense polyline.
	var out: Array[Transform3D] = []
	var along := 0.0
	var next := 0.0
	var m := dense.size()
	for i in (m if closed else m - 1):
		var a := dense[i]
		var b := dense[(i + 1) % m]
		var l := a.distance_to(b)
		while next <= along + l and l > 1e-6:
			var p := a.lerp(b, (next - along) / l)
			var f := Vector3(b.x - a.x, 0.0, b.z - a.z).normalized()
			out.append(Transform3D(Basis(f.cross(Vector3.UP), Vector3.UP, -f), p))
			next += step
		along += l
	return out


## A road along a path's frames (P.path()): a flat strip `width` wide just above the ground, its centre line dashed;
## no collider (it lies on the ground's). Returns its MeshInstance3D.
static func road(parent: Node, frames: Array, width := 8.0, color := Color(0.2, 0.2, 0.22)) -> MeshInstance3D:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var n := frames.size()
	var closed := n > 2 and (frames[0] as Transform3D).origin.distance_to((frames[n - 1] as Transform3D).origin) < 3.0 * (frames[0] as Transform3D).origin.distance_to((frames[1] as Transform3D).origin)
	for i in (n if closed else n - 1):
		var a: Transform3D = frames[i]
		var b: Transform3D = frames[(i + 1) % n]
		for side in [[-0.5 * width, -0.08], [0.08, 0.5 * width]]:
			var al: Vector3 = a.origin + a.basis.x * side[0] + Vector3.UP * 0.03
			var ar: Vector3 = a.origin + a.basis.x * side[1] + Vector3.UP * 0.03
			var bl: Vector3 = b.origin + b.basis.x * side[0] + Vector3.UP * 0.03
			var br: Vector3 = b.origin + b.basis.x * side[1] + Vector3.UP * 0.03
			for v in [al, bl, br, al, br, ar]:
				st.set_normal(Vector3.UP)
				st.set_color(color)
				st.add_vertex(v)
		# The centre line: a dash every other frame.
		var c := color.lightened(0.75) if i % 2 == 0 else color
		var a0 := a.origin - a.basis.x * 0.08 + Vector3.UP * 0.03
		var a1 := a.origin + a.basis.x * 0.08 + Vector3.UP * 0.03
		var b0 := b.origin - b.basis.x * 0.08 + Vector3.UP * 0.03
		var b1 := b.origin + b.basis.x * 0.08 + Vector3.UP * 0.03
		for v in [a0, b0, b1, a0, b1, a1]:
			st.set_normal(Vector3.UP)
			st.set_color(c)
			st.add_vertex(v)
	var mi := MeshInstance3D.new()
	mi.name = "Road"
	mi.mesh = st.commit()
	mi.material_override = mat(Color.WHITE, 0.8, {"vertex_color": true, "vertex_color_is_srgb": true})
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	parent.add_child(mi)
	return mi


## A car (milestone 360): FellowEngine's FellowVehicle3D — 1 400 kg, rear-driven, an automatic gearbox, its assists on
## — a box body and cabin in `color`, four wheels on their suspension, skid marks, tyre smoke and its engine's sound,
## driven by the actions (car.gd: move_forward the throttle, move_back the brake and reverse, move_left / move_right,
## jump the handbrake). At `position` facing `yaw` (its -Z turned about up). Milestone 372: its rear wheels part
## `P.grass` and leave two tracks lying down behind them (two FellowFoliagePusher3D, "TrackLeft" and "TrackRight").
## Null without FellowEngine.
static func car(parent: Node, position: Vector3, color := Color(0.78, 0.18, 0.14), yaw := 0.0) -> RigidBody3D:
	if not ClassDB.class_exists(&"FellowVehicle3D"):
		push_error("P.car(): FellowEngine's FellowVehicle3D is not in this engine.")
		return null
	var body: RigidBody3D = ClassDB.instantiate(&"FellowVehicle3D")
	body.name = "Car"
	body.set_script(preload("car.gd"))
	body.center_of_mass_mode = RigidBody3D.CENTER_OF_MASS_MODE_CUSTOM
	body.center_of_mass = Vector3(0, 0.45, 0.1)
	body.transform = Transform3D(Basis(Vector3.UP, yaw), position)
	var paint := mat(color, 0.4, {"metallic": 0.3})
	var dark := mat(Color(0.08, 0.08, 0.09), 0.9)
	var glass := mat(Color(0.15, 0.2, 0.26), 0.15, {"metallic": 0.5})
	var cs := CollisionShape3D.new()
	var shape := BoxShape3D.new()
	shape.size = Vector3(1.8, 0.55, 4.2)
	cs.shape = shape
	cs.position = Vector3(0, 0.62, 0)
	body.add_child(cs)
	for part in [[Vector3(1.8, 0.55, 4.2), Vector3(0, 0.62, 0), paint], [Vector3(1.5, 0.45, 2.0), Vector3(0, 1.12, 0.2), glass],
			[Vector3(1.86, 0.22, 0.14), Vector3(0, 0.48, -2.08), dark], [Vector3(1.86, 0.22, 0.14), Vector3(0, 0.48, 2.08), dark]]:
		var mi := MeshInstance3D.new()
		var bm := BoxMesh.new()
		bm.size = part[0]
		mi.mesh = bm
		mi.position = part[1]
		mi.material_override = part[2]
		body.add_child(mi)
	var tyre := cylinder_mesh(0.34, 0.24, -1.0, 16, 1)
	for i in 4:
		var front := i < 2
		var w: Node3D = ClassDB.instantiate(&"FellowWheel3D")
		w.name = ["FrontLeft", "FrontRight", "RearLeft", "RearRight"][i]
		w.position = Vector3(-0.82 if i % 2 == 0 else 0.82, 0.34, -1.35 if front else 1.35)
		w.set("steering", front)
		w.set("driven", not front)
		w.set("handbrake", not front)
		var tm := MeshInstance3D.new()
		tm.mesh = tyre
		tm.material_override = dark
		tm.rotation_degrees = Vector3(0, 0, 90)
		w.add_child(tm)
		body.add_child(w)
		if not front:
			# Milestone 372 (decision 0529): grass parts round the rear wheels and lies down in two tracks behind them
			# (the front wheels run in the same tracks). Every car's tracks are pressed; the parting is the eight
			# pushers nearest the camera's.
			var p := foliage_pusher(body, 0.32, 0.25, 1.0)
			if p:
				p.name = "Track" + ("Left" if i % 2 == 0 else "Right")
				p.position = Vector3(w.position.x, 0.25, w.position.z)
		if ClassDB.class_exists(&"FellowSnowTracker3D"):
			# Milestone 374: each wheel's groove in the snow (P.weather).
			var t: Node3D = ClassDB.instantiate(&"FellowSnowTracker3D")
			t.name = "Snow" + w.name
			t.set("radius", 0.12)
			t.set("contact_height", 0.3)
			t.position = Vector3(w.position.x, 0.0, w.position.z)
			body.add_child(t)
	if ClassDB.class_exists(&"FellowVehicleEffects3D"):
		var fx: Node = ClassDB.instantiate(&"FellowVehicleEffects3D")
		fx.name = "Effects"
		body.add_child(fx)
	Feet.draw_as_moving(body) # (milestone 374: not a roof to the rain's shelter)
	parent.add_child(body)
	return body


# ------------------------------------------------------------------ sound

## An AudioStreamPlayer (or, with `at`, an AudioStreamPlayer3D under `at`) of `sound`: a preset's name or a spec of
## sfx.gd (made from code), or any AudioStream. play() it when it happens; `polyphony` copies can sound at once.
static func sound(parent: Node, sound: Variant, volume_db := 0.0, at: Node3D = null, polyphony := 4) -> Node:
	var stream: AudioStream = sound if sound is AudioStream else Sfx.make(sound)
	var p: Node
	if at != null:
		var p3 := AudioStreamPlayer3D.new()
		p3.stream = stream
		p3.volume_db = volume_db
		p3.max_polyphony = polyphony
		p3.unit_size = 6.0
		at.add_child(p3)
		p = p3
	else:
		var p2 := AudioStreamPlayer.new()
		p2.stream = stream
		p2.volume_db = volume_db
		p2.max_polyphony = polyphony
		parent.add_child(p2)
		p = p2
	p.name = "Sound" + (str(sound).capitalize().replace(" ", "") if sound is String else "")
	return p


# ------------------------------------------------------------------ people

## A simple person: a capsule body, a head, a pointed hood (or not), feet at the node's origin. Its meshes are the
## children "Body", "Head" and "Hood".
static func figure(parent: Node, body_color: Color, head_color := Color(0.95, 0.79, 0.65), hood := true, height := 1.75) -> Node3D:
	var f := Node3D.new()
	f.name = "Figure"
	var k := height / 1.75
	var cloak := mat(body_color, 0.8)
	var b := MeshInstance3D.new()
	b.name = "Body"
	var bm := CapsuleMesh.new()
	bm.radius = 0.34 * k
	bm.height = 1.43 * k
	b.mesh = bm
	b.material_override = cloak
	b.position.y = 0.72 * k
	f.add_child(b)
	var h := MeshInstance3D.new()
	h.name = "Head"
	var hm := SphereMesh.new()
	hm.radius = 0.27 * k
	hm.height = 0.54 * k
	h.mesh = hm
	h.material_override = mat(head_color, 0.7)
	h.position.y = 1.52 * k
	f.add_child(h)
	if hood:
		var c := MeshInstance3D.new()
		c.name = "Hood"
		var cm := CylinderMesh.new()
		cm.top_radius = 0.0
		cm.bottom_radius = 0.33 * k
		cm.height = 0.55 * k
		c.mesh = cm
		c.material_override = cloak
		c.position.y = 1.78 * k
		f.add_child(c)
	parent.add_child(f)
	return f


# ------------------------------------------------------------------ rules

## Things to collect (or to touch once): each a node, where it started, whether it was taken, and anything else the game
## keeps with it. `touch(pos, radius)` takes those within reach and returns them (hidden); `reset()` puts them back.
class Group:
	extends RefCounted
	var items: Array[Dictionary] = []

	## Adds a node (already in the scene; a Node3D, or a Node2D for P2's games) as an item: {"node", "home" (its
	## position now), "taken": false} and `data`.
	func add(node: Node, data := {}) -> Dictionary:
		var item := {"node": node, "home": node.position, "taken": false}
		item.merge(data)
		items.append(item)
		return item

	## The items not yet taken whose node is within `radius` of `pos` (globally; a Vector3, or a Vector2 in 2D): marked
	## taken, hidden, returned.
	func touch(pos: Variant, radius: float) -> Array[Dictionary]:
		var out: Array[Dictionary] = []
		for item in items:
			if not item.taken and item.node.global_position.distance_to(pos) < radius:
				item.taken = true
				item.node.visible = false
				out.append(item)
		return out

	func taken() -> int:
		return items.filter(func(i): return i.taken).size()

	func left() -> int:
		return items.size() - taken()

	## The items not taken.
	func active() -> Array:
		return items.filter(func(i): return not i.taken)

	func reset() -> void:
		for item in items:
			item.taken = false
			item.node.visible = true
			item.node.position = item.home


# ------------------------------------------------------------------ interface

## The kit's look for controls: a font size of 20 with an outline, rounded translucent panels, buttons in `accent`,
## progress bars (P.bar sets their fill).
static func theme(accent := Color(1.0, 0.84, 0.35)) -> Theme:
	var t := Theme.new()
	t.default_font_size = 20
	t.set_color("font_color", "Label", Color(0.91, 0.93, 0.99))
	t.set_color("font_outline_color", "Label", Color(0.03, 0.05, 0.11, 0.85))
	t.set_constant("outline_size", "Label", 6)
	var panel := StyleBoxFlat.new()
	panel.bg_color = Color(0.03, 0.05, 0.11, 0.62)
	panel.border_color = Color(1, 1, 1, 0.12)
	panel.set_border_width_all(1)
	panel.set_corner_radius_all(14)
	panel.content_margin_left = 14
	panel.content_margin_right = 14
	panel.content_margin_top = 8
	panel.content_margin_bottom = 8
	t.set_stylebox("panel", "PanelContainer", panel)
	var b := StyleBoxFlat.new()
	b.bg_color = accent
	b.set_corner_radius_all(14)
	b.content_margin_left = 28
	b.content_margin_right = 28
	b.content_margin_top = 12
	b.content_margin_bottom = 12
	var bh := b.duplicate() as StyleBoxFlat
	bh.bg_color = accent.lightened(0.3)
	t.set_stylebox("normal", "Button", b)
	t.set_stylebox("hover", "Button", bh)
	t.set_stylebox("pressed", "Button", bh)
	t.set_stylebox("focus", "Button", StyleBoxEmpty.new())
	for c in ["font_color", "font_hover_color", "font_pressed_color", "font_focus_color"]:
		t.set_color(c, "Button", Color(0.1, 0.07, 0.02))
	var bg := StyleBoxFlat.new()
	bg.bg_color = Color(1, 1, 1, 0.1)
	bg.set_corner_radius_all(6)
	var fill := StyleBoxFlat.new()
	fill.bg_color = accent
	fill.set_corner_radius_all(6)
	t.set_stylebox("background", "ProgressBar", bg)
	t.set_stylebox("fill", "ProgressBar", fill)
	t.set_constant("separation", "HBoxContainer", 14)
	t.set_constant("separation", "VBoxContainer", 4)
	return t


## A CanvasLayer (added to `parent`) and its full-window root Control (returned) with the kit's theme: the place for
## a HUD and screens. It lets the mouse through where it has no control.
static func ui(parent: Node, accent := Color(1.0, 0.84, 0.35)) -> Control:
	var layer := CanvasLayer.new()
	layer.name = "UI"
	parent.add_child(layer)
	var root := Control.new()
	root.name = "Root"
	root.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	root.mouse_filter = Control.MOUSE_FILTER_IGNORE
	root.theme = theme(accent)
	layer.add_child(root)
	return root


## A label in `parent`. size 0 and color null: the theme's.
static func label(parent: Node, text: String, size := 0, color: Variant = null) -> Label:
	var l := Label.new()
	l.text = text
	if size > 0:
		l.add_theme_font_size_override("font_size", size)
	if color != null:
		l.add_theme_color_override("font_color", color)
	parent.add_child(l)
	return l


## A bar (0 to 100) in `color`.
static func bar(parent: Node, color: Color, width := 190.0, height := 12.0) -> ProgressBar:
	var p := ProgressBar.new()
	p.show_percentage = false
	p.custom_minimum_size = Vector2(width, height)
	p.value = 100.0
	var fill := StyleBoxFlat.new()
	fill.bg_color = color
	fill.set_corner_radius_all(int(height * 0.5))
	p.add_theme_stylebox_override("fill", fill)
	parent.add_child(p)
	return p


## "♥♥♡": `n` of `of`.
static func hearts(n: int, of: int) -> String:
	return "♥".repeat(maxi(n, 0)) + "♡".repeat(maxi(of - n, 0))


## The HUD's top bar: `hud.left` (an HBoxContainer in a panel at the top left) and `hud.right` (a VBoxContainer in a
## panel at the top right); a panel shows once something is in it. On a window too narrow for both the right one goes
## under the left (a flow container: no layout code for phones). `hud.left_panel`, `hud.right_panel`: the panels.
class Hud:
	extends HFlowContainer
	var left: HBoxContainer
	var right: VBoxContainer
	var left_panel: PanelContainer
	var right_panel: PanelContainer

	func _init() -> void:
		name = "Hud"
		mouse_filter = Control.MOUSE_FILTER_IGNORE
		add_theme_constant_override("h_separation", 12)
		add_theme_constant_override("v_separation", 10)
		left_panel = _panel()
		left = HBoxContainer.new()
		left_panel.add_child(left)
		var gap := Control.new()
		gap.size_flags_horizontal = Control.SIZE_EXPAND_FILL
		gap.mouse_filter = Control.MOUSE_FILTER_IGNORE
		add_child(gap)
		right_panel = _panel()
		right = VBoxContainer.new()
		right_panel.add_child(right)
		left.child_entered_tree.connect(func(_n): left_panel.show())
		right.child_entered_tree.connect(func(_n): right_panel.show())

	func _panel() -> PanelContainer:
		var p := PanelContainer.new()
		p.mouse_filter = Control.MOUSE_FILTER_IGNORE
		p.visible = false
		add_child(p)
		return p


static func hud(ui_root: Control, margin := Vector2(16, 12)) -> Hud:
	var h := Hud.new()
	h.set_anchors_and_offsets_preset(Control.PRESET_TOP_WIDE)
	h.offset_left = margin.x
	h.offset_right = -margin.x
	h.offset_top = margin.y
	ui_root.add_child(h)
	return h


## A screen over the game (a title, an end, a pause): the window dimmed, a title, a text, a smaller hint and a button
## that calls `pressed`. `screen.title`, `.text`, `.hint`, `.button`; `screen.say(title, text, color)` changes them.
class Screen:
	extends Control
	var title: Label
	var text: Label
	var hint: Label
	var button: Button

	func say(heading: String, body: String, color: Variant = null) -> void:
		title.text = heading
		text.text = body
		text.visible = body != ""
		if color != null:
			title.add_theme_color_override("font_color", color)


static func screen(ui_root: Control, heading: String, body: String, button_text: String, pressed: Callable, hint := "", title_color := Color(1.0, 0.84, 0.35), title_size := 72) -> Screen:
	var s := Screen.new()
	s.name = "Screen"
	s.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	var dim := ColorRect.new()
	dim.color = Color(0.027, 0.05, 0.11, 0.6)
	dim.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	s.add_child(dim)
	var box := VBoxContainer.new()
	box.set_anchors_and_offsets_preset(Control.PRESET_CENTER)
	box.grow_horizontal = Control.GROW_DIRECTION_BOTH
	box.grow_vertical = Control.GROW_DIRECTION_BOTH
	box.alignment = BoxContainer.ALIGNMENT_CENTER
	box.add_theme_constant_override("separation", 14)
	s.add_child(box)
	s.title = label(box, heading, title_size, title_color)
	s.text = label(box, body, 19, Color(0.79, 0.83, 0.93))
	s.hint = label(box, hint, 16, Color(0.79, 0.83, 0.93))
	for l in [s.title, s.text, s.hint]:
		l.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
	s.text.visible = body != ""
	s.hint.visible = hint != ""
	s.button = Button.new()
	s.button.text = button_text
	s.button.focus_mode = Control.FOCUS_NONE # keys go to the game's actions (Space is a jump, not a click)
	s.button.size_flags_horizontal = Control.SIZE_SHRINK_CENTER
	s.button.pressed.connect(pressed)
	box.add_child(s.button)
	ui_root.add_child(s)
	return s
