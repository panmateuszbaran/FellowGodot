#[vertex]

#version 450

#VERSION_DEFINES

// FellowEngine strands (docs/decisions/0420-strands-depth.md): the strands' nearest depth written into the depth
// buffer where they cover enough of the pixel, after FellowStrands has composited them.
void main() {
	vec2 base_arr[3] = vec2[](vec2(-1.0, -1.0), vec2(-1.0, 3.0), vec2(3.0, -1.0));
	gl_Position = vec4(base_arr[gl_VertexIndex], 0.0, 1.0);
}

#[fragment]

#version 450

#VERSION_DEFINES

#define ACCUM_STRIDE 8u // fellow_strands.glsl's
#define TAU_SCALE 65536.0

layout(set = 0, binding = 0, std430) restrict readonly buffer Accum {
	uint data[];
}
accum;

layout(push_constant, std430) uniform Params {
	ivec4 rect; // the strands' screen rectangle (x, y, w, h): the accumulation's
	vec4 projection; // the depth buffer's projection: P[2][2], P[3][2], P[2][3], P[3][3]
	float min_optical_depth; // -log(1 - the coverage from which the strands write their depth)
	float pad0;
	float pad1;
	float pad2;
}
params;

void main() {
	ivec2 q = ivec2(gl_FragCoord.xy) - params.rect.xy;
	if (any(lessThan(q, ivec2(0))) || any(greaterThanEqual(q, params.rect.zw))) {
		discard;
	}
	uint i = (uint(q.y) * uint(params.rect.z) + uint(q.x)) * ACCUM_STRIDE;
	float view_depth = uintBitsToFloat(accum.data[i]);
	if (float(accum.data[i + 1u]) / TAU_SCALE < params.min_optical_depth || view_depth > 1e37) {
		discard;
	}
	// The nearest strand's view depth through the projection (z = -view depth): the depth buffer's value.
	float z = -view_depth;
	float clip_z = params.projection.x * z + params.projection.y;
	float clip_w = params.projection.z * z + params.projection.w;
	gl_FragDepth = clamp((clip_z / clip_w) * 0.5 + 0.5, 0.0, 1.0);
}
