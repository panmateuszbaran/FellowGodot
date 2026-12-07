extends RefCounted
## FellowEngine's agent toolkit (milestone 337): draft quality for pictures taken without a GPU. On lavapipe (Mesa's
## CPU Vulkan driver) SDFGI, volumetric fog and the screen-space effects take most of a frame; a draft keeps what tells
## an agent whether a scene reads right (geometry, materials, lights and their shadows, fog, glow, the UI) and drops
## them. Used by fellow_live.gd (`live`, `play` and the MCP server with --draft) and fellow_agent.gd (`capture --draft`).


static func apply_environment(env: Environment) -> void:
	if env == null:
		return
	env.sdfgi_enabled = false
	env.volumetric_fog_enabled = false
	env.ssao_enabled = false
	env.ssil_enabled = false
	env.ssr_enabled = false


## The environments of a tree (WorldEnvironment nodes, cameras' own) set to draft. Cheap: call it again before each
## picture, a game may make its environment at any time.
static func apply_tree(node: Node) -> void:
	if node is WorldEnvironment:
		apply_environment((node as WorldEnvironment).environment)
	elif node is Camera3D:
		apply_environment((node as Camera3D).environment)
	for c in node.get_children():
		apply_tree(c)


static func apply_viewport(vp: Viewport) -> void:
	vp.msaa_3d = Viewport.MSAA_DISABLED
	vp.screen_space_aa = Viewport.SCREEN_SPACE_AA_DISABLED
	vp.use_taa = false
