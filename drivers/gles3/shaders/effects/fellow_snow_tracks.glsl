/* clang-format off */
#[modes]

mode_default =

#[specializations]

#[vertex]

layout(location = 0) in vec2 vertex_attrib;

/* clang-format on */

void main() {
	gl_Position = vec4(vertex_attrib, 0.0, 1.0);
}

/* clang-format off */
#[fragment]

/* clang-format on */

// FellowEngine's snow tracks on the Compatibility renderer (milestone 394, decision 0551):
// modules/fellow_fluid/fellow_snow_tracks.glsl's compute kernel as a full-screen pass over the texture, from the texture
// as it was into the other one. How deep the snow is pressed down (m; negative: a rim pushed up beside a track), anchored
// to the world and wrapping: texel t holds the cell of the window around `origin` whose index mod size is t. A texel that
// held another cell (the window moved) starts again as fresh snow; the falling snow fills the tracks back by `refill`
// and settles the rims; the stamps press capsules in, a tracker's only where it touches the scene's top.

// The texture as it was, and the shelter heightfield (a depth texture: read through a nearest sampler object and
// interpolated here). The window's centre and the one the texels held (cells), the texels a side, a cell (m), the
// refill (m), the stamps (two each: x0, z0, x1, z1 (m); radius, depth, the tracker's height, its contact height, below
// zero: always), and the heightfield's centre x, z, 1 / its side x, z, its centre's height and half height. (The builder
// reads the lines below: no comments on them.)
uniform highp sampler2D source; // texunit:0
uniform highp sampler2D occlusion; // texunit:1
uniform highp ivec2 origin;
uniform highp ivec2 prev_origin;
uniform highp int size;
uniform highp float cell;
uniform highp float refill;
uniform highp int stamp_count;
uniform highp vec4 stamps[128];
uniform highp vec2 occ_origin;
uniform highp vec2 occ_inv;
uniform highp vec2 occ_height;
uniform highp float occ_enabled;

layout(location = 0) out highp vec4 frag_color;

ivec2 cell_of(ivec2 p_texel, ivec2 p_origin) {
	ivec2 lo = p_origin - ivec2(size / 2);
	return lo + ((p_texel - lo) & ivec2(size - 1));
}

float occlusion_at(vec2 p_uv) {
	ivec2 dim = textureSize(occlusion, 0);
	vec2 p = p_uv * vec2(dim) - 0.5;
	vec2 fl = floor(p);
	vec2 f = p - fl;
	ivec2 i = ivec2(fl);
	ivec2 hi = dim - 1;
	float a = texelFetch(occlusion, clamp(i, ivec2(0), hi), 0).r;
	float b = texelFetch(occlusion, clamp(i + ivec2(1, 0), ivec2(0), hi), 0).r;
	float c = texelFetch(occlusion, clamp(i + ivec2(0, 1), ivec2(0), hi), 0).r;
	float d = texelFetch(occlusion, clamp(i + ivec2(1, 1), ivec2(0), hi), 0).r;
	return mix(mix(a, b, f.x), mix(c, d, f.x), f.y);
}

// The scene's top as the snow sees it (decision 0128): the heightfield eroded by 35 cm, the lowest of five points.
float scene_top(vec2 p_xz) {
	vec2 uv = (p_xz - occ_origin) * occ_inv + 0.5;
	if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) {
		return -1e6;
	}
	vec2 r = 0.35 * occ_inv;
	float h = occlusion_at(uv);
	h = min(h, occlusion_at(uv + vec2(r.x, 0.0)));
	h = min(h, occlusion_at(uv - vec2(r.x, 0.0)));
	h = min(h, occlusion_at(uv + vec2(0.0, r.y)));
	h = min(h, occlusion_at(uv - vec2(0.0, r.y)));
	return occ_height.x + (h * 2.0 - 1.0) * occ_height.y;
}

void main() {
	ivec2 t = ivec2(gl_FragCoord.xy);
	ivec2 c = cell_of(t, origin);
	float h = texelFetch(source, t, 0).r;
	if (c != cell_of(t, prev_origin)) {
		h = 0.0; // a cell new to the window: fresh snow
	}
	// Falling snow fills the tracks back and settles the rims.
	h = h > 0.0 ? max(0.0, h - refill) : min(0.0, h + refill * 0.5);

	vec2 p = (vec2(c) + 0.5) * cell;
	for (int i = 0; i < stamp_count; i++) {
		vec4 segment = stamps[i * 2];
		vec4 shape = stamps[i * 2 + 1];
		vec2 a = segment.xy;
		vec2 ab = segment.zw - a;
		float r = shape.x;
		// Cheap rejection: beyond the capsule's rim.
		float len2 = dot(ab, ab);
		float u = len2 > 1e-8 ? clamp(dot(p - a, ab) / len2, 0.0, 1.0) : 0.0;
		float x = length(p - (a + ab * u)) / r;
		if (x >= 1.5) {
			continue;
		}
		if (shape.w >= 0.0 && occ_enabled > 0.5) {
			// A tracker presses only where it touches the scene's top.
			float top = scene_top(a + ab * u);
			if (abs(shape.z - top) > shape.w) {
				continue;
			}
		}
		float d = shape.y;
		if (x < 1.0) {
			// Pressed in, its walls sloping over the outer half.
			h = max(h, d * smoothstep(1.0, 0.45, x));
		} else if (h <= 0.0) {
			// The rim: the snow pushed aside, a quarter of the depth.
			h = min(h, -0.25 * d * sin((x - 1.0) * (3.14159265 / 0.5)));
		}
	}
	frag_color = vec4(h, 0.0, 0.0, 0.0);
}
