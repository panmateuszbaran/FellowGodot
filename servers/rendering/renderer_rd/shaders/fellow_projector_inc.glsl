// FellowEngine (milestone 317, decision 0469): an omni or spot light's projector (an IES profile's, FellowIESTexture;
// any texture) for the global illumination's light passes (SDFGI's direct light, VoxelGI's), which have no light
// matrices: the light's +X and +Y axes in their space (unit; +Z their cross product), a spot light's tan(angle) in
// p_axis_x.w (0 for an omni light), and its rectangle in the decal atlas as the light storage gives it to the opaque
// pass (an omni light's two paraboloids, a spot light's frustum flipped). p_v: from the light to the point.
vec3 fellow_gi_projector(vec3 p_v, vec4 p_axis_x, vec4 p_axis_y, vec4 p_rect, texture2D p_atlas, sampler p_sampler) {
	vec3 local = vec3(dot(p_v, p_axis_x.xyz), dot(p_v, p_axis_y.xyz), dot(p_v, cross(p_axis_x.xyz, p_axis_y.xyz)));
	vec2 uv;
	if (p_axis_x.w > 0.0) {
		// The spot light's shadow camera: a perspective of twice its angle along its -Z.
		uv = (local.xy / max(-local.z, 1e-6) / p_axis_x.w) * 0.5 + 0.5;
		uv = uv * p_rect.zw + p_rect.xy;
	} else {
		local = normalize(local);
		vec4 rect = p_rect;
		if (local.z >= 0.0) {
			rect.y += rect.w;
		}
		uv = (local.xy / (1.0 + abs(local.z)) * 0.5 + 0.5) * rect.zw;
		vec2 texel_size = 1.0 / vec2(textureSize(sampler2D(p_atlas, p_sampler), 0));
		uv = clamp(uv, texel_size * 0.5, rect.zw - texel_size * 0.5) + rect.xy;
	}
	vec4 p = textureLod(sampler2D(p_atlas, p_sampler), uv, 0.0);
	return p.rgb * p.a;
}
