#[vertex]

#version 450

#VERSION_DEFINES

// FellowEngine volumetric clouds on the Mobile renderer (milestone 378): fellow_clouds.glsl's composite drawn into the
// colour attachment and blended (the Mobile renderer's colour buffer is not a storage image): the colour times the
// clouds' transmittance, plus their light and a flash's glow.

void main() {
	vec2 base_arr[3] = vec2[](vec2(-1.0, -1.0), vec2(-1.0, 3.0), vec2(3.0, -1.0));
	gl_Position = vec4(base_arr[gl_VertexIndex], 0.0, 1.0);
}

#[fragment]

#version 450

#VERSION_DEFINES

#include "fellow_clouds_params_inc.glsl"
#include "fellow_clouds_composite_inc.glsl"

layout(push_constant, std430) uniform Push {
	float inv_luminance_multiplier; // the Mobile renderer's colour buffer holds the light divided by its multiplier
	float pad0;
	float pad1;
	float pad2;
}
push;

layout(location = 0) out vec4 frag_color;

void main() {
	vec4 c;
	vec3 flash;
	bool has_flash;
	if (!fellow_clouds_over(ivec2(gl_FragCoord.xy), c, flash, has_flash)) {
		discard;
	}
	frag_color = vec4((c.rgb + flash) * push.inv_luminance_multiplier, c.a);
}
