// FellowEngine sky atmosphere's parameters (decision 0108), shared by fellow_atmosphere.glsl and (milestone 378) the
// Mobile renderer's aerial perspective, fellow_atmosphere_raster.glsl.

layout(set = 0, binding = 0, std140) uniform Params {
	mat4 inv_view_projection; // NDC (x, y, depth) to the position relative to the camera (decision 0211)
	vec4 sun_direction; // world, towards the sun; w: the sun's disk angular radius
	vec4 camera_position; // world (metres); w: the ground's height (metres)
	vec4 rayleigh_scattering; // per km; w: scale height (km)
	vec4 mie_scattering; // per km; w: scale height (km)
	vec4 mie_absorption; // per km; w: phase g
	vec4 ozone_absorption; // per km; w: ozone layer centre (km)
	vec4 ground_albedo; // w: ozone layer width (km)
	vec4 radii; // bottom radius, top radius (km), aerial max distance (km), multi-scattering factor
	ivec4 sizes; // sky-view w, h; aerial w (= h), aerial depth
	vec4 sun_illuminance; // rgb: the sun's colour times its energy times the intensity; w: aerial distance scale
	ivec4 screen; // the colour buffer's size
}
params;
