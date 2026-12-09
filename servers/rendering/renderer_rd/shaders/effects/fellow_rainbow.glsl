#[compute]

#version 450

#VERSION_DEFINES

// FellowEngine rainbows (decision 0134): the bows' colour by angle from the point opposite the sun (a table), added to
// the colour buffer where rain stands between the camera and what it sees (the sky: all of it; a surface: by its
// distance), in the sunlight the rain gets (the clouds' shadow at the camera).

layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;

#include "fellow_rainbow_inc.glsl"

layout(rgba16f, set = 1, binding = 0) uniform restrict image2D color_image;

void main() {
	ivec2 pos = ivec2(gl_GlobalInvocationID.xy);
	if (any(greaterThanEqual(pos, params.size.xy))) {
		return;
	}
	vec3 add;
	if (!fellow_rainbow_at(pos, add)) {
		return;
	}
	vec4 c = imageLoad(color_image, pos);
	c.rgb += add;
	imageStore(color_image, pos, c);
}
