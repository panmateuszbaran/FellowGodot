#[vertex]

#version 450

#VERSION_DEFINES

// FellowEngine gas volumes on the Mobile renderer (milestone 375): fellow_gas_render.glsl's MODE_COMPOSITE drawn into
// the colour buffer instead of written to it — the Mobile renderer's colour buffer is an attachment, not a storage
// image. A full-screen triangle over the traced rectangle; the blend does colour * transmittance + light.

void main() {
	vec2 base_arr[3] = vec2[](vec2(-1.0, -1.0), vec2(-1.0, 3.0), vec2(3.0, -1.0));
	gl_Position = vec4(base_arr[gl_VertexIndex], 0.0, 1.0);
}

#[fragment]

#version 450

#VERSION_DEFINES

// The head of fellow_gas_render.glsl's Params (the volumes after it are not read here).
layout(set = 0, binding = 0, std140) uniform Params {
	mat4 inv_view_projection; // NDC (x, y, depth * 2 - 1) to world
	vec4 camera_position; // world; w: exposure normalization
	vec4 sun_direction;
	vec4 sun_illuminance;
	vec4 ambient_color;
	vec4 sky_params;
	vec4 radiance_border;
	mat4 sky_xform;
	mat4 view;
	ivec4 sizes; // trace w, h; full w, h
	ivec4 rect; // the screen rectangle covered (full resolution): x, y, w, h
}
params;

layout(set = 0, binding = 1) uniform sampler2D trace_tex; // nearest
layout(set = 0, binding = 2) uniform sampler2D trace_depth; // nearest
layout(set = 0, binding = 4) uniform sampler2D depth_buffer;

layout(push_constant, std430) uniform Push {
	float inv_luminance_multiplier; // the Mobile renderer's colour buffer holds the light divided by its multiplier
	float pad0;
	float pad1;
	float pad2;
}
push;

layout(location = 0) out vec4 frag_color;

void main() {
	ivec2 pos = ivec2(gl_FragCoord.xy);
	float depth = texelFetch(depth_buffer, pos, 0).r;
	float dist = 1e9;
	if (depth != 0.0) {
		vec2 uv = (vec2(pos) + 0.5) / vec2(params.sizes.zw);
		vec4 wp = params.inv_view_projection * vec4(uv * 2.0 - 1.0, depth * 2.0 - 1.0, 1.0);
		dist = length(wp.xyz / wp.w - params.camera_position.xyz);
	}
	// The four nearest half-resolution samples (within the traced rectangle), weighted bilinearly and by depth (as the
	// compute composite).
	vec2 h = (vec2(pos) + 0.5) * 0.5 - 0.5;
	ivec2 b0 = ivec2(floor(h));
	vec2 f = h - vec2(b0);
	ivec2 lo = params.rect.xy / 2;
	ivec2 hi = min((params.rect.xy + params.rect.zw + 1) / 2, params.sizes.xy) - 1;
	vec4 sum = vec4(0.0);
	float wsum = 0.0;
	vec4 best = vec4(0.0, 0.0, 0.0, 1.0);
	float best_dz = 1e30;
	float tolerance = 0.05 * min(dist, 1e6) + 0.05;
	for (int k = 0; k < 4; k++) {
		ivec2 o = ivec2(k & 1, k >> 1);
		ivec2 q = clamp(b0 + o, lo, hi);
		vec4 v = texelFetch(trace_tex, q, 0);
		float qd = texelFetch(trace_depth, q, 0).r;
		float dz = abs(min(qd, 1e6) - min(dist, 1e6));
		float wb = (o.x == 1 ? f.x : 1.0 - f.x) * (o.y == 1 ? f.y : 1.0 - f.y);
		float w = wb * exp(-dz / tolerance);
		sum += v * w;
		wsum += w;
		if (dz < best_dz) {
			best_dz = dz;
			best = v;
		}
	}
	vec4 g = wsum > 1e-4 ? sum / wsum : best;
	if (g.a > 0.9999 && dot(g.rgb, vec3(1.0)) <= 0.0) {
		discard;
	}
	// Blended: the colour buffer's colour times g.a, plus the light (its alpha kept).
	frag_color = vec4(g.rgb * push.inv_luminance_multiplier, g.a);
}
