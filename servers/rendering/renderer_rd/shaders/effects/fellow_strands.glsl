#[compute]

#version 450

#VERSION_DEFINES

#ifdef MODE_POINTS
#extension GL_EXT_samplerless_texture_functions : enable // the virtual shadow map's pool read by texel
#endif

// FellowEngine strands (docs/decisions/0418-strand-rasterizer.md): FellowHair3D's strands drawn by a compute rasterizer
// with their coverage, instead of camera-facing ribbons whose coverage is dithered.
//
// MODE_CLEAR      per pixel of the strands' screen rectangle: the accumulation cleared;
// MODE_POINTS     per point of every strand of a set (milestone 288: once, not at both ends of two segments): its place on
//                 the screen, its light — as the ribbons' material lights it (Kajiya-Kay's diffuse, two shifted
//                 highlights, light through it from behind, the hair's own deep opacity, the lights' shadow maps), the
//                 environment's ambient light and sky, fogged — and its motion;
// MODE_DEPTH      per segment (its two points): the nearest strand's view depth at each pixel it covers in front of the
//                 depth buffer;
// MODE_ACCUM      per segment: at each pixel its coverage (the strand's width × its length in the pixel, box-filtered over
//                 at least 1.2 pixels across) added as optical depth, and its light (its points' interpolated) weighted
//                 by the coverage and by how near it is to the nearest strand (the front strands' light dominates, as
//                 front-to-back compositing would give);
// MODE_COMPOSITE  per pixel: the strands' average light over the colour buffer by 1 - exp(-optical depth).
//
// Milestone 288, the tiled path (rendering/fellow/strands/tiled): the segments binned into the rectangle's 16 x 16 pixel
// tiles (MODE_BIN_CLEAR, MODE_BIN_COUNT, MODE_BIN_SCAN: each tile's first entry, MODE_BIN_SCATTER), then MODE_TILE: a
// workgroup a tile rasterizes its segments twice — the nearest depth, then the coverage and the light — into shared
// memory, as MODE_DEPTH and MODE_ACCUM do into the accumulation, and writes the tile's pixels out once (the same integer
// sums: the same picture, without the global atomics' traffic). Milestone 289: a tile with more than TILE_CHUNK entries
// is left (cleared) by MODE_TILE to MODE_TILE_DENSE_DEPTH and MODE_TILE_DENSE_ACCUM, a workgroup each TILE_CHUNK of its
// entries, their shared results merged into the accumulation with atomics (dispatched indirectly: the chunks counted
// by MODE_BIN_SCAN).

#if defined(MODE_CLEAR) || defined(MODE_COMPOSITE)
layout(local_size_x = 8, local_size_y = 8, local_size_z = 1) in;
#elif defined(MODE_TILE) || defined(MODE_TILE_DENSE_DEPTH) || defined(MODE_TILE_DENSE_ACCUM)
layout(local_size_x = 16, local_size_y = 16, local_size_z = 1) in;
#elif defined(MODE_BIN_SCAN)
layout(local_size_x = 256, local_size_y = 1, local_size_z = 1) in;
#else
layout(local_size_x = 64, local_size_y = 1, local_size_z = 1) in;
#endif

#if defined(MODE_TILE) || defined(MODE_TILE_DENSE_DEPTH) || defined(MODE_TILE_DENSE_ACCUM)
#define MODE_TILE_ANY
#endif
#if defined(MODE_BIN_CLEAR) || defined(MODE_BIN_COUNT) || defined(MODE_BIN_SCAN) || defined(MODE_BIN_SCATTER) || defined(MODE_TILE_ANY)
#define MODE_BINNED
#endif

#ifdef MODE_POINTS
#include "../light_data_inc.glsl"
#include "../oct_inc.glsl"

#ifndef M_PI
#define M_PI 3.14159265359
#endif
#include "../fellow_hair_fibre_inc.glsl"
#endif

#define ACCUM_STRIDE 8u // per pixel: nearest view depth (float bits), optical depth, weight, r, g, b, motion x, y (fixed point)
#define TAU_SCALE 65536.0
#define LIGHT_SCALE 4096.0
#define LIGHT_PRECISION 16.0 // the light's sums: light × weight × this
#define MOTION_SCALE 512.0 // the motion's sums (signed): motion × weight × this
#define MOTION_ALPHA 0.3 // the strands' motion written where they cover this much of a pixel about it
#define FRONT_THICKNESS 0.02 // m: a strand this far behind the nearest one at a pixel weighs 1/e as much
#define MAX_COLUMNS 512
#define MAX_ROWS 12
#define MIN_SPREAD 1.2 // pixels: a thin strand's coverage box-filtered across at least this
#define POSITIONAL_SPOT 0x40000000

layout(set = 0, binding = 0, std140) uniform Frame {
	mat4 view_projection; // world relative to the camera -> clip (the jittered projection the depth buffer has)
	mat4 view; // world relative to the camera -> view
	mat4 motion_current; // world relative to the camera -> clip, without the jitter (the motion vectors')
	mat4 motion_previous; // the same for the last frame's camera (still relative to this frame's)
	mat4 sky_xform; // world -> the sky's orientation (3 x 3)
	vec4 camera_position; // world; w: the projection's scale (pixels per unit of x / w at depth 1: size.y * P[1][1] / 2)
	ivec4 lights; // x: the directional lights (the scene shader's); y: 1 the positional lights' shadow atlas; z: 1 SDFGI's
	// probes for the ambient light (decision 0424)
	vec4 ambient_color; // the environment's ambient light; a: the sky's contribution
	vec4 sky_params; // x 1: ambient light, y 1: from the sky's radiance, z the radiance's factor, w its level
	vec4 radiance_border; // x border, y 1 - 2 border
	ivec4 sizes; // the colour buffer's w, h; the rectangle's x, y
	ivec4 rect; // the rectangle's w, h; z the frame; w flags: 1 the directional shadow maps, 2 the virtual shadow map's
	// pages, 4 the motion vectors
	// The environment's fog (decision 0421), as the scene shader's fog_process() and volumetric_fog_process() have it.
	vec4 fog_color; // rgb: its light's colour × energy (linear); a: density
	vec4 fog_height; // x height, y height density, z sun scatter, w aerial perspective
	vec4 fog_depth; // x begin, y end, z curve; w: 0 no fog, 1 exponential, 2 depth fog
	vec4 volumetric_fog; // x: 1 on, y: 1 / its length, z: its detail spread's inverse
	vec4 fog_range; // x z_near, y z_far
}
frame;

layout(set = 0, binding = 1, std430) restrict buffer Accum {
	uint data[];
}
accum;

#if defined(MODE_POINTS) || defined(MODE_DEPTH) || defined(MODE_ACCUM) || defined(MODE_BINNED)
// Milestone 288: the frame's strand points (a set's from push.offset): their place on the screen (pixels, the depth
// buffer's value, the view depth; w <= 0 behind the camera), and their light (rgb, half floats), the grass's fade with
// the camera distance, their motion (half floats).
struct StrandPoint {
	vec4 screen;
	uvec4 data; // x packHalf2x16(r, g), y packHalf2x16(b, fade: the tip's and the grass's range's), z packHalf2x16(motion),
	// w the strand's width there (m, float bits; fewer strands drawn wider)
};
layout(set = 0, binding = 19, std430) restrict buffer Points {
	StrandPoint data[];
}
points;
layout(push_constant, std430) uniform Push {
	uint offset; // the set's first point
	uint capacity; // the tiles' entries' (the tiled path)
	uint pad1; // the dense tiles' chunks' room (milestone 289)
	uint pad2; // a dense tile's chunk (milestone 289)
}
push;
#endif

#if defined(MODE_DEPTH) || defined(MODE_ACCUM) || defined(MODE_TILE_ANY)
layout(set = 0, binding = 2) uniform sampler2D depth_buffer;
#endif

#ifdef MODE_BINNED
#define TILE_SIZE 16
#define TILE_CHUNK push.pad2 // milestone 289: a tile's entries one workgroup takes at most (rendering/fellow/strands/tile_chunk)
// The tiles: their entries' counts, their fill (scatter), their first entries' indices, a dense tile's first chunk (four
// arrays of the rectangle's tiles, row by row); the entries: segments, by their first point's index; the chunks: the
// indirect dispatch's three words, then each chunk's tile.
layout(set = 0, binding = 20, std430) restrict buffer Tiles {
	uint data[];
}
tiles;
layout(set = 0, binding = 21, std430) restrict buffer TileList {
	uint data[];
}
tile_list;
layout(set = 0, binding = 22, std430) restrict buffer TileChunks {
	uint data[];
}
tile_chunks;

ivec2 tile_grid() {
	return (frame.rect.xy + TILE_SIZE - 1) / TILE_SIZE;
}
#endif

#ifdef MODE_COMPOSITE
layout(rgba16f, set = 0, binding = 3) uniform restrict image2D color_buffer;
layout(rg16f, set = 0, binding = 9) uniform restrict writeonly image2D velocity_buffer; // the motion vectors (TAA, FSR)
#endif

#ifdef MODE_POINTS
#if defined(FELLOW_RADIANCE_ARRAY)
layout(set = 0, binding = 4) uniform sampler2DArray radiance_octmap;
#else
layout(set = 0, binding = 4) uniform sampler2D radiance_octmap;
#endif
layout(set = 0, binding = 5, std140) uniform DirectionalLights {
	DirectionalLightData data[MAX_DIRECTIONAL_LIGHT_DATA_STRUCTS];
}
directional_lights;
layout(set = 0, binding = 6) uniform sampler2D directional_shadow_atlas;
#define FELLOW_VSM_SET 0
#define FELLOW_VSM_POOL_BINDING 7
#define FELLOW_VSM_BUFFER_BINDING 8
#include "../fellow_vsm_volume_inc.glsl"
// The scene shader's omni and spot lights (decision 0419), and their shadow atlas.
layout(set = 0, binding = 10, std430) restrict readonly buffer OmniLights {
	LightData data[];
}
omni_lights;
layout(set = 0, binding = 11, std430) restrict readonly buffer SpotLights {
	LightData data[];
}
spot_lights;
layout(set = 0, binding = 12) uniform sampler2D positional_shadow_atlas;
layout(set = 0, binding = 13) uniform sampler3D volumetric_fog_texture; // decision 0421

// SDFGI (decision 0424): its probes give the strands' ambient light, as the scene shader's forward GI gives a transparent
// surface's (scene_forward_gi_inc.glsl's sdfgi_process(), its diffuse part).
#define SDFGI_MAX_CASCADES 8
struct SDFVoxelGICascadeData {
	vec3 position;
	float to_probe;
	ivec3 probe_world_offset;
	float to_cell;
	vec3 pad;
	float exposure_normalization;
};
layout(set = 0, binding = 16, std140) uniform SDFGI {
	vec3 grid_size;
	uint max_cascades;
	bool use_occlusion;
	int probe_axis_size;
	float probe_to_uvw;
	float normal_bias;
	vec3 lightprobe_tex_pixel_size;
	float energy;
	vec3 lightprobe_uv_offset;
	float y_mult;
	vec3 occlusion_clamp;
	uint pad3;
	vec3 occlusion_renormalize;
	uint pad4;
	vec3 cascade_probe_size;
	uint pad5;
	SDFVoxelGICascadeData cascades[SDFGI_MAX_CASCADES];
}
sdfgi;
layout(set = 0, binding = 17) uniform sampler2DArray sdfgi_lightprobe_texture;
layout(set = 0, binding = 18) uniform sampler3D sdfgi_occlusion_cascades;
#endif

#if defined(MODE_POINTS) || defined(MODE_DEPTH) || defined(MODE_ACCUM) || defined(MODE_BIN_COUNT) || defined(MODE_BIN_SCATTER)
// FellowEngine's wind (FellowWind3D, decision 0125) as the scene shader has it (decision 0423): the head of its weather
// block, and its gusts.
layout(set = 0, binding = 14, std140) uniform FellowWeatherBlock {
	vec4 params;
	vec4 occlusion;
	vec4 occlusion2;
	vec4 ripples;
	vec4 wind; // direction x, direction z, speed (m/s), gustiness
	vec4 wind2; // the gusts' offset along the wind (m), 1 / gust size, flutter, enabled
	vec4 wind_prev;
	vec4 wind2_prev;
	vec4 wind_time; // this frame's and the last frame's time of the wind (s)
	// (the rest of the scene shader's FellowWeatherData, not read here)
	vec4 snow;
	vec4 tracks;
	vec4 cloud_shadow;
	vec4 cloud_shadow2;
	vec4 cloud_shadow3;
	vec4 frost;
	vec4 slant;
	vec4 weathering;
	vec4 weathering2;
	vec4 weathering3;
	vec4 weathering4;
	vec4 weathering_occ;
	vec4 weathering_occ2;
	vec4 weathering_centers[8];
	// Decision 0515: the plants' pushers (FellowFoliagePusher3D), as the scene shader has them: x this frame's count, y
	// the previous frame's; what they reach together, this frame's and the last; three vec4 a pusher (its centre and
	// radius, its trail's end and strength, the circle it reaches), the previous frame's from 24.
	vec4 pushers_info;
	vec4 pushers_bounds;
	vec4 pushers_bounds_prev;
	vec4 trample; // decision 0520: on, the clock (s, modulo 4096), the recovery (s), 1 / the cell
	vec4 pushers[48];
}
fellow_weather;
// Decision 0520: the trampled plants (as the scene shader's binding 66).
layout(set = 0, binding = 23) uniform sampler2D fellow_trample;
layout(set = 0, binding = 15) uniform sampler2D fellow_wind_gusts;

// One FellowHair3D's strands, or one FellowTerrain3D foliage cell's grass (decision 0422).
layout(set = 1, binding = 0) uniform sampler2D guides; // the guides' points: rows [half × guides + guide], texelFetch
layout(set = 1, binding = 1, std430) restrict readonly buffer Strands {
	// Hair: two a strand: (first guide, second, third, second's weight), (third's weight, seed, length share, -).
	// Grass: two a tuft: (its root, world; its scale), (its up, world; its seed).
	vec4 data[];
}
strands;
layout(set = 1, binding = 2, std140) uniform Set {
	ivec4 info; // guides, points a guide, this frame's first row, strands drawn
	ivec4 info2; // segments a strand, flags (1 self-shadow from an omni or spot light, 2 the guides' colours: decision
	// 0613, 4 lit as fibres: decision 0614, with grass_shape.xy their roughness and tilt and grass_wind.xyz the scalp's
	// centre), the last frame's first row, the
	// positional lights near the hair (decision 0419)
	vec4 widths; // root width (m), tip width (m), width scale (fewer strands drawn wider), frizz's waves a strand (decision 0482)
	vec4 root_color; // linear; a: colour variation
	vec4 tip_color; // linear; a: root occlusion
	vec4 spec; // shift, strength, sharpness, transmission
	vec4 shade; // layer occlusion, self-shadow, clump, frizz (m; decision 0482)
	vec4 self_shadow_dir; // world, towards the light the hair's deep opacity was made for
	ivec4 lights_a; // the positional lights near the hair: their indices, POSITIONAL_SPOT for a spot light's
	ivec4 lights_b;
	ivec4 grass; // decision 0422: x 1 a grass set (blades made from its tufts), y blades a tuft
	vec4 grass_shape; // x the blades' height (m at scale 1), y a tuft's radius (m at scale 1), z their lean (0-1), w their
	// bend in the wind (decision 0423: the scene shader's WIND_BEND)
	vec4 grass_wind; // -
	vec4 grass_range; // x the camera distance the blades end at (m), y the band they fade over (m), z the time, w the
	// last frame's
}
set_params;

vec3 guide_fetch(int g, int row_base, int i) {
	return texelFetch(guides, ivec2(clamp(i, 0, set_params.info.y - 1), row_base + g), 0).xyz;
}

// Catmull-Rom along a guide at u (0 root, 1 tip), as FellowHair3D's ribbons have it; its derivative in d.
vec3 guide_at(int g, int row_base, float u, out vec3 d) {
	int points = set_params.info.y;
	float f = clamp(u, 0.0, 1.0) * float(points - 1);
	int i = min(int(floor(f)), points - 2);
	float s = f - float(i);
	vec3 p1 = guide_fetch(g, row_base, i);
	vec3 p2 = guide_fetch(g, row_base, i + 1);
	vec3 p0 = i > 0 ? guide_fetch(g, row_base, i - 1) : 2.0 * p1 - p2;
	vec3 p3 = i + 2 < points ? guide_fetch(g, row_base, i + 2) : 2.0 * p2 - p1;
	vec3 b = p2 - p0;
	vec3 c = 2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3;
	vec3 e = -p0 + 3.0 * p1 - 3.0 * p2 + p3;
	d = 0.5 * (b + 2.0 * c * s + 3.0 * e * s * s);
	return p1 + 0.5 * (b * s + c * s * s + e * s * s * s);
}

float guide_light(int g, int row_base, float u) {
	int points = set_params.info.y;
	float f = clamp(u, 0.0, 1.0) * float(points - 1);
	int i = min(int(floor(f)), points - 2);
	float a = texelFetch(guides, ivec2(i, row_base + g), 0).w;
	float b = texelFetch(guides, ivec2(i + 1, row_base + g), 0).w;
	return mix(a, b, f - float(i));
}

struct StrandRef {
	int g0, g1, g2;
	float w0, w1, w2;
	float seed;
	float share;
	// A grass blade's (decision 0422).
	bool grass;
	vec3 root;
	vec3 up;
	vec3 lean;
	float height;
	float phase;
	vec3 tuft; // its tuft's root (the wind's gust and phase: a tuft sways together)
};

uint strand_hash(uint x) {
	x ^= x >> 16;
	x *= 0x7feb352du;
	x ^= x >> 15;
	x *= 0x846ca68bu;
	x ^= x >> 16;
	return x;
}

float strand_rand(inout uint state) {
	state = strand_hash(state + 0x9e3779b9u);
	return float(state >> 8) * (1.0 / 16777216.0);
}

StrandRef strand_ref(int s) {
	StrandRef r;
	r.grass = set_params.grass.x != 0;
	if (r.grass) {
		// The blade's tuft, and the blade made from the tuft's seed: its root in a disc about the tuft's (the plane
		// across its up), its height, its lean, the phase of its sway.
		int blades = max(set_params.grass.y, 1);
		int tuft = s / blades;
		int blade = s - tuft * blades;
		vec4 a = strands.data[tuft * 2];
		vec4 b = strands.data[tuft * 2 + 1];
		uint state = strand_hash(floatBitsToUint(b.w) ^ uint(blade * 7919 + 1));
		vec3 up = normalize(b.xyz);
		vec3 side = normalize(cross(up, abs(up.x) < 0.9 ? vec3(1.0, 0.0, 0.0) : vec3(0.0, 0.0, 1.0)));
		vec3 side2 = cross(up, side);
		float angle = strand_rand(state) * 6.2831853;
		float radius = sqrt(strand_rand(state)) * set_params.grass_shape.y * a.w;
		r.root = a.xyz + (side * cos(angle) + side2 * sin(angle)) * radius;
		r.up = up;
		r.height = set_params.grass_shape.x * a.w * mix(0.55, 1.0, strand_rand(state));
		float lean_angle = strand_rand(state) * 6.2831853;
		// (leaning out of the tuft more than into it)
		vec3 lean_dir = normalize(side * cos(lean_angle) + side2 * sin(lean_angle) + (side * cos(angle) + side2 * sin(angle)) * 0.8);
		r.lean = lean_dir * set_params.grass_shape.z * mix(0.25, 1.0, strand_rand(state));
		r.phase = strand_rand(state) * 0.8; // (about the tuft's)
		r.tuft = a.xyz;
		r.seed = strand_rand(state) * 100.0;
		r.share = 1.0;
		r.g0 = r.g1 = r.g2 = 0;
		r.w0 = 1.0;
		r.w1 = r.w2 = 0.0;
		return r;
	}
	vec4 a = strands.data[s * 2];
	vec4 b = strands.data[s * 2 + 1];
	r.g0 = int(a.x + 0.5);
	r.g1 = int(a.y + 0.5);
	r.g2 = int(a.z + 0.5);
	r.w1 = a.w;
	r.w2 = b.x;
	r.w0 = 1.0 - r.w1 - r.w2;
	r.seed = b.y;
	r.share = b.z;
	r.root = vec3(0.0);
	r.up = vec3(0.0, 1.0, 0.0);
	r.lean = vec3(0.0);
	r.height = 0.0;
	r.phase = 0.0;
	r.tuft = vec3(0.0);
	return r;
}

float fellow_wind_hash(vec2 p_p) {
	vec3 p3 = fract(vec3(p_p.xyx) * 0.1031);
	p3 += dot(p3, p3.yzx + 33.33);
	return fract((p3.x + p3.y) * p3.z);
}

// Decision 0423: a blade's tip displaced by FellowEngine's wind as the scene shader's fellow_wind_offset() displaces the
// top of a plant (the tuft its plant: its gust and phase; the blade its height): bent with the force (the speed's
// square), softly limited, swaying about that at a frequency of its size, a little across. Horizontal, world.
vec3 grass_wind_top(StrandRef r, bool p_previous) {
	vec4 w0 = p_previous ? fellow_weather.wind_prev : fellow_weather.wind;
	vec4 w1 = p_previous ? fellow_weather.wind2_prev : fellow_weather.wind2;
	float time = p_previous ? fellow_weather.wind_time.y : fellow_weather.wind_time.x;
	if (w1.w <= 0.0 || w0.z <= 0.0 || set_params.grass_shape.w <= 0.0) {
		return vec3(0.0);
	}
	const float TWO_PI = 6.2831853;
	vec2 dir = w0.xy;
	vec2 side = vec2(-dir.y, dir.x);
	vec2 guv = vec2((dot(r.tuft.xz, dir) - w1.x) * 0.5, dot(r.tuft.xz, side)) * (w1.y * 0.125);
	float g = textureLod(fellow_wind_gusts, guv, 0.0).r;
	float speed = w0.z * max(0.0, 1.0 + w0.w * clamp((g - 0.5) * 3.0, -1.0, 1.0));
	float force = speed * speed * 0.01;
	float b = set_params.grass_shape.w * force;
	b = 0.75 * b / (0.75 + b);
	float phase = fellow_wind_hash(r.tuft.xz) * TWO_PI + r.phase;
	float height_w = max(r.height, 1e-3);
	float freq = clamp(1.0 / sqrt(height_w), 0.15, 3.0);
	float along = b * (0.75 + 0.25 * sin(TWO_PI * freq * time + phase));
	float across = b * 0.15 * sin(TWO_PI * freq * 1.37 * time + phase * 1.7);
	vec2 top = (dir * along + side * across) * height_w;
	return vec3(top.x, 0.0, top.y);
}

// Decision 0515: a blade pushed aside by FellowFoliagePusher3D spheres, as the scene shader's fellow_push_top() pushes a
// plant (each blade a plant of its own: its root, its height): its tip's horizontal displacement, world.
vec3 grass_push_top(StrandRef r, bool p_previous) {
	int count = int(p_previous ? fellow_weather.pushers_info.y : fellow_weather.pushers_info.x);
	int base = p_previous ? 24 : 0;
	vec2 top = vec2(0.0);
	// (beyond what they reach together, at once)
	vec4 bounds = p_previous ? fellow_weather.pushers_bounds_prev : fellow_weather.pushers_bounds;
	if (any(lessThan(r.root.xz, bounds.xy)) || any(greaterThan(r.root.xz, bounds.zw))) {
		return vec3(0.0);
	}
	float jitter = fellow_wind_hash(r.root.xz * 3.1) * 6.2831853;
	vec2 own = vec2(cos(jitter), sin(jitter));
	for (int i = 0; i < count; i++) {
		vec4 reach = fellow_weather.pushers[base + i * 3 + 2];
		vec2 off = r.root.xz - reach.xy;
		if (dot(off, off) > reach.z) {
			continue;
		}
		vec4 a = fellow_weather.pushers[base + i * 3];
		vec4 b = fellow_weather.pushers[base + i * 3 + 1];
		vec2 seg = a.xz - b.xz;
		float len2 = dot(seg, seg);
		float u = len2 > 1e-8 ? clamp(dot(r.root.xz - b.xz, seg) / len2, 0.0, 1.0) : 1.0;
		vec3 c = mix(b.xyz, a.xyz, u);
		float dy = max(max(r.root.y - c.y, c.y - (r.root.y + r.height)), 0.0);
		float r2 = a.w * a.w - dy * dy;
		vec2 away = r.root.xz - c.xz;
		float d2 = dot(away, away);
		if (r2 <= d2) {
			continue;
		}
		vec2 v = away + own * (0.05 * a.w);
		top += v * inversesqrt(max(dot(v, v), 1e-12)) * ((sqrt(r2) - sqrt(d2)) * b.w * u);
	}
	float l = length(top);
	float most = 0.75 * r.height;
	top = l > most ? top * (most / l) : top;
	return vec3(top.x, 0.0, top.y);
}

// Decision 0520: a trampled blade, as the scene shader's fellow_trample_top(): its tip's displacement, world.
vec3 grass_trample_top(StrandRef r) {
	ivec2 cell = ivec2(floor(r.root.xz * fellow_weather.trample.w));
	vec4 v = texelFetch(fellow_trample, cell & ivec2(255), 0);
	if (v.b != float(((cell.x >> 8) & 255) * 256 + ((cell.y >> 8) & 255))) {
		return vec3(0.0);
	}
	float age = mod(fellow_weather.trample.y - v.a + 4096.0, 4096.0);
	vec2 top = v.rg * ((1.0 - smoothstep(0.0, fellow_weather.trample.z, age)) * 0.7 * r.height);
	return vec3(top.x, 0.0, top.y);
}

// A strand's point at t along it (0 root, 1 tip), world: this frame's or the last one's; its direction there in
// r_tangent.
vec3 strand_at(StrandRef r, float t, bool p_previous, out vec3 r_tangent) {
	if (r.grass) {
		// A blade: up, leaning quadratically, bent and swaying in the wind at its tip (as a plant's stem: the bend's
		// square along it, the stem keeping its length).
		vec3 wind = grass_wind_top(r, p_previous);
		bool pushed = (p_previous ? fellow_weather.pushers_info.y : fellow_weather.pushers_info.x) > 0.0;
		if (pushed || fellow_weather.trample.x > 0.0) {
			// Decision 0515: pushed aside, with the wind's bend within the wind's own reach; 0520: trampled.
			if (pushed) {
				wind += grass_push_top(r, p_previous);
			}
			if (fellow_weather.trample.x > 0.0) {
				wind += grass_trample_top(r);
			}
			float l = length(wind);
			float most = 0.76 * r.height;
			wind = l > most ? wind * (most / l) : wind;
		}
		vec3 bend = r.lean * r.height + wind;
		vec3 tw = r.up * r.height + 2.0 * bend * t;
		r_tangent = normalize(tw);
		vec3 d = bend * (t * t);
		float drop = 0.5 * dot(d, d) / max(t * r.height, 0.01);
		return r.root + r.up * (r.height * t - drop) + d;
	}
	int row_base = p_previous ? set_params.info2.z : set_params.info.z;
	float u = t * r.share;
	vec3 d0;
	vec3 d1;
	vec3 d2;
	// (decision 0482: FellowHair3D's ribbons' clump and frizz, the same expressions)
	float w1 = r.w1 * (1.0 - set_params.shade.z * t);
	float w2 = r.w2 * (1.0 - set_params.shade.z * t);
	float w0 = 1.0 - w1 - w2;
	vec3 p = w0 * guide_at(r.g0, row_base, u, d0) + w1 * guide_at(r.g1, row_base, u, d1) + w2 * guide_at(r.g2, row_base, u, d2);
	vec3 tw = w0 * d0 + w1 * d1 + w2 * d2;
	if (dot(tw, tw) < 1e-14) {
		tw = vec3(0.0, -1.0, 0.0);
	}
	float frizz = set_params.shade.w;
	if (frizz > 0.0) {
		vec3 tn = normalize(tw);
		vec3 ax = normalize(cross(tn, abs(tn.y) < 0.95 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
		vec3 ay = cross(tn, ax);
		float h1 = fract(sin(r.seed * 12.9898) * 43758.5453) * 6.2831853;
		float h2 = fract(sin(r.seed * 78.233) * 43758.5453) * 6.2831853;
		float om = set_params.widths.w * 6.2831853;
		float a1 = h1 + om * t;
		float a2 = h2 + om * 1.31 * t;
		vec3 wave = ax * sin(a1) + ay * cos(a2);
		p += wave * (frizz * t * t);
		tw += (wave * (2.0 * frizz * t) + (ax * cos(a1) * om - ay * sin(a2) * om * 1.31) * (frizz * t * t)) / max(r.share, 1e-3);
	}
	r_tangent = normalize(tw);
	return p;
}

#endif

#if defined(MODE_DEPTH) || defined(MODE_ACCUM) || defined(MODE_TILE_ANY)
float pixel_depth(ivec2 p) {
	return texelFetch(depth_buffer, p, 0).r;
}
#endif

#ifdef MODE_POINTS
// A directional light's shadow map at a point (relative to the camera), as the gas volumes read the sun's
// (fellow_gas_render.glsl), but sharper: the hair's ribbons are in the map (they cast the shadows), and a strand
// 1 / SHADOW_SHARPNESS behind the nearest caster gets 1 / e of the light.
#define SHADOW_SHARPNESS 150.0 // 1 / m
#define SHADOW_OFFSET 0.003 // m towards the light: the strand's own ribbon not shadowing it
float light_shadow(uint li, vec3 p_rel) {
	if ((frame.rect.w & 1) == 0 || directional_lights.data[li].shadow_opacity <= 0.001) {
		return 1.0;
	}
	vec4 v = frame.view * vec4(p_rel, 1.0);
	if ((frame.rect.w & 2) != 0 && fellow_vsm.header.light_index == li) {
		float s = fellow_vsm_volume_shadow(v.xyz, fellow_vsm_cell_size(v.xyz, 1.0), SHADOW_SHARPNESS);
		if (s >= 0.0 || !fellow_vsm_cascades_drawn()) {
			s = s < 0.0 ? 1.0 : mix(s, 1.0, smoothstep(directional_lights.data[li].fade_from, directional_lights.data[li].fade_to, v.z));
			return mix(1.0 - directional_lights.data[li].shadow_opacity, 1.0, s);
		}
	}
	float depth_z = -v.z;
	vec4 pssm;
	float z_range;
	if (depth_z < directional_lights.data[li].shadow_split_offsets.x) {
		pssm = directional_lights.data[li].shadow_matrix1 * v;
		z_range = directional_lights.data[li].shadow_z_range.x;
	} else if (depth_z < directional_lights.data[li].shadow_split_offsets.y) {
		pssm = directional_lights.data[li].shadow_matrix2 * v;
		z_range = directional_lights.data[li].shadow_z_range.y;
	} else if (depth_z < directional_lights.data[li].shadow_split_offsets.z) {
		pssm = directional_lights.data[li].shadow_matrix3 * v;
		z_range = directional_lights.data[li].shadow_z_range.z;
	} else {
		pssm = directional_lights.data[li].shadow_matrix4 * v;
		z_range = directional_lights.data[li].shadow_z_range.w;
	}
	pssm /= pssm.w;
	float depth = textureLod(directional_shadow_atlas, pssm.xy, 0.0).r;
	float shadow = exp(min(0.0, pssm.z - depth) * z_range * SHADOW_SHARPNESS);
	shadow = mix(shadow, 1.0, smoothstep(directional_lights.data[li].fade_from, directional_lights.data[li].fade_to, v.z));
	return mix(1.0 - directional_lights.data[li].shadow_opacity, 1.0, shadow);
}

vec2 sdfgi_octahedron_encode(vec3 n) {
	n /= (abs(n.x) + abs(n.y) + abs(n.z));
	if (n.z < 0.0) {
		vec2 sign_val = vec2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0);
		n.xy = (1.0 - abs(n.yx)) * sign_val;
	}
	return n.xy * 0.5 + 0.5;
}

// A cascade's diffuse light at a point (scene_forward_gi_inc.glsl's sdfgi_process(), without the specular), and the
// blend towards the next cascade (or the environment) at its edge.
vec3 sdfgi_diffuse(uint cascade, vec3 cascade_pos, vec3 cam_pos, vec3 cam_normal, out float blend) {
	cascade_pos += cam_normal * sdfgi.normal_bias;
	vec3 base_pos = floor(cascade_pos);
	ivec3 probe_base_pos = ivec3(base_pos);
	ivec3 tex_pos = ivec3(probe_base_pos.xy, int(cascade));
	tex_pos.x += probe_base_pos.z * sdfgi.probe_axis_size;
	tex_pos.xy = tex_pos.xy * (SDFGI_OCT_SIZE + 2) + ivec2(1);
	vec3 diffuse_posf = (vec3(tex_pos) + vec3(sdfgi_octahedron_encode(cam_normal) * float(SDFGI_OCT_SIZE), 0.0)) * sdfgi.lightprobe_tex_pixel_size;
	vec4 diffuse_accum = vec4(0.0);
	for (uint j = 0; j < 8; j++) {
		ivec3 offset = (ivec3(j) >> ivec3(0, 1, 2)) & ivec3(1, 1, 1);
		ivec3 probe_posi = probe_base_pos + offset;
		vec3 probe_pos = vec3(probe_posi);
		vec3 probe_to_pos = cascade_pos - probe_pos;
		vec3 probe_dir = normalize(-probe_to_pos);
		vec3 trilinear = vec3(1.0) - abs(probe_to_pos);
		float weight = trilinear.x * trilinear.y * trilinear.z * max(0.005, dot(cam_normal, probe_dir));
		if (sdfgi.use_occlusion) {
			ivec3 occ_indexv = abs((sdfgi.cascades[cascade].probe_world_offset + probe_posi) & ivec3(1, 1, 1)) * ivec3(1, 2, 4);
			vec4 occ_mask = mix(vec4(0.0), vec4(1.0), equal(ivec4(occ_indexv.x | occ_indexv.y), ivec4(0, 1, 2, 3)));
			vec3 occ_pos = clamp(cascade_pos, probe_pos - sdfgi.occlusion_clamp, probe_pos + sdfgi.occlusion_clamp) * sdfgi.probe_to_uvw;
			occ_pos.z += float(cascade);
			if (occ_indexv.z != 0) {
				occ_pos.x += 1.0;
			}
			occ_pos *= sdfgi.occlusion_renormalize;
			float occlusion = dot(textureLod(sdfgi_occlusion_cascades, occ_pos, 0.0), occ_mask);
			weight *= max(occlusion, 0.01);
		}
		vec3 pos_uvw = diffuse_posf;
		pos_uvw.xy += vec2(offset.xy) * sdfgi.lightprobe_uv_offset.xy;
		pos_uvw.x += float(offset.z) * sdfgi.lightprobe_uv_offset.z;
		vec3 diffuse = textureLod(sdfgi_lightprobe_texture, pos_uvw, 0.0).rgb;
		diffuse_accum += vec4(diffuse * weight * sdfgi.cascades[cascade].exposure_normalization, weight);
	}
	if (diffuse_accum.a > 0.0) {
		diffuse_accum.rgb /= diffuse_accum.a;
	}
	float blend_from = (float(sdfgi.probe_axis_size - 1) / 2.0) - 2.5;
	float blend_to = blend_from + 2.0;
	vec3 inner_pos = cam_pos * sdfgi.cascades[cascade].to_probe;
	float len = length(inner_pos);
	inner_pos = abs(normalize(inner_pos));
	len *= max(inner_pos.x, max(inner_pos.y, inner_pos.z));
	blend = len >= blend_from ? smoothstep(blend_from, blend_to, len) : 0.0;
	return diffuse_accum.rgb;
}

vec3 environment_ambient(vec3 p_dir);

// The ambient light at a point relative to the camera, along a world direction: SDFGI's probes where its cascades reach
// (decision 0424, blended into the environment's at the last cascade's edge), the environment's elsewhere.
vec3 ambient_light_at(vec3 p_rel, vec3 p_dir) {
	vec3 env = environment_ambient(p_dir);
	if (frame.lights.z == 0) {
		return env;
	}
	vec3 cam_pos = p_rel;
	vec3 cam_normal = p_dir;
	cam_pos.y *= sdfgi.y_mult;
	cam_normal.y *= sdfgi.y_mult;
	cam_normal = normalize(cam_normal);
	uint cascade = 0xFFFFFFFFu;
	vec3 cascade_pos = vec3(0.0);
	for (uint i = 0u; i < sdfgi.max_cascades; i++) {
		cascade_pos = (cam_pos - sdfgi.cascades[i].position) * sdfgi.cascades[i].to_probe;
		if (any(lessThan(cascade_pos, vec3(0.0))) || any(greaterThanEqual(cascade_pos, sdfgi.cascade_probe_size))) {
			continue;
		}
		cascade = i;
		break;
	}
	if (cascade >= SDFGI_MAX_CASCADES) {
		return env;
	}
	float blend;
	vec3 diffuse = sdfgi_diffuse(cascade, cascade_pos, cam_pos, cam_normal, blend);
	if (blend > 0.0) {
		if (cascade == sdfgi.max_cascades - 1u) {
			diffuse = mix(diffuse, env, blend);
		} else {
			float blend2;
			vec3 cascade_pos2 = (cam_pos - sdfgi.cascades[cascade + 1u].position) * sdfgi.cascades[cascade + 1u].to_probe;
			diffuse = mix(diffuse, sdfgi_diffuse(cascade + 1u, cascade_pos2, cam_pos, cam_normal, blend2), blend);
		}
	}
	return diffuse;
}

vec3 environment_ambient(vec3 p_dir) {
	if (frame.sky_params.x == 0.0) {
		return vec3(0.0);
	}
	vec3 ambient = frame.ambient_color.rgb;
	if (frame.sky_params.y != 0.0) {
		vec2 uv = vec3_to_oct_with_border(mat3(frame.sky_xform) * p_dir, frame.radiance_border.xy);
#if defined(FELLOW_RADIANCE_ARRAY)
		vec3 sky = textureLod(radiance_octmap, vec3(uv, frame.sky_params.w), 0.0).rgb;
#else
		vec3 sky = textureLod(radiance_octmap, uv, frame.sky_params.w).rgb;
#endif
		ambient = mix(ambient, sky * frame.sky_params.z, frame.ambient_color.w);
	}
	return ambient;
}

// One light's contribution to a strand (FellowHair3D's ribbons' material, decision 0248: Kajiya-Kay's diffuse, two
// specular lobes shifted along the strand, light through it from behind); light_color the scene shader's LIGHT_COLOR,
// att its attenuation and shadow, through the hair's own deep opacity's share.
vec3 hair_light(vec3 L, vec3 light_color, float att, float through, vec3 T, vec3 V, vec3 N, vec3 albedo, float ao) {
	const float PI = 3.14159265359;
	if ((set_params.info2.y & 4) != 0) {
		// Decision 0614: as the cards' material lights hair (decision 0607): Lambert's diffuse about N (here the hair's
		// shell normal, out of the scalp's centre), the fibres' three lobes in place of the specular ones (R, TT: the light
		// through the hair, TRT and the rest), for a fibre along T of the hair's colour.
		vec3 lc = light_color * att * through;
		vec3 diffuse_light = lc * max(dot(N, L), 0.0) / PI;
		vec3 fibres = lc * fellow_hair_scatter(T, L, V, albedo, set_params.grass_shape.x, set_params.grass_shape.y);
		return (diffuse_light * albedo + fibres) * mix(1.0, ao, 0.4);
	}
	vec3 lc = light_color * att * through;
	float tl = dot(T, L);
	float diffuse = sqrt(max(0.0, 1.0 - tl * tl));
	float wrap = clamp(dot(N, L) * 0.5 + 0.5, 0.0, 1.0);
	vec3 diffuse_light = lc * diffuse * mix(0.25, 1.0, wrap) / PI;
	vec3 H = normalize(L + V);
	vec3 t1 = normalize(T + N * set_params.spec.x);
	vec3 t2 = normalize(T - N * set_params.spec.x * 2.0);
	float h1 = dot(t1, H);
	float h2 = dot(t2, H);
	float rr = pow(sqrt(max(0.0, 1.0 - h1 * h1)), set_params.spec.z);
	float trt = pow(sqrt(max(0.0, 1.0 - h2 * h2)), set_params.spec.z * 0.25);
	float facing = clamp(dot(N, L) * 2.0 + 0.6, 0.0, 1.0);
	// (decision 0427: the ribbons' material's lobes, a fifth and a quarter of decision 0248's)
	vec3 specular_light = lc * facing * set_params.spec.y * (vec3(rr) * 0.025 + albedo * trt * 0.3);
	float back = pow(clamp(dot(-L, V), 0.0, 1.0), 4.0) * set_params.spec.w;
	// (the light through the hair, its shadow and its falloff as the ribbons' material's: decision 0427)
	specular_light += albedo * light_color * max(att, 0.0) * back * through;
	// (AO_LIGHT_AFFECT 0.4, as the ribbons' material)
	return (diffuse_light * albedo + specular_light) * mix(1.0, ao, 0.4);
}

// The hair's own deep opacity's share of a light at a strand's point (decision 0268; milestone 149's for an omni or spot
// light within about 18 degrees of the direction the map was made for).
float self_through(StrandRef r, float p_t, vec3 L, bool p_positional) {
	if (set_params.shade.y <= 0.0 || ((set_params.info2.y & 1) != 0) != p_positional) {
		return 1.0;
	}
	if (dot(L, set_params.self_shadow_dir.xyz) <= (p_positional ? 0.95 : 0.999)) {
		return 1.0;
	}
	int row_base = set_params.info.z;
	float u = p_t * r.share;
	float th = clamp(r.w0 * guide_light(r.g0, row_base, u) + r.w1 * guide_light(r.g1, row_base, u) + r.w2 * guide_light(r.g2, row_base, u), 0.0, 1.0);
	return mix(1.0, th, set_params.shade.y);
}

// An omni or spot light's shadow at a view-space point (one tap of its shadow atlas, as the scene shader's hard shadows,
// with the directional maps' falloff: 1 / e at 1 / SHADOW_SHARPNESS behind the nearest caster).
float positional_shadow(LightData ld, bool p_spot, vec3 p_view) {
	if ((frame.lights.y & 1) == 0 || ld.shadow_opacity <= 0.001) {
		return 1.0;
	}
	float range = 1.0 / max(ld.inv_radius, 1e-6);
	float shadow;
	if (p_spot) {
		vec4 splane = ld.shadow_matrix * vec4(p_view, 1.0);
		splane.z += ld.shadow_bias;
		splane /= splane.w;
		float depth = textureLod(positional_shadow_atlas, splane.xy * ld.atlas_rect.zw + ld.atlas_rect.xy, 0.0).r;
		shadow = exp(min(0.0, splane.z - depth) * range * SHADOW_SHARPNESS);
	} else {
		// Dual paraboloid: the hemisphere's half of the light's rect (direction.xy: the offset to the other).
		vec3 local = (ld.shadow_matrix * vec4(p_view, 1.0)).xyz;
		float len = length(local);
		vec3 d = local / max(len, 1e-6);
		vec4 rect = ld.atlas_rect;
		if (d.z >= 0.0) {
			rect.xy += ld.direction.xy;
		}
		d.z = 1.0 + abs(d.z);
		vec2 pos = (d.xy / d.z) * 0.5 + 0.5;
		float z = 1.0 - (len - ld.shadow_bias) * ld.inv_radius;
		float depth = textureLod(positional_shadow_atlas, rect.xy + pos * rect.zw, 0.0).r;
		shadow = exp(min(0.0, z - depth) * range * SHADOW_SHARPNESS);
	}
	return mix(1.0, shadow, ld.shadow_opacity);
}

// Decision 0613: a guide's colour at s from its root's to its tip's (the guides' texture's rows after its two halves,
// sRGB as FellowHair3D.guide_colors gives them), in linear light.
vec3 guide_color(int g, float s) {
	int row = 2 * set_params.info.x + g;
	vec3 c = mix(texelFetch(guides, ivec2(0, row), 0).rgb, texelFetch(guides, ivec2(1, row), 0).rgb, s);
	return mix(pow((c + 0.055) / 1.055, vec3(2.4)), c / 12.92, lessThan(c, vec3(0.04045)));
}

// A strand's light at a point (relative to the camera) with its tangent there: the directional lights, the omni and spot
// lights near the hair (decision 0419) and the environment's.
vec3 shade(StrandRef r, vec3 p_rel, vec3 p_tangent, float p_t) {
	vec3 T = p_tangent;
	vec3 V = normalize(-p_rel);
	vec3 N = normalize(V - T * dot(V, T) + vec3(1e-6));
	if ((set_params.info2.y & 4) != 0) {
		// Decision 0614: the hair's shell normal, out of the scalp's centre (world, in grass_wind for hair), as the cards'
		// normals give the hair's outside.
		vec3 out_dir = p_rel + frame.camera_position.xyz - set_params.grass_wind.xyz;
		N = dot(out_dir, out_dir) > 1e-10 ? normalize(out_dir) : N;
	}
	float v = (fract(sin(r.seed * 91.3 + 7.1) * 43758.5453) - 0.5) * 2.0 * set_params.root_color.a;
	vec3 base = mix(set_params.root_color.rgb, set_params.tip_color.rgb, smoothstep(0.0, 0.85, p_t));
	if ((set_params.info2.y & 2) != 0) {
		// Decision 0613: the guides' colours (rows after the guides' two halves: the root's, the tip's), mixed as the strand's
		// guides are.
		float s = smoothstep(0.0, 0.85, p_t);
		base = r.w0 * guide_color(r.g0, s) + r.w1 * guide_color(r.g1, s) + r.w2 * guide_color(r.g2, s);
	}
	vec3 albedo = clamp(base * (1.0 + v), vec3(0.0), vec3(1.0));
	float layer = fract(r.seed * 0.6180339 + 0.31);
	float ao = mix(1.0 - set_params.tip_color.a, 1.0, smoothstep(0.0, 0.5, p_t)) * mix(1.0 - set_params.shade.x, 1.0, sqrt(layer));
	vec3 light = ambient_light_at(p_rel, N) * albedo * ao;
	mat3 view_to_world = transpose(mat3(frame.view));
	for (uint li = 0u; li < uint(frame.lights.x); li++) {
		vec3 L = normalize(view_to_world * directional_lights.data[li].direction);
		vec3 light_color = directional_lights.data[li].color * directional_lights.data[li].energy; // (the scene shader's LIGHT_COLOR)
		float att = light_shadow(li, p_rel + L * SHADOW_OFFSET);
		light += hair_light(L, light_color, att, self_through(r, p_t, L, false), T, V, N, albedo, ao);
	}
	// The omni and spot lights near the hair: attenuated as the scene shader's (range, decay; the spot's cone).
	vec3 pv = (frame.view * vec4(p_rel, 1.0)).xyz;
	int count = min(set_params.info2.w, 8);
	for (int k = 0; k < count; k++) {
		int e = k < 4 ? set_params.lights_a[k] : set_params.lights_b[k - 4];
		bool spot = (e & POSITIONAL_SPOT) != 0;
		int idx = e & (POSITIONAL_SPOT - 1);
		LightData ld = spot ? spot_lights.data[idx] : omni_lights.data[idx];
		vec3 rel = ld.position - pv;
		float dist = length(rel);
		vec3 Lv = rel / max(dist, 1e-6);
		float nd = dist * ld.inv_radius;
		nd *= nd;
		nd *= nd;
		nd = max(1.0 - nd, 0.0);
		float att = nd * nd * pow(max(dist, 0.0001), -ld.attenuation);
		if (spot) {
			float scos = max(dot(-Lv, ld.direction), ld.cone_angle);
			float rim = max(1e-4, (1.0 - scos) / (1.0 - ld.cone_angle));
			att *= 1.0 - pow(rim, ld.cone_attenuation);
		}
		if (att <= 0.0) {
			continue;
		}
		att *= positional_shadow(ld, spot, pv + Lv * SHADOW_OFFSET);
		vec3 L = normalize(view_to_world * Lv);
		light += hair_light(L, ld.color, att, self_through(r, p_t, L, true), T, V, N, albedo, ao);
	}
	return light;
}
#endif

#ifdef MODE_POINTS
// The environment's fog at a point (view space; its screen UV for the volumetric fog), as the scene shader's: rgb
// premultiplied, a the transmittance (decision 0421).
vec4 strand_fog(vec3 p_view, vec2 p_uv) {
	vec4 fog = vec4(0.0, 0.0, 0.0, 1.0);
	if (frame.fog_depth.w > 0.0) {
		vec3 fog_color = frame.fog_color.rgb;
		vec3 view_dir = normalize(p_view);
		if (frame.fog_height.w > 0.0) {
			// Aerial perspective: the sky's radiance, blurrier nearer (the scene shader's mip by depth).
			vec3 sky_fog_color = vec3(0.0);
			if (frame.sky_params.y != 0.0) {
				vec3 world_dir = transpose(mat3(frame.view)) * view_dir;
				float mip_level = mix(1.0 / max(frame.sky_params.w, 1.0), 1.0, 1.0 - (abs(p_view.z) - frame.fog_range.x) / max(frame.fog_range.y - frame.fog_range.x, 1e-4));
				vec2 uv = vec3_to_oct_with_border(mat3(frame.sky_xform) * world_dir, frame.radiance_border.xy);
#if defined(FELLOW_RADIANCE_ARRAY)
				sky_fog_color = textureLod(radiance_octmap, vec3(uv, floor(clamp(mip_level, 0.0, 1.0) * frame.sky_params.w)), 0.0).rgb;
#else
				sky_fog_color = textureLod(radiance_octmap, uv, clamp(mip_level, 0.0, 1.0) * frame.sky_params.w).rgb;
#endif
				sky_fog_color *= frame.sky_params.z;
			}
			fog_color = mix(fog_color, sky_fog_color, frame.fog_height.w);
		}
		if (frame.fog_height.z > 0.001) {
			for (uint li = 0u; li < uint(frame.lights.x); li++) {
				vec3 light_color = directional_lights.data[li].color * directional_lights.data[li].energy;
				float light_amount = pow(max(dot(view_dir, directional_lights.data[li].direction), 0.0), 8.0);
				fog_color += light_color * light_amount * frame.fog_height.z;
			}
		}
		float fog_amount;
		float dist = length(p_view);
		if (frame.fog_depth.w > 1.5) {
			float fog_z = smoothstep(frame.fog_depth.x, frame.fog_depth.y, dist);
			fog_amount = pow(fog_z, frame.fog_depth.z) * frame.fog_color.a;
		} else {
			fog_amount = 1.0 - exp(min(0.0, -dist * frame.fog_color.a));
		}
		if (abs(frame.fog_height.y) >= 0.0001) {
			float y = (transpose(mat3(frame.view)) * p_view).y + frame.camera_position.y;
			float vfog_amount = 1.0 - exp(min(0.0, (y - frame.fog_height.x) * frame.fog_height.y));
			fog_amount = max(vfog_amount, fog_amount);
		}
		fog = vec4(fog_color * fog_amount, 1.0 - fog_amount);
	}
	if (frame.volumetric_fog.x > 0.0) {
		vec3 fog_pos = vec3(p_uv, -p_view.z * frame.volumetric_fog.y);
		vec4 volumetric = vec4(0.0, 0.0, 0.0, 1.0);
		if (fog_pos.z >= 0.0) {
			if (fog_pos.z < 1.0) {
				fog_pos.z = pow(fog_pos.z, frame.volumetric_fog.z);
			}
			volumetric = texture(volumetric_fog_texture, fog_pos);
		}
		if (frame.fog_depth.w > 0.0) {
			fog = vec4(fog.rgb * volumetric.a + volumetric.rgb, fog.a * volumetric.a);
		} else {
			fog = volumetric;
		}
	}
	return fog;
}

vec3 fogged(vec3 p_light, vec3 p_rel, vec4 p_projected) {
	if (frame.fog_depth.w <= 0.0 && frame.volumetric_fog.x <= 0.0) {
		return p_light;
	}
	vec4 fog = strand_fog((frame.view * vec4(p_rel, 1.0)).xyz, p_projected.xy / vec2(frame.sizes.xy));
	return p_light * fog.a + fog.rgb;
}
#endif

// The accumulation covers the strands' screen rectangle only.
uint accum_index(ivec2 p) {
	ivec2 q = p - frame.sizes.zw;
	return (uint(q.y) * uint(frame.rect.x) + uint(q.x)) * ACCUM_STRIDE;
}

#ifdef MODE_BIN_SCAN
shared uint scan_sums[256];
shared uint scan_chunks[256];
#endif

#if defined(MODE_DEPTH) || defined(MODE_ACCUM) || defined(MODE_BINNED)
// Milestone 288: whether the segment from point o to the next is drawn, its points' places, and how far beyond the line
// between them its pixels may lie (its width and the coverage's spread, a pixel more).
bool segment_drawn(uint o, out vec4 a, out vec4 b, out float margin) {
	a = points.data[o].screen;
	b = points.data[o + 1u].screen;
	margin = 0.0;
	if (a.w <= 0.0 || b.w <= 0.0) {
		return false; // (a strand crossing the near plane: its segments there left out; a grass blade beyond its range)
	}
	if (unpackHalf2x16(points.data[o].data.y).y <= 0.0 && unpackHalf2x16(points.data[o + 1u].data.y).y <= 0.0) {
		return false;
	}
	vec2 size = vec2(frame.sizes.xy);
	if ((a.x < -8.0 && b.x < -8.0) || (a.y < -8.0 && b.y < -8.0) || (a.x > size.x + 8.0 && b.x > size.x + 8.0) || (a.y > size.y + 8.0 && b.y > size.y + 8.0)) {
		return false;
	}
	float wa = uintBitsToFloat(points.data[o].data.w) * frame.camera_position.w / a.w;
	float wb = uintBitsToFloat(points.data[o + 1u].data.w) * frame.camera_position.w / b.w;
	margin = 0.75 * max(wa, wb) + 0.5 * MIN_SPREAD + 1.0;
	return true;
}
#endif

#if defined(MODE_DEPTH) || defined(MODE_ACCUM) || defined(MODE_TILE_ANY)
// Where a segment's pixels go: the accumulation (MODE_DEPTH, MODE_ACCUM), or the tile's shared copy of it (MODE_TILE_ANY).
#ifdef MODE_TILE_ANY
shared uint tile_acc[TILE_SIZE * TILE_SIZE * ACCUM_STRIDE];
shared float tile_scene[TILE_SIZE * TILE_SIZE];
ivec2 tile_origin;
uint acc_index(ivec2 p_px) {
	ivec2 q = p_px - tile_origin;
	return uint(q.y * TILE_SIZE + q.x) * ACCUM_STRIDE;
}
float scene_depth(ivec2 p_px) {
	ivec2 q = p_px - tile_origin;
	return tile_scene[q.y * TILE_SIZE + q.x];
}
#define ACC_ADD(m_i, m_v) atomicAdd(tile_acc[m_i], m_v)
#define ACC_MIN(m_i, m_v) atomicMin(tile_acc[m_i], m_v)
#define ACC_GET(m_i) tile_acc[m_i]
#else
uint acc_index(ivec2 p_px) {
	return accum_index(p_px);
}
float scene_depth(ivec2 p_px) {
	return pixel_depth(p_px);
}
#define ACC_ADD(m_i, m_v) atomicAdd(accum.data[m_i], m_v)
#define ACC_MIN(m_i, m_v) atomicMin(accum.data[m_i], m_v)
#define ACC_GET(m_i) accum.data[m_i]
#endif

// A segment (from point o to the next) rasterized within [p_clip_lo, p_clip_hi]: each segment a line of the strand's
// true width, walked along its major axis a column at a time; at each pixel it covers in front of the scene, the nearest
// strand's view depth (p_accum false) or its coverage as optical depth and its light and motion weighted by the coverage
// and by its nearness to the nearest strand (p_accum true).
void raster_segment(uint o, bool p_accum, ivec2 p_clip_lo, ivec2 p_clip_hi) {
	vec4 a;
	vec4 b;
	float margin;
	if (!segment_drawn(o, a, b, margin)) {
		return;
	}
	uvec4 pd0 = points.data[o].data;
	uvec4 pd1 = points.data[o + 1u].data;
	vec2 bf0 = unpackHalf2x16(pd0.y);
	vec2 bf1 = unpackHalf2x16(pd1.y);
	// The strand's width in pixels at each end; its fade (the tips', the grass's range's).
	float wa = uintBitsToFloat(pd0.w) * frame.camera_position.w / a.w;
	float wb = uintBitsToFloat(pd1.w) * frame.camera_position.w / b.w;
	float fade0 = bf0.y;
	float fade1 = bf1.y;
	vec3 light0 = vec3(0.0);
	vec3 light1 = vec3(0.0);
	vec2 motion = vec2(0.0);
	if (p_accum) {
		light0 = vec3(unpackHalf2x16(pd0.x), bf0.x);
		light1 = vec3(unpackHalf2x16(pd1.x), bf1.x);
		motion = 0.5 * (unpackHalf2x16(pd0.z) + unpackHalf2x16(pd1.z)); // (the segment's: its points')
	}

	vec2 d = b.xy - a.xy;
	bool steep = abs(d.y) > abs(d.x);
	vec2 am = steep ? a.yx : a.xy; // (major, minor)
	vec2 bm = steep ? b.yx : b.xy;
	vec2 dm = bm - am;
	float lo = min(am.x, bm.x);
	float hi = max(am.x, bm.x);
	float slope = abs(dm.x) > 1e-6 ? dm.y / dm.x : 0.0;
	float lenf = sqrt(1.0 + slope * slope); // the segment's length per pixel along the major axis
	int c0 = int(floor(lo));
	int c1 = min(int(floor(hi)), c0 + MAX_COLUMNS - 1);
	// (within the strands' screen rectangle: their boxes' projection, the screen's part of it; then the clip's)
	ivec2 rect_lo = frame.sizes.zw;
	ivec2 rect_hi = frame.sizes.zw + frame.rect.xy - 1;
	int major_lo = steep ? rect_lo.y : rect_lo.x;
	int major_hi = steep ? rect_hi.y : rect_hi.x;
	int minor_lo = steep ? rect_lo.x : rect_lo.y;
	int minor_hi = steep ? rect_hi.x : rect_hi.y;
	int clip_major_lo = steep ? p_clip_lo.y : p_clip_lo.x;
	int clip_major_hi = steep ? p_clip_hi.y : p_clip_hi.x;
	int clip_minor_lo = steep ? p_clip_lo.x : p_clip_lo.y;
	int clip_minor_hi = steep ? p_clip_hi.x : p_clip_hi.y;
	c0 = max(max(c0, major_lo), clip_major_lo);
	c1 = min(min(c1, major_hi), clip_major_hi);
	for (int col = c0; col <= c1; col++) {
		float xa = max(float(col), lo);
		float xb = min(float(col + 1), hi);
		float seg = xb - xa; // the column's share of the segment, along the major axis
		if (seg <= 0.0) {
			if (hi - lo > 1e-6) {
				continue;
			}
			seg = 1.0; // a segment seen end on: a dot
		}
		float t = abs(dm.x) > 1e-6 ? clamp(((xa + xb) * 0.5 - am.x) / dm.x, 0.0, 1.0) : 0.5;
		float ym = am.y + dm.y * t;
		float wpx = mix(wa, wb, t);
		float fade = mix(fade0, fade1, t);
		vec3 light = mix(light0, light1, t);
		// The strand's extent across the column (its width seen along the minor axis), spread over at least MIN_SPREAD
		// pixels so that a thin strand's coverage moves smoothly between rows; its area kept.
		float h = 0.5 * wpx * lenf;
		float hh = max(h, 0.5 * MIN_SPREAD);
		float scale = h / hh;
		int r0 = max(int(floor(ym - hh)), minor_lo);
		int r1 = min(min(int(floor(ym + hh)), r0 + MAX_ROWS - 1), minor_hi);
		r0 = max(r0, clip_minor_lo);
		r1 = min(r1, clip_minor_hi);
		// Depth along the segment: the depth buffer's value is affine on the screen, 1 / view depth too.
		float dbuf = mix(a.z, b.z, t);
		float vdepth = 1.0 / mix(1.0 / a.w, 1.0 / b.w, t);
		for (int row = r0; row <= r1; row++) {
			float cov = (min(float(row + 1), ym + hh) - max(float(row), ym - hh)) * scale * seg;
			if (cov <= 0.0) {
				continue;
			}
			ivec2 px = steep ? ivec2(row, col) : ivec2(col, row);
			// In front of the scene (the depth buffer is reversed: nearer is greater).
			if (dbuf < scene_depth(px) - 1e-7) {
				continue;
			}
			uint i = acc_index(px);
			if (!p_accum) {
				ACC_MIN(i, floatBitsToUint(vdepth));
				continue;
			}
			float c = min(cov * fade, 0.999);
			ACC_ADD(i + 1u, uint(-log(1.0 - c) * TAU_SCALE + 0.5));
			float front = uintBitsToFloat(ACC_GET(i));
			float w = c * exp(-max(vdepth - front, 0.0) / FRONT_THICKNESS);
			uint wq = uint(w * LIGHT_SCALE + 0.5);
			if (wq == 0u) {
				continue;
			}
			ACC_ADD(i + 2u, wq);
			vec3 lq = light * (float(wq) * LIGHT_PRECISION);
			ACC_ADD(i + 3u, uint(lq.r + 0.5));
			ACC_ADD(i + 4u, uint(lq.g + 0.5));
			ACC_ADD(i + 5u, uint(lq.b + 0.5));
			if ((frame.rect.w & 4) != 0) {
				vec2 mq = round(motion * (float(wq) * MOTION_SCALE));
				ACC_ADD(i + 6u, uint(int(mq.x)));
				ACC_ADD(i + 7u, uint(int(mq.y)));
			}
		}
	}
}
#endif

#ifdef MODE_POINTS

// A point relative to the camera on the screen: pixels (xy), the depth buffer's value (z), the view depth (w); w <= 0
// behind the camera.
vec4 project(vec3 p_rel) {
	vec4 c = frame.view_projection * vec4(p_rel, 1.0);
	if (c.w <= 1e-4) {
		return vec4(0.0, 0.0, 0.0, -1.0);
	}
	vec3 ndc = c.xyz / c.w;
	return vec4((ndc.xy * 0.5 + 0.5) * vec2(frame.sizes.xy), ndc.z * 0.5 + 0.5, c.w);
}
#endif

void main() {
#ifdef MODE_CLEAR
	ivec2 p = ivec2(gl_GlobalInvocationID.xy) + frame.sizes.zw;
	if (any(greaterThanEqual(ivec2(gl_GlobalInvocationID.xy), frame.rect.xy)) || any(greaterThanEqual(p, frame.sizes.xy))) {
		return;
	}
	uint i = accum_index(p);
	accum.data[i] = floatBitsToUint(3.0e38);
	accum.data[i + 1u] = 0u;
	accum.data[i + 2u] = 0u;
	accum.data[i + 3u] = 0u;
	accum.data[i + 4u] = 0u;
	accum.data[i + 5u] = 0u;
	accum.data[i + 6u] = 0u;
	accum.data[i + 7u] = 0u;
#endif

#ifdef MODE_COMPOSITE
	ivec2 p = ivec2(gl_GlobalInvocationID.xy) + frame.sizes.zw;
	if (any(greaterThanEqual(ivec2(gl_GlobalInvocationID.xy), frame.rect.xy)) || any(greaterThanEqual(p, frame.sizes.xy))) {
		return;
	}
	uint i = accum_index(p);
	// The strands' motion, from the pixel of the 3 x 3 about this one they cover most where they cover enough of it:
	// TAA reprojects with a neighbour's motion (the nearest depth's) and the strands are not in the depth buffer, so the
	// pixels about them carry it too.
	if ((frame.rect.w & 4) != 0) {
		uint best_tau = 0u;
		uint best = 0u;
		ivec2 lo = frame.sizes.zw;
		ivec2 hi = frame.sizes.zw + frame.rect.xy - 1;
		for (int dy = -1; dy <= 1; dy++) {
			for (int dx = -1; dx <= 1; dx++) {
				ivec2 q = p + ivec2(dx, dy);
				if (any(lessThan(q, lo)) || any(greaterThan(q, hi))) {
					continue;
				}
				uint j = accum_index(q);
				uint t = accum.data[j + 1u];
				if (t > best_tau && accum.data[j + 2u] > 0u) {
					best_tau = t;
					best = j;
				}
			}
		}
		if (1.0 - exp(-float(best_tau) / TAU_SCALE) >= MOTION_ALPHA) {
			vec2 motion = vec2(float(int(accum.data[best + 6u])), float(int(accum.data[best + 7u]))) / (float(accum.data[best + 2u]) * MOTION_SCALE);
			imageStore(velocity_buffer, p, vec4(motion, 0.0, 0.0));
		}
	}
	float tau = float(accum.data[i + 1u]) / TAU_SCALE;
	float alpha = 1.0 - exp(-tau);
	uint wsum = accum.data[i + 2u];
	if (alpha < 0.5 / 255.0 || wsum == 0u) {
		return;
	}
	vec3 light = vec3(float(accum.data[i + 3u]), float(accum.data[i + 4u]), float(accum.data[i + 5u])) / (float(wsum) * LIGHT_PRECISION);
	vec4 c = imageLoad(color_buffer, p);
	imageStore(color_buffer, p, vec4(mix(c.rgb, light, alpha), c.a));
#endif

#ifdef MODE_POINTS
	int points_a_strand = set_params.info2.x + 1;
	int index = int(gl_GlobalInvocationID.x);
	int s = index / points_a_strand;
	int k = index - s * points_a_strand;
	if (s >= set_params.info.w) {
		return;
	}
	uint o = push.offset + uint(index);
	StrandRef r = strand_ref(s);
	float t = float(k) / float(set_params.info2.x);
	vec3 cam = frame.camera_position.xyz;
	// Decision 0422: grass blades thin out over the band before their range's end (the meshes taking over there).
	float range_fade = 1.0;
	if (r.grass) {
		range_fade = 1.0 - smoothstep(set_params.grass_range.x - set_params.grass_range.y, set_params.grass_range.x, length(r.root - cam));
		if (range_fade <= 0.0) {
			points.data[o].screen = vec4(0.0, 0.0, 0.0, -1.0);
			points.data[o].data = uvec4(0u);
			return;
		}
	}
	vec3 tangent;
	vec3 p = strand_at(r, t, false, tangent) - cam;
	vec4 a = project(p);
	// The tips fade (as the ribbons' alpha); the strand's width (fewer strands drawn wider, decision 0249).
	float fade = (1.0 - 0.7 * smoothstep(0.8, 1.0, t)) * range_fade;
	uint width_bits = floatBitsToUint(mix(set_params.widths.x, set_params.widths.y, t) * set_params.widths.z);
	uvec4 pd = uvec4(0u, packHalf2x16(vec2(0.0, fade)), 0u, width_bits);
	if (a.w > 0.0) {
		// Lit once at each point, the light interpolated along the segments (a highlight moves along the strand smoothly).
		vec3 light = min(fogged(shade(r, p, tangent, t), p, a), vec3(256.0));
		// The motion vector (as the scene shader's: the last frame's position less this one's, in UV, without the jitter);
		// the guides' two halves the same give none.
		vec2 motion = vec2(0.0);
		if ((frame.rect.w & 4) != 0) {
			vec3 unused;
			vec4 mc = frame.motion_current * vec4(p, 1.0);
			vec4 mp = frame.motion_previous * vec4(strand_at(r, t, true, unused) - cam, 1.0);
			if (mc.w > 1e-4 && mp.w > 1e-4) {
				motion = clamp(0.5 * (mp.xy / mp.w - mc.xy / mc.w), vec2(-0.25), vec2(0.25));
			}
		}
		pd = uvec4(packHalf2x16(light.rg), packHalf2x16(vec2(light.b, fade)), packHalf2x16(motion), width_bits);
	}
	points.data[o].screen = a;
	points.data[o].data = pd;
#endif

#if defined(MODE_DEPTH) || defined(MODE_ACCUM)
	int segments = set_params.info2.x;
	int index = int(gl_GlobalInvocationID.x);
	int s = index / segments;
	int k = index - s * segments;
	if (s >= set_params.info.w) {
		return;
	}
#ifdef MODE_DEPTH
	raster_segment(push.offset + uint(s * (segments + 1) + k), false, frame.sizes.zw, frame.sizes.zw + frame.rect.xy - 1);
#else
	raster_segment(push.offset + uint(s * (segments + 1) + k), true, frame.sizes.zw, frame.sizes.zw + frame.rect.xy - 1);
#endif
#endif

#ifdef MODE_BIN_CLEAR
	ivec2 grid = tile_grid();
	uint n = uint(grid.x * grid.y) * 2u; // the counts and the fill
	if (gl_GlobalInvocationID.x < n) {
		tiles.data[gl_GlobalInvocationID.x] = 0u;
	}
#endif

#if defined(MODE_BIN_COUNT) || defined(MODE_BIN_SCATTER)
	int segments = set_params.info2.x;
	int index = int(gl_GlobalInvocationID.x);
	int s = index / segments;
	int k = index - s * segments;
	if (s >= set_params.info.w) {
		return;
	}
	uint o = push.offset + uint(s * (segments + 1) + k);
	vec4 a;
	vec4 b;
	float margin;
	if (!segment_drawn(o, a, b, margin)) {
		return;
	}
	// The tiles the segment's band (its width and the coverage's spread about it) crosses: those of its box within the
	// band's reach of the line (a long diagonal segment's box holds many it does not cross).
	ivec2 rect_lo = frame.sizes.zw;
	ivec2 rect_hi = frame.sizes.zw + frame.rect.xy - 1;
	ivec2 lo = max(ivec2(floor(min(a.xy, b.xy) - margin)), rect_lo);
	ivec2 hi = min(ivec2(floor(max(a.xy, b.xy) + margin)), rect_hi);
	if (any(greaterThan(lo, hi))) {
		return;
	}
	ivec2 grid = tile_grid();
	ivec2 t0 = (lo - rect_lo) / TILE_SIZE;
	ivec2 t1 = (hi - rect_lo) / TILE_SIZE;
	vec2 d = b.xy - a.xy;
	float dl = length(d);
	vec2 dn = dl > 1e-6 ? d / dl : vec2(1.0, 0.0);
	float reach = margin + float(TILE_SIZE) * 0.70711 + 1.0;
	for (int ty = t0.y; ty <= t1.y; ty++) {
		for (int tx = t0.x; tx <= t1.x; tx++) {
			vec2 c = vec2(rect_lo) + (vec2(tx, ty) + 0.5) * float(TILE_SIZE);
			vec2 rel = c - a.xy;
			float along = clamp(dot(rel, dn), 0.0, dl);
			if (length(rel - dn * along) > reach) {
				continue;
			}
			uint t = uint(ty * grid.x + tx);
#ifdef MODE_BIN_COUNT
			atomicAdd(tiles.data[t], 1u);
#else
			uint n = uint(grid.x * grid.y);
			uint at = tiles.data[2u * n + t] + atomicAdd(tiles.data[n + t], 1u);
			if (at < push.capacity) {
				tile_list.data[at] = o;
			}
#endif
		}
	}
#endif

#ifdef MODE_BIN_SCAN
	// Each tile's first entry: the counts' exclusive prefix sums (one workgroup: each invocation a run of tiles).
	ivec2 grid = tile_grid();
	uint n = uint(grid.x * grid.y);
	uint per = (n + 255u) / 256u;
	uint first = gl_LocalInvocationIndex * per;
	uint last = min(first + per, n);
	uint sum = 0u;
	uint chunks = 0u;
	for (uint i = first; i < last; i++) {
		uint c = tiles.data[i];
		sum += c;
		chunks += c > TILE_CHUNK ? (c + TILE_CHUNK - 1u) / TILE_CHUNK : 0u;
	}
	scan_sums[gl_LocalInvocationIndex] = sum;
	scan_chunks[gl_LocalInvocationIndex] = chunks;
	barrier();
	if (gl_LocalInvocationIndex == 0u) {
		uint run = 0u;
		uint chunk_run = 0u;
		for (uint i = 0u; i < 256u; i++) {
			uint v = scan_sums[i];
			scan_sums[i] = run;
			run += v;
			uint w = scan_chunks[i];
			scan_chunks[i] = chunk_run;
			chunk_run += w;
		}
		// (milestone 289: the dense tiles' chunks, a workgroup each — the indirect dispatch's size, at most the room kept)
		tile_chunks.data[0] = min(chunk_run, push.pad1);
		tile_chunks.data[1] = 1u;
		tile_chunks.data[2] = 1u;
	}
	barrier();
	uint run = scan_sums[gl_LocalInvocationIndex];
	uint chunk_run = scan_chunks[gl_LocalInvocationIndex];
	for (uint i = first; i < last; i++) {
		uint c = tiles.data[i];
		tiles.data[2u * n + i] = run;
		run += c;
		tiles.data[3u * n + i] = chunk_run;
		if (c > TILE_CHUNK) {
			uint k_n = (c + TILE_CHUNK - 1u) / TILE_CHUNK;
			for (uint k = 0u; k < k_n; k++) {
				if (chunk_run + k < push.pad1) {
					tile_chunks.data[3u + chunk_run + k] = i;
				}
			}
			chunk_run += k_n;
		}
	}
#endif

#ifdef MODE_TILE_ANY
	ivec2 grid = tile_grid();
	uint n = uint(grid.x * grid.y);
	uint lid = gl_LocalInvocationIndex;
#ifdef MODE_TILE
	ivec2 tile = ivec2(gl_WorkGroupID.xy);
	uint t = uint(tile.y * grid.x + tile.x);
	uint begin = 0u;
#else
	// A dense tile's chunk (milestone 289).
	uint chunk = gl_WorkGroupID.x;
	uint t = tile_chunks.data[3u + chunk];
	ivec2 tile = ivec2(int(t) % grid.x, int(t) / grid.x);
	uint begin = (chunk - tiles.data[3u * n + t]) * TILE_CHUNK;
#endif
	ivec2 rect_lo = frame.sizes.zw;
	ivec2 rect_hi = frame.sizes.zw + frame.rect.xy - 1;
	tile_origin = rect_lo + tile * TILE_SIZE;
	ivec2 px = tile_origin + ivec2(gl_LocalInvocationID.xy);
	bool inside = all(lessThanEqual(px, rect_hi));
	uint gi = inside ? accum_index(px) : 0u;
	uint count = tiles.data[t];
	uint first = tiles.data[2u * n + t];
#ifdef MODE_TILE_DENSE_ACCUM
	// (the nearest strand's depth: all the chunks' already merged)
	tile_acc[lid * ACCUM_STRIDE] = inside ? accum.data[gi] : floatBitsToUint(3.0e38);
#else
	tile_acc[lid * ACCUM_STRIDE] = floatBitsToUint(3.0e38);
#endif
	for (uint j = 1u; j < ACCUM_STRIDE; j++) {
		tile_acc[lid * ACCUM_STRIDE + j] = 0u;
	}
#ifdef MODE_TILE
	if (count > TILE_CHUNK) {
		// A dense tile: left cleared for its chunks.
		if (inside) {
			for (uint j = 0u; j < ACCUM_STRIDE; j++) {
				accum.data[gi + j] = tile_acc[lid * ACCUM_STRIDE + j];
			}
		}
		return; // (the whole workgroup: count is the tile's)
	}
#endif
	tile_scene[lid] = inside ? pixel_depth(px) : 2.0;
	barrier();
	uint end = min(begin + TILE_CHUNK, count);
	ivec2 clip_lo = tile_origin;
	ivec2 clip_hi = min(tile_origin + TILE_SIZE - 1, rect_hi);
#if defined(MODE_TILE)
	const int phase_first = 0;
	const int phase_last = 1;
#elif defined(MODE_TILE_DENSE_DEPTH)
	const int phase_first = 0;
	const int phase_last = 0;
#else
	const int phase_first = 1;
	const int phase_last = 1;
#endif
	for (int phase = phase_first; phase <= phase_last; phase++) {
		for (uint base = begin; base < end; base += 256u) {
			uint e = base + lid;
			if (e < end && first + e < push.capacity) {
				raster_segment(tile_list.data[first + e], phase == 1, clip_lo, clip_hi);
			}
		}
		barrier();
	}
	if (inside) {
#if defined(MODE_TILE)
		for (uint j = 0u; j < ACCUM_STRIDE; j++) {
			accum.data[gi + j] = tile_acc[lid * ACCUM_STRIDE + j];
		}
#elif defined(MODE_TILE_DENSE_DEPTH)
		uint d = tile_acc[lid * ACCUM_STRIDE];
		if (d != floatBitsToUint(3.0e38)) {
			atomicMin(accum.data[gi], d);
		}
#else
		for (uint j = 1u; j < ACCUM_STRIDE; j++) {
			uint v = tile_acc[lid * ACCUM_STRIDE + j];
			if (v != 0u) {
				atomicAdd(accum.data[gi + j], v);
			}
		}
#endif
	}
#endif
}
