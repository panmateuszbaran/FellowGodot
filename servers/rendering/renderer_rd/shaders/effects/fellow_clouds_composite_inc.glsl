// FellowEngine volumetric clouds over the colour buffer (decision 0109), shared by fellow_clouds.glsl's MODE_COMPOSITE
// (a compute pass writing a storage colour buffer: Forward+) and fellow_clouds_raster.glsl (drawn and blended into a
// colour attachment: the Mobile renderer, milestone 378). Needs fellow_clouds_params_inc.glsl's `params`.

layout(set = 0, binding = 1) uniform sampler2D clouds_tex;
layout(set = 0, binding = 2) uniform sampler2D depth_buffer;

// The clouds at the pixel `pos`: false where a surface stands in front of the sky. r_clouds: their light (rgb) and the
// share of the colour behind them that shows (a); r_flash: a lightning flash's glow inside them (decision 0131), added
// after, while r_has_flash.
bool fellow_clouds_over(ivec2 pos, out vec4 r_clouds, out vec3 r_flash, out bool r_has_flash) {
	r_clouds = vec4(0.0, 0.0, 0.0, 1.0);
	r_flash = vec3(0.0);
	r_has_flash = false;
	if (texelFetch(depth_buffer, pos, 0).r != 0.0) {
		return false; // a surface in front of the sky (the clouds are kilometres away)
	}
	vec2 uv = (vec2(pos) + 0.5) / vec2(params.sizes.zw);
	vec4 c;
	if (params.flags.w >= 2) {
		// Decision 0324: the half-resolution clouds upsampled by Catmull-Rom (nine bilinear taps), clamped to their
		// 2 x 2 texels (no ringing): bilinear had blurred their edges over three or four pixels — soft, near, out of
		// focus.
		vec2 size = vec2(params.sizes.xy);
		vec2 st = uv * size - 0.5;
		vec2 f = fract(st);
		vec2 b = floor(st) + 0.5;
		vec2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));
		vec2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);
		vec2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));
		vec2 w3 = f * f * (-0.5 + 0.5 * f);
		vec2 w12 = w1 + w2;
		vec2 o12 = w2 / w12;
		vec2 t0 = (b - 1.0) / size;
		vec2 t3 = (b + 2.0) / size;
		vec2 t12 = (b + o12) / size;
		c = vec4(0.0);
		c += textureLod(clouds_tex, vec2(t0.x, t0.y), 0.0) * w0.x * w0.y;
		c += textureLod(clouds_tex, vec2(t12.x, t0.y), 0.0) * w12.x * w0.y;
		c += textureLod(clouds_tex, vec2(t3.x, t0.y), 0.0) * w3.x * w0.y;
		c += textureLod(clouds_tex, vec2(t0.x, t12.y), 0.0) * w0.x * w12.y;
		c += textureLod(clouds_tex, vec2(t12.x, t12.y), 0.0) * w12.x * w12.y;
		c += textureLod(clouds_tex, vec2(t3.x, t12.y), 0.0) * w3.x * w12.y;
		c += textureLod(clouds_tex, vec2(t0.x, t3.y), 0.0) * w0.x * w3.y;
		c += textureLod(clouds_tex, vec2(t12.x, t3.y), 0.0) * w12.x * w3.y;
		c += textureLod(clouds_tex, vec2(t3.x, t3.y), 0.0) * w3.x * w3.y;
		ivec2 i0 = clamp(ivec2(b - 0.5), ivec2(0), params.sizes.xy - 1);
		ivec2 i1 = clamp(i0 + 1, ivec2(0), params.sizes.xy - 1);
		vec4 a00 = texelFetch(clouds_tex, i0, 0);
		vec4 a10 = texelFetch(clouds_tex, ivec2(i1.x, i0.y), 0);
		vec4 a01 = texelFetch(clouds_tex, ivec2(i0.x, i1.y), 0);
		vec4 a11 = texelFetch(clouds_tex, i1, 0);
		c = clamp(c, min(min(a00, a10), min(a01, a11)), max(max(a00, a10), max(a01, a11)));
	} else {
		c = textureLod(clouds_tex, uv, 0.0);
	}
	r_clouds = c;
	if (params.flash_color.w > 0.0 && c.a < 1.0) {
		// A lightning flash inside the clouds (decision 0131): the clouds glow by how near the view ray passes to it,
		// as much as they are opaque. Here, at full resolution, every frame: the traces' accumulation over frames would
		// smear a flash of a few frames.
		vec4 wp = params.inv_view_projection * vec4(uv * 2.0 - 1.0, 0.5, 1.0);
		vec3 dir = normalize(wp.xyz / wp.w);
		vec3 to_flash = params.flash.xyz;
		float t = dot(to_flash, dir);
		if (t > 0.0) {
			float miss = length(to_flash - dir * t) / params.flash.w;
			r_flash = params.flash_color.rgb * (exp(-miss * miss * 1.5) + 0.25 * exp(-miss)) * (1.0 - c.a);
			r_has_flash = true;
		}
	}
	return true;
}
