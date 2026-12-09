// FellowEngine aerial perspective (decision 0108) at a pixel, shared by fellow_atmosphere.glsl's MODE_APPLY (a compute
// pass writing a storage colour buffer: Forward+) and fellow_atmosphere_raster.glsl (drawn and blended into a colour
// attachment: the Mobile renderer, milestone 378). Needs fellow_atmosphere_params_inc.glsl's `params`.

layout(set = 0, binding = 3) uniform sampler3D aerial_lut;
layout(set = 0, binding = 4) uniform sampler2D depth_buffer;

// False on the sky; else the light the air adds between the camera and the surface at `pos` (r_add) and the share of
// the surface's own that reaches the camera (r_transmittance).
bool fellow_aerial_at(ivec2 pos, out vec3 r_add, out float r_transmittance) {
	r_add = vec3(0.0);
	r_transmittance = 1.0;
	float depth = texelFetch(depth_buffer, pos, 0).r;
	if (depth == 0.0) {
		return false; // the sky
	}
	vec2 uv = (vec2(pos) + 0.5) / vec2(params.screen.xy);
	vec4 wp = params.inv_view_projection * vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
	float dist_km = length(wp.xyz / wp.w) * 0.001 * params.sun_illuminance.w;
	float slices = float(params.sizes.w);
	float z = sqrt(max(dist_km, 0.0) / params.radii.z) * slices - 1.0;
	float w = clamp(z + 1.0, 0.0, 1.0); // before the first slice's distance: faded in from nothing
	vec4 ap = textureLod(aerial_lut, vec3(uv, (max(z, 0.0) + 0.5) / slices), 0.0);
	vec3 inscatter = ap.rgb * w;
	r_transmittance = mix(1.0, ap.a, w);
	r_add = inscatter * params.sun_illuminance.rgb;
	return true;
}
