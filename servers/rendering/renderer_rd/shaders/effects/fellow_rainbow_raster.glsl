#[vertex]

#version 450

#VERSION_DEFINES

// FellowEngine rainbows on the Mobile renderer (milestone 376): fellow_rainbow.glsl's bows drawn into the colour
// attachment and added by the blend (the Mobile renderer's colour buffer is not a storage image).

void main() {
	vec2 base_arr[3] = vec2[](vec2(-1.0, -1.0), vec2(-1.0, 3.0), vec2(3.0, -1.0));
	gl_Position = vec4(base_arr[gl_VertexIndex], 0.0, 1.0);
}

#[fragment]

#version 450

#VERSION_DEFINES

#include "fellow_rainbow_inc.glsl"

layout(push_constant, std430) uniform Push {
	float inv_luminance_multiplier; // the Mobile renderer's colour buffer holds the light divided by its multiplier
	float pad0;
	float pad1;
	float pad2;
}
push;

layout(location = 0) out vec4 frag_color;

void main() {
	vec3 add;
	if (!fellow_rainbow_at(ivec2(gl_FragCoord.xy), add)) {
		discard;
	}
	frag_color = vec4(add * push.inv_luminance_multiplier, 0.0);
}
