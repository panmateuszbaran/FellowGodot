// FellowEngine volumetric clouds' parameters (decision 0109), shared by fellow_clouds.glsl and (milestone 378) the
// Mobile renderer's composite, fellow_clouds_raster.glsl.

layout(set = 0, binding = 0, std140) uniform Params {
	mat4 inv_view_projection; // NDC (x, y, depth * 2 - 1) to the position relative to the camera (decision 0211)
	mat4 prev_view_projection; // relative to the camera, to the previous frame's clip (the reprojection of the clouds' far points)
	vec4 camera_position; // world, metres; w: the ground's height
	vec4 sun_direction; // world, towards the sun; w: the time (s)
	vec4 sun_color; // the sun's illuminance (colour * energy)
	vec4 ambient_color; // the sky's light on the clouds' tops (without the atmosphere); w: the ground's albedo
	vec4 layer; // bottom altitude, thickness (km), coverage, density
	vec4 shape; // shape scale (1 / km), detail scale (1 / km), wind x, wind z (km / s)
	vec4 misc; // max distance (km), fade distance (km), history blend, frame
	ivec4 sizes; // trace w, h; screen w, h
	ivec4 flags; // x: 1 the atmosphere's tables are bound (the sun through the atmosphere, the sky's light); y: 1 interleaved; w: 1 the detail (decision 0310), 2 its realism too (decision 0324)
	// (each frame one pixel of every 2 x 2 block traced, decision 0115); z: this frame's pixel in the block (0-3)
	vec4 flash; // a lightning flash (decision 0131): its position relative to the camera (m), the radius it lights (m)
	vec4 flash_color; // its light (colour * energy); w: 1 when there is one
	vec4 shadow; // the clouds' shadow map (decision 0133): its centre x, z (m), its side (m), the ground's height (m)
	vec4 precip; // rain shafts (decision 0135): the rain's rate (0..1), 1 when it snows
	vec4 field; // xy: the world's x, z (km) at the planet-centred frame's top, (0, PLANET_RADIUS, 0) (decision 0211)
	vec4 light; // rgb: the clouds' scattered light multiplied by it (milestone 257, post/clouds/light_color)
}
params;
