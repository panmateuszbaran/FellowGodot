/**************************************************************************/
/*  fellow_hair_3d.cpp                                                    */
/**************************************************************************/
/*                         This file is part of:                          */
/*                             GODOT ENGINE                               */
/*                        https://godotengine.org                         */
/**************************************************************************/
/* Copyright (c) 2014-present Godot Engine contributors (see AUTHORS.md). */
/* Copyright (c) 2007-2014 Juan Linietsky, Ariel Manzur.                  */
/*                                                                        */
/* Permission is hereby granted, free of charge, to any person obtaining  */
/* a copy of this software and associated documentation files (the        */
/* "Software"), to deal in the Software without restriction, including    */
/* without limitation the rights to use, copy, modify, merge, publish,    */
/* distribute, sublicense, and/or sell copies of the Software, and to     */
/* permit persons to whom the Software is furnished to do so, subject to  */
/* the following conditions:                                              */
/*                                                                        */
/* The above copyright notice and this permission notice shall be         */
/* included in all copies or substantial portions of the Software.        */
/*                                                                        */
/* THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,        */
/* EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF     */
/* MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. */
/* IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY   */
/* CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,   */
/* TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE      */
/* SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.                 */
/**************************************************************************/

#include "fellow_hair_3d.h"

#include "fellow_node_warnings.h"
#include "fellow_shared_shaders.h"
#include "fellow_wind_3d.h"

#include "core/config/engine.h"
#include "core/config/project_settings.h"
#include "core/math/random_pcg.h"
#include "core/object/callable_mp.h"
#include "core/object/class_db.h"
#include "core/object/worker_thread_pool.h"
#include "core/os/os.h"
#include "scene/3d/camera_3d.h"
#include "scene/3d/light_3d.h"
#include "scene/3d/physics/collision_shape_3d.h"
#include "scene/main/viewport.h"
#include "scene/resources/3d/capsule_shape_3d.h"
#include "scene/resources/3d/sphere_shape_3d.h"
#include "servers/rendering/renderer_rd/effects/fellow_strands.h"
#include "servers/rendering/rendering_server.h"

FellowHair3D::GlobalStats FellowHair3D::global_stats;
LocalVector<FellowHair3D *> FellowHair3D::registry;
uint64_t FellowHair3D::group_frame = UINT64_MAX;

namespace {

constexpr int FLOATS_PER_STRAND = 20; // a 3D transform (12), a colour (4), custom data (4)
constexpr int STRIP_SEGMENTS = 24; // a drawn strand's segments (Catmull-Rom between the guides' points)

} // namespace

// Milestone 431 (decision 0589): Render Mode Strands on the Compatibility renderer, which has no strand rasterizer: the
// ribbons with the rasterizer's coverage, blended (decision 0587's blades' coverage), not dithered for TAA, which that
// renderer does not have. Each ribbon is drawn a few pixels wide about its strand's line, and each pixel gets the
// strand's true width box-filtered over at least 1.2 pixels along the screen's minor axis, its area kept.
static String _blended_code(const String &p_code) {
	String code = p_code;
	code = code.replace("render_mode skip_vertex_transform, cull_disabled;", "render_mode skip_vertex_transform, cull_disabled, blend_mix, depth_draw_never;");
	// (a pixel's size: the projection's y scale is negative where the picture is drawn flipped, Compatibility's always; the
	// ribbons' material takes it as it is and draws them at their true width there)
	code = code.replace("(PROJECTION_MATRIX[1][1] * VIEWPORT_SIZE.y)", "(abs(PROJECTION_MATRIX[1][1]) * VIEWPORT_SIZE.y)");
	code = code.replace("varying float hair_coverage;\n", "varying float hair_across; // the pixels across the strand from its line\nvarying float hair_width_px; // its width, pixels\n");
	code = code.replace("\tfloat drawn = max(width, pixel);\n\thair_coverage = width / drawn;\n\tVERTEX = pv + side * (UV.x * 0.5 * drawn);\n",
			"\tfloat width_px = width / pixel;\n\tfloat half_px = 0.75 * width_px + 1.25;\n\thair_across = UV.x * half_px;\n\thair_width_px = width_px;\n\tVERTEX = pv + side * (UV.x * half_px * pixel);\n");
	code = code.replace("\tALPHA = hair_coverage * (1.0 - 0.7 * smoothstep(0.8, 1.0, hair_t));\n\tALPHA_HASH_SCALE = 1.0;\n",
			"\tvec2 cg = vec2(dFdx(hair_across), dFdy(hair_across));\n\tfloat gm = max(max(abs(cg.x), abs(cg.y)), 1e-4);\n\tfloat m = hair_across / gm;\n\tfloat h = 0.5 * hair_width_px / gm;\n\tfloat hh = max(h, 0.6);\n\tfloat cov = max(min(0.5, m + hh) - max(-0.5, m - hh), 0.0) * (h / hh);\n\tALPHA = min(cov * (1.0 - 0.7 * smoothstep(0.8, 1.0, hair_t)), 0.999);\n");
	return code;
}

// The strands' material (decision 0248). Each strand is an instance of a strip of STRIP_SEGMENTS quads (UV.y along it,
// UV.x -1 / +1 across); its instance colour holds two of its three guides and their weights (r, g: indices; b, a:
// weights), its custom data the first guide (x), a random number (y), its length's share of the guides' (z) and which
// half of the guides' texture is this frame's (w). The guides' points: the texture's rows [half × guides + guide].
String FellowHair3D::shader_code(bool p_self_shadow, bool p_blended) {
	String code = R"(// FellowEngine FellowHair3D (decision 0248)
shader_type spatial;
render_mode skip_vertex_transform, cull_disabled;

uniform highp sampler2D guides : filter_nearest, repeat_disable;
uniform int guide_count = 1;
uniform int points = 2;
uniform float root_width = 0.0004;
uniform float tip_width = 0.00012;
uniform vec4 root_color : source_color = vec4(0.07, 0.045, 0.03, 1.0);
uniform vec4 tip_color : source_color = vec4(0.22, 0.14, 0.08, 1.0);
uniform float color_variation = 0.2;
uniform float specular_shift = 0.08;
uniform float specular_strength = 0.5;
uniform float specular_sharpness = 120.0;
uniform float transmission = 0.35;
uniform float root_occlusion = 0.6;
uniform float layer_occlusion = 0.45;
uniform float width_scale = 1.0;
uniform float clump = 0.0;
uniform float frizz = 0.0;
uniform float frizz_frequency = 3.0;
uniform bool guide_colored = false;
// (decision 0613: 0.5 where a source_color uniform stays sRGB, as in Compatibility without linear colours; about 0.21
// where it arrives linear: the guides' colours, sRGB in their texture, are converted to match)
uniform vec4 color_space_probe : source_color = vec4(0.5, 0.5, 0.5, 1.0);

varying vec3 hair_tangent;
varying float hair_t;
varying vec3 hair_guide_color;
varying float hair_coverage;
varying float hair_seed;

vec3 guide_fetch(int g, int row_base, int i) {
	return texelFetch(guides, ivec2(clamp(i, 0, points - 1), row_base + g), 0).xyz;
}

// Catmull-Rom along a guide at u (0 root, 1 tip); its derivative in d.
vec3 guide_at(int g, int row_base, float u, out vec3 d) {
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

// Decision 0613: a guide's colour at t along it (the guides' texture's rows after its two halves: the root's, the tip's).
vec3 guide_color(int g, float t) {
	int row = 2 * guide_count + g;
	vec3 c = mix(texelFetch(guides, ivec2(0, row), 0).rgb, texelFetch(guides, ivec2(1, row), 0).rgb, smoothstep(0.0, 0.85, t));
	return color_space_probe.r < 0.35 ? mix(pow((c + 0.055) / 1.055, vec3(2.4)), c / 12.92, lessThan(c, vec3(0.04045))) : c;
}

void vertex() {
	int row_base = int(INSTANCE_CUSTOM.w + 0.5) * guide_count;
	int g0 = int(INSTANCE_CUSTOM.x + 0.5);
	int g1 = int(COLOR.r + 0.5);
	int g2 = int(COLOR.g + 0.5);
	hair_seed = INSTANCE_CUSTOM.y;
	float t = UV.y;
	hair_t = t;
	// (decision 0482) clump: the strand drawn towards its own guide along its length (locks); frizz below.
	float w1 = COLOR.b * (1.0 - clump * t);
	float w2 = COLOR.a * (1.0 - clump * t);
	float w0 = 1.0 - w1 - w2;
	hair_guide_color = guide_colored ? w0 * guide_color(g0, t) + w1 * guide_color(g1, t) + w2 * guide_color(g2, t) : vec3(0.0);
	float u = t * INSTANCE_CUSTOM.z;
	vec3 d0;
	vec3 d1;
	vec3 d2;
	vec3 p = w0 * guide_at(g0, row_base, u, d0) + w1 * guide_at(g1, row_base, u, d1) + w2 * guide_at(g2, row_base, u, d2);
	vec3 tw = w0 * d0 + w1 * d1 + w2 * d2;
	if (dot(tw, tw) < 1e-14) {
		tw = vec3(0.0, -1.0, 0.0);
	}
	if (frizz > 0.0) {
		// (decision 0482) frizz: each strand waved off its place across itself, growing with the square of its length
		// (its phases and their axes' mix from its seed); its direction the wave's too (its highlights broken up).
		vec3 tn = normalize(tw);
		vec3 ax = normalize(cross(tn, abs(tn.y) < 0.95 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
		vec3 ay = cross(tn, ax);
		float h1 = fract(sin(hair_seed * 12.9898) * 43758.5453) * 6.2831853;
		float h2 = fract(sin(hair_seed * 78.233) * 43758.5453) * 6.2831853;
		float om = frizz_frequency * 6.2831853;
		float a1 = h1 + om * t;
		float a2 = h2 + om * 1.31 * t;
		vec3 wave = ax * sin(a1) + ay * cos(a2);
		p += wave * (frizz * t * t);
		tw += (wave * (2.0 * frizz * t) + (ax * cos(a1) * om - ay * sin(a2) * om * 1.31) * (frizz * t * t)) / max(INSTANCE_CUSTOM.z, 1e-3);
	}
	vec3 pv = (VIEW_MATRIX * vec4(p, 1.0)).xyz;
	vec3 tv = normalize(mat3(VIEW_MATRIX) * tw);
	bool ortho = PROJECTION_MATRIX[3][3] != 0.0;
	vec3 to_eye = ortho ? vec3(0.0, 0.0, 1.0) : normalize(-pv);
	vec3 side = cross(tv, to_eye);
	float sl = length(side);
	side = sl > 1e-5 ? side / sl : vec3(1.0, 0.0, 0.0);
	// At least a pixel wide: a thinner strand's coverage goes to its alpha, dithered (TAA resolves it).
	float width = mix(root_width, tip_width, t) * width_scale;
	float pixel = (ortho ? 2.0 : 2.0 * max(-pv.z, 1e-4)) / (PROJECTION_MATRIX[1][1] * VIEWPORT_SIZE.y);
	float drawn = max(width, pixel);
	hair_coverage = width / drawn;
	VERTEX = pv + side * (UV.x * 0.5 * drawn);
	NORMAL = normalize(to_eye - tv * dot(to_eye, tv) + vec3(1e-6));
	TANGENT = tv;
	BINORMAL = side;
	hair_tangent = tv;
}

void fragment() {
	float v = (fract(sin(hair_seed * 91.3 + 7.1) * 43758.5453) - 0.5) * 2.0 * color_variation;
	vec3 col = (guide_colored ? hair_guide_color : mix(root_color.rgb, tip_color.rgb, smoothstep(0.0, 0.85, hair_t))) * (1.0 + v);
	ALBEDO = clamp(col, vec3(0.0), vec3(1.0));
	vec3 t = normalize(hair_tangent);
	// Facing the eye across the strand, whichever side the ribbon shows.
	NORMAL = normalize(VIEW - t * dot(VIEW, t) + vec3(1e-6));
	ALPHA = hair_coverage * (1.0 - 0.7 * smoothstep(0.8, 1.0, hair_t));
	ALPHA_HASH_SCALE = 1.0;
	ROUGHNESS = 0.6;
	SPECULAR = 0.0;
	// The light the hair keeps from itself, roughly: darker at the roots and on the strands under others (a strand's
	// random layer; the light's shadow maps add the rest).
	float layer = fract(hair_seed * 0.6180339 + 0.31);
	AO = mix(1.0 - root_occlusion, 1.0, smoothstep(0.0, 0.5, hair_t)) * mix(1.0 - layer_occlusion, 1.0, sqrt(layer));
	AO_LIGHT_AFFECT = 0.4;
}

// Kajiya-Kay's diffuse (the strand's cross-section lit from any side), two specular lobes about cones shifted along the
// strand (Marschner's R, the light's colour, and TRT, the hair's colour, broader), and light through it from behind.
void light() {
	vec3 t = normalize(hair_tangent);
	float tl = dot(t, LIGHT);
	float diffuse = sqrt(max(0.0, 1.0 - tl * tl));
	float wrap = clamp(dot(NORMAL, LIGHT) * 0.5 + 0.5, 0.0, 1.0);
	vec3 lc = LIGHT_COLOR * ATTENUATION;
	DIFFUSE_LIGHT += lc * diffuse * mix(0.25, 1.0, wrap) / PI;
	vec3 h = normalize(LIGHT + VIEW);
	vec3 t1 = normalize(t + NORMAL * specular_shift);
	vec3 t2 = normalize(t - NORMAL * specular_shift * 2.0);
	float h1 = dot(t1, h);
	float h2 = dot(t2, h);
	float r = pow(sqrt(max(0.0, 1.0 - h1 * h1)), specular_sharpness);
	float trt = pow(sqrt(max(0.0, 1.0 - h2 * h2)), specular_sharpness * 0.25);
	float facing = clamp(dot(NORMAL, LIGHT) * 2.0 + 0.6, 0.0, 1.0);
	// (milestone 287, decision 0427: the lobes a fifth and a quarter of what they were — the hair had been three to eight
	// times as bright as a matte surface of its colour under one light — and the light through it from behind shadowed:
	// half of it had come through the head)
	SPECULAR_LIGHT += lc * facing * specular_strength * (vec3(r) * 0.025 + ALBEDO * trt * 0.3);
	float back = pow(clamp(dot(-LIGHT, VIEW), 0.0, 1.0), 4.0) * transmission;
	SPECULAR_LIGHT += ALBEDO * LIGHT_COLOR * ATTENUATION * back;
}
)";
	if (p_blended) {
		code = _blended_code(code);
	}
	if (!p_self_shadow) {
		return code; // the material as before decision 0268, bit for bit
	}
	// Self-shadowing (decision 0268): the guides' points' share of the light through the hair (the guides' texture's
	// fourth channel), along the strand's guides and across them as its position is; the directional light it was
	// computed for dimmed by it (diffuse, specular and the light through the hair from behind).
	code = code.replace("uniform float width_scale = 1.0;\n", "uniform float width_scale = 1.0;\nuniform float self_shadow = 0.0;\nuniform vec3 self_shadow_dir = vec3(0.0, 1.0, 0.0);\nuniform bool self_shadow_point = false;\n");
	code = code.replace("varying float hair_seed;\n", "varying float hair_seed;\nvarying float hair_through;\n");
	code = code.replace("void vertex() {\n", R"(// The share of the light a guide's points get through the hair, at u along it.
float guide_light(int g, int row_base, float u) {
	float f = clamp(u, 0.0, 1.0) * float(points - 1);
	int i = min(int(floor(f)), points - 2);
	float a = texelFetch(guides, ivec2(i, row_base + g), 0).w;
	float b = texelFetch(guides, ivec2(i + 1, row_base + g), 0).w;
	return mix(a, b, f - float(i));
}

void vertex() {
)");
	code = code.replace("\thair_tangent = tv;\n}", "\thair_tangent = tv;\n\thair_through = clamp(w0 * guide_light(g0, row_base, u) + w1 * guide_light(g1, row_base, u) + w2 * guide_light(g2, row_base, u), 0.0, 1.0);\n}");
	// Milestone 149 (decision 0280): an omni or spot light's too — the light that is not directional whose direction at the
	// fragment is within about 18 degrees of the one the map was made for (towards the light from the hair's centre).
	code = code.replace("\tvec3 lc = LIGHT_COLOR * ATTENUATION;\n", "\tfloat ss_dot = dot(LIGHT, normalize(mat3(VIEW_MATRIX) * self_shadow_dir));\n\tfloat through = (self_shadow_point ? (!LIGHT_IS_DIRECTIONAL && ss_dot > 0.95) : (LIGHT_IS_DIRECTIONAL && ss_dot > 0.999)) ? mix(1.0, hair_through, self_shadow) : 1.0;\n\tvec3 lc = LIGHT_COLOR * ATTENUATION * through;\n");
	code = code.replace("LIGHT_COLOR * ATTENUATION * back;", "LIGHT_COLOR * ATTENUATION * back * through;");
	return code;
}

FellowHair3D::FellowHair3D() {
	multimesh.instantiate();
	multimesh->set_transform_format(MultiMesh::TRANSFORM_3D);
	multimesh->set_use_colors(true);
	multimesh->set_use_custom_data(true);
	set_base(multimesh->get_rid());
	strands_id = RendererRD::FellowStrands::allocate_id();
}

FellowHair3D::~FellowHair3D() {
	if (strands_drawn && RenderingServer::get_singleton()) {
		RenderingServer::get_singleton()->call_on_render_thread(callable_mp_static(&FellowHair3D::_rt_strands_free).bind(strands_id));
	}
	set_base(RID());
}

void FellowHair3D::_clear() {
	built = false;
	positions_valid = false;
	guide_root.clear();
	guide_normal.clear();
	rest.clear();
	x.clear();
	prev.clear();
	seg_rest.clear();
	hold.clear();
	instance_data.clear();
	if (multimesh.is_valid()) {
		multimesh->set_instance_count(0);
	}
}

void FellowHair3D::_rebuild() {
	if (!is_inside_tree()) {
		return;
	}
	_clear();
	_build();
	update_gizmos();
}

// The guides' roots on the scalp's cap (a Fibonacci spiral over the sphere, kept where the cap and hairline allow), their
// styled shape (combed: out along the scalp's normal, then falling, kept outside the sphere — let fall under gravity
// in the node's space at build), and the strands: random roots on the cap, each between its three nearest guides.
void FellowHair3D::_build() {
	RandomPCG rng(uint64_t(int64_t(seed)) * 0x9E3779B97F4A7C15ull + 1442695040888963407ull);
	const float cap = Math::cos(Math::deg_to_rad(CLAMP(coverage, 1.0f, 180.0f)));
	const float face = Math::cos(Math::deg_to_rad(CLAMP(forehead_angle, 0.0f, 180.0f)));
	auto on_scalp = [&](const Vector3 &p_dir) {
		return p_dir.y >= cap && !(forehead_angle > 0.0f && p_dir.dot(Vector3(0, 0, -1)) > face);
	};
	const bool shaped = _shaped();
	const bool mesh_scalp = !shaped && _scalp_mesh_triangles();
	// The guides' roots: on the mesh's painted faces, spread by farthest-point sampling over random points on them
	// (milestone 125); or on a Fibonacci spiral over the sphere's cap.
	if (mesh_scalp) {
		LocalVector<Vector3> cand_p;
		LocalVector<Vector3> cand_n;
		const int candidates = MAX(64, guide_count * 16);
		for (int i = 0; i < candidates; i++) {
			Vector3 p, n;
			_scalp_mesh_sample(rng, p, n);
			cand_p.push_back(p);
			cand_n.push_back(n);
		}
		LocalVector<float> nearest;
		nearest.resize(cand_p.size());
		for (float &f : nearest) {
			f = 1e30f;
		}
		uint32_t pick = 0;
		for (int i = 0; i < guide_count; i++) {
			guide_root.push_back(cand_p[pick]);
			guide_normal.push_back(cand_n[pick]);
			uint32_t next = 0;
			float far = -1.0f;
			for (uint32_t c = 0; c < cand_p.size(); c++) {
				nearest[c] = MIN(nearest[c], cand_p[c].distance_squared_to(cand_p[pick]));
				if (nearest[c] > far) {
					far = nearest[c];
					next = c;
				}
			}
			if (far <= 0.0f) {
				break; // fewer distinct points than guides
			}
			pick = next;
		}
	}
	LocalVector<Vector3> dirs;
	const int tries = MAX(16, guide_count * 8);
	for (int i = 0; !mesh_scalp && !shaped && i < tries && int(dirs.size()) < guide_count * 4; i++) {
		const float y = 1.0f - 2.0f * (float(i) + 0.5f) / float(tries);
		const float r = Math::sqrt(MAX(0.0f, 1.0f - y * y));
		const float phi = float(i) * 2.39996323f;
		const Vector3 d(r * Math::cos(phi), y, r * Math::sin(phi));
		if (on_scalp(d)) {
			dirs.push_back(d);
		}
	}
	if (shaped) {
		// Milestone 244: the given shapes, each resampled to segments + 1 points of equal length along it.
		const int g = guide_shapes.size() / guide_shape_points;
		points = segments + 1;
		seg_rest.resize(g);
		rest.resize(g * points);
		const Vector3 *src = guide_shapes.ptr();
		shaped_aabb = AABB(src[0], Vector3());
		for (int i = 0; i < g; i++) {
			const Vector3 *q = src + i * guide_shape_points;
			float total = 0.0f;
			for (int k = 1; k < guide_shape_points; k++) {
				total += q[k].distance_to(q[k - 1]);
			}
			total = MAX(total, 1e-4f);
			const float seg = total / float(segments);
			seg_rest[i] = seg;
			int k = 1;
			float walked = 0.0f; // along the shape to q[k - 1]
			for (int j = 0; j < points; j++) {
				const float want = MIN(seg * float(j), total);
				while (k < guide_shape_points - 1 && walked + q[k].distance_to(q[k - 1]) < want) {
					walked += q[k].distance_to(q[k - 1]);
					k++;
				}
				const float l = q[k].distance_to(q[k - 1]);
				const float f = l > 1e-7f ? CLAMP((want - walked) / l, 0.0f, 1.0f) : 0.0f;
				rest[i * points + j] = q[k - 1].lerp(q[k], f);
				shaped_aabb.expand_to(rest[i * points + j]);
			}
			guide_root.push_back(rest[i * points]);
			const Vector3 out = rest[i * points + 1] - rest[i * points];
			guide_normal.push_back(out.length_squared() > 1e-12f ? out.normalized() : Vector3(0, 1, 0));
		}
	} else if (!mesh_scalp) {
		if (dirs.is_empty()) {
			return;
		}
		// Thin the spiral's points evenly down to guide_count.
		const int count = MIN(guide_count, int(dirs.size()));
		for (int i = 0; i < count; i++) {
			const Vector3 d = dirs[uint32_t(int64_t(i) * dirs.size() / count)];
			guide_root.push_back(scalp_center + d * scalp_radius);
			guide_normal.push_back(d);
		}
	}
	const int g = int(guide_root.size());
	if (g == 0) {
		return;
	}
	if (!shaped) {
		points = segments + 1;
		const float seg = length / float(segments);
		seg_rest.resize(g);
		for (int i = 0; i < g; i++) {
			seg_rest[i] = seg;
		}
		// The styled shape: each guide combed along the scalp — down and back (+Z), a little out from it — then falling;
		// relaxed with gravity, the sphere and the lengths.
		rest.resize(g * points);
		for (int i = 0; i < g; i++) {
			const Vector3 n = guide_normal[i];
			Vector3 comb = Vector3(0, -1, 0.7f);
			comb = (comb - n * comb.dot(n));
			comb = comb.length_squared() > 1e-6f ? comb.normalized() : Vector3(0, 0, 1);
			const Vector3 start = (comb + n * 0.25f).normalized();
			Vector3 p = guide_root[i];
			for (int k = 0; k < points; k++) {
				const float f = float(k) / float(segments);
				Vector3 dir = start.lerp(Vector3(0, -1, 0.15f).normalized(), CLAMP(f * 1.2f, 0.0f, 1.0f)).normalized();
				if (curl > 0.0f) {
					const float a = float(k) * seg * curl_frequency * Math::TAU + float(i) * 1.7f;
					const Vector3 side = dir.cross(Vector3(0, 0, 1)).normalized();
					dir = (dir + (side * Math::cos(a) + dir.cross(side) * Math::sin(a)) * (curl * Math::TAU * curl_frequency)).normalized();
				}
				rest[i * points + k] = p;
				p += dir * seg;
			}
		}
		const float keep_out = scalp_radius + collision_margin;
		for (int it = 0; it < 120; it++) {
			for (int i = 0; i < g; i++) {
				for (int k = 1; k < points; k++) {
					Vector3 &q = rest[i * points + k];
					q.y -= 0.002f * (1.0f - float(it) / 120.0f); // a little gravity
					const Vector3 rel = q - scalp_center;
					const float d = rel.length();
					if (d < keep_out && d > 1e-6f) {
						q = scalp_center + rel / d * keep_out;
					}
				}
				for (int k = 1; k < points; k++) {
					const Vector3 a = rest[i * points + k - 1];
					Vector3 &b = rest[i * points + k];
					const Vector3 ab = b - a;
					const float l = ab.length();
					if (l > 1e-7f) {
						b = a + ab * (seg / l);
					}
				}
			}
		}
	}
	// The strands: roots on the cap, each between its three nearest guides.
	const int s_count = MAX(0, strand_count);
	instance_data.resize(s_count * FLOATS_PER_STRAND);
	float *w = instance_data.ptrw();
	int made = 0;
	if (shaped) {
		// Milestone 244: each strand between a guide and the two nearest it along their whole length (the mean squared
		// distance of their points: neighbours by the roots alone may part — two sides of a parting — and a strand
		// between them would cross the gap), anywhere in their triangle by spread.
		LocalVector<int> near;
		near.resize(g * 2);
		for (int i = 0; i < g; i++) {
			int b0 = i, b1 = i;
			float d0 = 1e30f, d1 = 1e30f;
			for (int j = 0; j < g; j++) {
				if (j == i) {
					continue;
				}
				float dd = 0.0f;
				for (int k = 0; k < points && dd < d1 * float(points); k++) {
					dd += rest[i * points + k].distance_squared_to(rest[j * points + k]);
				}
				dd /= float(points);
				if (dd < d0) {
					d1 = d0;
					b1 = b0;
					d0 = dd;
					b0 = j;
				} else if (dd < d1) {
					d1 = dd;
					b1 = j;
				}
			}
			near[i * 2] = b0;
			near[i * 2 + 1] = b1;
		}
		const float sp = CLAMP(spread, 0.0f, 1.0f);
		for (; made < s_count; made++) {
			const int a = MIN(int(rng.randf() * float(g)), g - 1);
			float u = rng.randf();
			float v = rng.randf();
			if (u + v > 1.0f) {
				u = 1.0f - u;
				v = 1.0f - v;
			}
			float *o = w + made * FLOATS_PER_STRAND;
			o[0] = 1.0f, o[1] = 0.0f, o[2] = 0.0f, o[3] = 0.0f;
			o[4] = 0.0f, o[5] = 1.0f, o[6] = 0.0f, o[7] = 0.0f;
			o[8] = 0.0f, o[9] = 0.0f, o[10] = 1.0f, o[11] = 0.0f;
			o[12] = float(near[a * 2]);
			o[13] = float(near[a * 2 + 1]);
			o[14] = u * sp;
			o[15] = v * sp;
			o[16] = float(a);
			o[17] = rng.randf() * 100.0f;
			o[18] = CLAMP(1.0f - length_variation * rng.randf(), 0.05f, 1.0f);
			o[19] = 0.0f;
		}
	}
	for (int attempt = 0; !shaped && made < s_count && attempt < s_count * 20; attempt++) {
		Vector3 root;
		if (mesh_scalp) {
			Vector3 n;
			_scalp_mesh_sample(rng, root, n);
		} else {
			const float y = rng.randf() * 2.0f - 1.0f;
			const float phi = rng.randf() * Math::TAU;
			const float r = Math::sqrt(MAX(0.0f, 1.0f - y * y));
			const Vector3 d(r * Math::cos(phi), y, r * Math::sin(phi));
			if (!on_scalp(d)) {
				continue;
			}
			root = scalp_center + d * scalp_radius;
		}
		int best[3] = { 0, 0, 0 };
		float best_d[3] = { 1e30f, 1e30f, 1e30f };
		for (int i = 0; i < g; i++) {
			const float dd = guide_root[i].distance_squared_to(root);
			for (int s = 0; s < 3; s++) {
				if (dd < best_d[s]) {
					for (int m = 2; m > s; m--) {
						best_d[m] = best_d[m - 1];
						best[m] = best[m - 1];
					}
					best_d[s] = dd;
					best[s] = i;
					break;
				}
			}
		}
		// Inverse-distance weights, pulled towards the nearest guide by (1 - spread): clumps at 0.
		float wt[3];
		float sum = 0.0f;
		for (int s = 0; s < 3; s++) {
			wt[s] = 1.0f / (Math::sqrt(best_d[s]) + 1e-4f);
			sum += wt[s];
		}
		for (int s = 0; s < 3; s++) {
			wt[s] /= sum;
		}
		const float sp = CLAMP(spread, 0.0f, 1.0f);
		const float w1 = wt[1] * sp;
		const float w2 = (g >= 3 ? wt[2] : 0.0f) * sp;
		float *o = w + made * FLOATS_PER_STRAND;
		o[0] = 1.0f, o[1] = 0.0f, o[2] = 0.0f, o[3] = 0.0f; // identity (the shader places the strand)
		o[4] = 0.0f, o[5] = 1.0f, o[6] = 0.0f, o[7] = 0.0f;
		o[8] = 0.0f, o[9] = 0.0f, o[10] = 1.0f, o[11] = 0.0f;
		o[12] = float(g >= 2 ? best[1] : best[0]);
		o[13] = float(g >= 3 ? best[2] : best[0]);
		o[14] = g >= 2 ? w1 : 0.0f;
		o[15] = w2;
		o[16] = float(best[0]);
		o[17] = rng.randf() * 100.0f;
		o[18] = CLAMP(1.0f - length_variation * rng.randf(), 0.05f, 1.0f);
		o[19] = 0.0f;
		made++;
	}
	instance_data.resize(made * FLOATS_PER_STRAND);
	// The strip every strand is drawn with.
	if (strip.is_null()) {
		strip.instantiate();
	} else {
		strip->clear_surfaces();
	}
	PackedVector3Array verts;
	PackedVector2Array uvs;
	PackedColorArray colors;
	PackedInt32Array indices;
	for (int k = 0; k <= STRIP_SEGMENTS; k++) {
		const float t = float(k) / float(STRIP_SEGMENTS);
		for (int side = -1; side <= 1; side += 2) {
			verts.push_back(Vector3(float(side) * 0.001f, -t * length, 0.0f)); // replaced in the shader
			uvs.push_back(Vector2(float(side), t));
			colors.push_back(Color(1, 1, 1, 1));
		}
		if (k < STRIP_SEGMENTS) {
			const int a = k * 2;
			indices.push_back(a);
			indices.push_back(a + 1);
			indices.push_back(a + 2);
			indices.push_back(a + 1);
			indices.push_back(a + 3);
			indices.push_back(a + 2);
		}
	}
	Array arrays;
	arrays.resize(Mesh::ARRAY_MAX);
	arrays[Mesh::ARRAY_VERTEX] = verts;
	arrays[Mesh::ARRAY_TEX_UV] = uvs;
	arrays[Mesh::ARRAY_COLOR] = colors;
	arrays[Mesh::ARRAY_INDEX] = indices;
	strip->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arrays);
	if (material.is_null()) {
		material.instantiate();
		material->set_shader(FellowSharedShaders::shader(shader_code(self_shadow > 0.0f, _blended_ribbons())));
	}
	strip->surface_set_material(0, material);
	multimesh->set_mesh(strip);
	multimesh->set_instance_count(made);
	visible_strands = -1; // the level of detail set again
	width_scale = 1.0f;
	// The self-shadowing's grid (decision 0268): cells twice the guides' mean spacing at their roots (each a few guides'
	// strands), from up to 256 of them.
	{
		const int gc = int(guide_root.size());
		const int step = MAX(1, gc / 256);
		float sum = 0.0f;
		int count = 0;
		for (int i = 0; i < gc; i += step) {
			float best = 1e30f;
			for (int j = 0; j < gc; j++) {
				if (j != i) {
					best = MIN(best, guide_root[i].distance_squared_to(guide_root[j]));
				}
			}
			if (best < 1e30f) {
				sum += Math::sqrt(best);
				count++;
			}
		}
		self_shadow_cell = count > 0 ? MAX(2.0f * sum / float(count), 1e-4f) : MAX(scalp_radius * 0.2f, 1e-4f);
	}
	// The guides' texture: two halves of the guides' points; and (decision 0613) the guides' colours after them.
	guide_rows = guide_colors.size() == int64_t(g) * 2 && points >= 2 ? 3 : 2;
	guide_image = Image::create_empty(points, g * guide_rows, false, Image::FORMAT_RGBAF);
	if (guide_rows == 3) {
		Vector<uint8_t> bytes = guide_image->get_data();
		float *px = reinterpret_cast<float *>(bytes.ptrw());
		for (int i = 0; i < g; i++) {
			for (int k = 0; k < 2; k++) {
				const Color col = guide_colors[i * 2 + k]; // (sRGB as given: the shaders convert it as root_color's is)
				float *o = px + ((2 * g + i) * points + k) * 4;
				o[0] = col.r;
				o[1] = col.g;
				o[2] = col.b;
				o[3] = 1.0f;
			}
		}
		guide_image->set_data(points, g * guide_rows, false, Image::FORMAT_RGBAF, bytes);
	}
	guide_texture = ImageTexture::create_from_image(guide_image);
	_update_material();
	// The multimesh's culling box: the scalp and the hair's length about it, in the node's space.
	if (shaped) {
		multimesh->set_custom_aabb(shaped_aabb.grow(0.05f).merge(AABB(scalp_center - Vector3(1, 1, 1) * scalp_radius, Vector3(2, 2, 2) * scalp_radius)));
	} else {
		multimesh->set_custom_aabb(AABB(scalp_center - Vector3(1, 1, 1) * (scalp_radius + length * 1.2f), Vector3(2, 2, 2) * (scalp_radius + length * 1.2f)));
	}
	_update_hold();
	built = true;
	global_stats.guides = g;
	global_stats.strands = made;
	_reset_positions();
	if (strands_drawn) {
		_send_strands(); // (decision 0418: the strands built again)
	}
	_upload();
}

void FellowHair3D::_update_material() {
	if (material.is_null()) {
		return;
	}
	material->set_shader_parameter("guides", guide_texture);
	material->set_shader_parameter("guide_count", int(guide_root.size()));
	material->set_shader_parameter("points", points);
	material->set_shader_parameter("root_width", root_width * 0.001f);
	material->set_shader_parameter("tip_width", tip_width * 0.001f);
	material->set_shader_parameter("root_color", root_color);
	material->set_shader_parameter("tip_color", tip_color);
	material->set_shader_parameter("guide_colored", guide_rows == 3); // (decision 0613)
	material->set_shader_parameter("color_variation", color_variation);
	material->set_shader_parameter("specular_shift", specular_shift);
	material->set_shader_parameter("specular_strength", specular_strength);
	material->set_shader_parameter("specular_sharpness", specular_sharpness);
	material->set_shader_parameter("transmission", transmission);
	material->set_shader_parameter("root_occlusion", root_occlusion);
	material->set_shader_parameter("width_scale", width_scale);
	material->set_shader_parameter("clump", clump); // (decision 0482)
	material->set_shader_parameter("frizz", frizz);
	material->set_shader_parameter("frizz_frequency", frizz_frequency);
	if (self_shadow > 0.0f) {
		material->set_shader_parameter("self_shadow", self_shadow);
		material->set_shader_parameter("self_shadow_dir", self_shadow_dir);
		material->set_shader_parameter("self_shadow_point", self_shadow_point);
	}
}

// The material's shader: with self-shadowing or without (decision 0268; without, the shader of decision 0248 as it was).
void FellowHair3D::_update_shader() {
	if (material.is_null()) {
		return;
	}
	material->set_shader(FellowSharedShaders::shader(shader_code(self_shadow > 0.0f, _blended_ribbons())));
	_update_material();
}

// The directional light the hair shadows itself from: self_shadow_light, or the scene's first visible
// DirectionalLight3D (looked for again at most once a second while there is none).
Node *FellowHair3D::_find_self_shadow_light() {
	if (!self_shadow_light.is_empty()) {
		// Milestone 149 (decision 0280): a directional, omni or spot light.
		Node *n = get_node_or_null(self_shadow_light);
		return Object::cast_to<DirectionalLight3D>(n) || Object::cast_to<OmniLight3D>(n) || Object::cast_to<SpotLight3D>(n) ? n : nullptr;
	}
	DirectionalLight3D *cached = Object::cast_to<DirectionalLight3D>(ObjectDB::get_instance(self_shadow_light_id));
	if (cached && cached->is_inside_tree() && cached->is_visible_in_tree()) {
		return cached;
	}
	const uint64_t frame = Engine::get_singleton()->get_process_frames();
	if (cached == nullptr && self_shadow_light_id.is_null() && frame < self_shadow_search_frame) {
		return nullptr;
	}
	self_shadow_light_id = ObjectID();
	self_shadow_search_frame = frame + 60;
	if (!is_inside_tree()) {
		return nullptr;
	}
	TypedArray<Node> lights = get_tree()->get_root()->find_children("*", "DirectionalLight3D", true, false);
	for (int i = 0; i < lights.size(); i++) {
		DirectionalLight3D *dl = Object::cast_to<DirectionalLight3D>(lights[i]);
		if (dl && dl->is_visible_in_tree()) {
			self_shadow_light_id = dl->get_instance_id();
			return dl;
		}
	}
	return nullptr;
}

// On the main thread: the light the hair shadows itself from this frame, its direction (the material's too) and the
// node's scale; false when there is none.
bool FellowHair3D::_prepare_self_shadow() {
	self_shadow_ready = false;
	self_shadow_lit = false;
	if (self_shadow <= 0.0f || !built || !positions_valid) {
		return false;
	}
	Node3D *light = Object::cast_to<Node3D>(_find_self_shadow_light());
	if (light == nullptr) {
		return false;
	}
	// Milestone 149 (decision 0280): an omni or spot light from where it is — the direction towards it from the hair's
	// centre (the map one view of it: the light far against the head's size).
	const bool point = Object::cast_to<DirectionalLight3D>(light) == nullptr;
	const Vector3 dir = point ? (light->get_global_position() - get_global_position()).normalized() : light->get_global_transform().basis.get_column(2).normalized();
	if (!dir.is_finite() || dir.is_zero_approx()) {
		return false;
	}
	if (!dir.is_equal_approx(self_shadow_dir) && material.is_valid()) {
		material->set_shader_parameter("self_shadow_dir", dir);
	}
	if (point != self_shadow_point && material.is_valid()) {
		material->set_shader_parameter("self_shadow_point", point);
	}
	self_shadow_point = point;
	self_shadow_dir = dir;
	const Vector3 sc = get_global_transform().basis.get_scale();
	ss_scale = MAX((Math::abs(sc.x) + Math::abs(sc.y) + Math::abs(sc.z)) / 3.0f, 1e-6f);
	self_shadow_lit = true;
	return true;
}

// On any thread, after _prepare_self_shadow(): the points' shares of the light from this frame's points.
void FellowHair3D::_self_shadow_step() {
	const uint64_t t0 = OS::get_singleton()->get_ticks_usec();
	const uint32_t n = x.size();
	ss_points.resize(n);
	for (uint32_t i = 0; i < n; i++) {
		ss_points[i] = x[i];
	}
	ss_through.resize(n);
	_self_shadow(self_shadow_dir, ss_through.ptr());
	self_shadow_ready = true;
	last_self_shadow_usec = OS::get_singleton()->get_ticks_usec() - t0;
}

void FellowHair3D::_self_shadow_task(uint32_t p_index, FellowHair3D *const *p_list) {
	p_list[p_index]->_self_shadow_step();
}

// The share of the light each guide's point (ss_points, global) gets through the hair towards p_to_light: a deep opacity
// map on the CPU — a grid of cells across the light, each cut into SS_SLICES slices along it from the hair's side nearest
// the light; every point's strands splatted into it (bilinearly across, into its slice), what they cover of a cell's
// area: its guide's share of the strands times its segment's length, the strands' width and their tips' fade there and
// the segment's sine to the light (a lock along the light hides little of itself); summed along each cell's slices from
// the front, a point's optical depth is what lies in front of it in its cells (half a slice of bias). exp(-density × it).
static constexpr int SS_SLICES = 32;

void FellowHair3D::_self_shadow(const Vector3 &p_to_light, float *r_transmittance) {
	const uint32_t n = ss_points.size();
	const int g = int(guide_root.size());
	if (n == 0 || g == 0 || points < 2 || n != uint32_t(g * points)) {
		return;
	}
	const Vector3 l = p_to_light;
	const Vector3 e1 = l.cross(Math::abs(l.y) < 0.9f ? Vector3(0, 1, 0) : Vector3(1, 0, 0)).normalized();
	const Vector3 e2 = l.cross(e1);
	const float scale = ss_scale;
	float cell = self_shadow_cell * scale;
	float umin = 1e30f, umax = -1e30f, vmin = 1e30f, vmax = -1e30f, dmin = 1e30f, dmax = -1e30f;
	ss_uv.resize(n);
	ss_depth.resize(n);
	for (uint32_t i = 0; i < n; i++) {
		const Vector3 &p = ss_points[i];
		const Vector2 uv(e1.dot(p), e2.dot(p));
		const float d = l.dot(p);
		ss_uv[i] = uv;
		ss_depth[i] = d;
		umin = MIN(umin, uv.x);
		umax = MAX(umax, uv.x);
		vmin = MIN(vmin, uv.y);
		vmax = MAX(vmax, uv.y);
		dmin = MIN(dmin, d);
		dmax = MAX(dmax, d);
	}
	cell = MAX(cell, MAX(umax - umin, vmax - vmin) / 126.0f); // at most 128 cells a side
	const int nu = int((umax - umin) / cell) + 2;
	const int nv = int((vmax - vmin) / cell) + 2;
	const float slice = MAX((dmax - dmin) / float(SS_SLICES), 1e-6f);
	// What a point's strands cover of a cell.
	const int strands = instance_data.size() / FLOATS_PER_STRAND;
	const float per_guide = float(strands) / float(g);
	const float inv_area = 1.0f / (cell * cell);
	ss_mass.resize(n);
	for (int i = 0; i < g; i++) {
		const float seg = (i < int(seg_rest.size()) ? seg_rest[i] : length / float(points - 1)) * scale;
		for (int k = 0; k < points; k++) {
			const float t = float(k) / float(points - 1);
			const float width = Math::lerp(root_width, tip_width, t) * 0.001f;
			const float fade = 1.0f - 0.7f * Math::smoothstep(0.8f, 1.0f, t);
			const float ends = (k == 0 || k == points - 1) ? 0.5f : 1.0f;
			const Vector3 along = ss_points[i * points + MIN(k + 1, points - 1)] - ss_points[i * points + MAX(k - 1, 0)];
			const float al = along.length();
			const float sine = al > 1e-9f ? along.cross(l).length() / al : 1.0f;
			ss_mass[i * points + k] = per_guide * seg * ends * width * fade * sine * inv_area;
		}
	}
	// The map: each point's mass into its four cells' slice, then summed from the front along each cell.
	const int columns = nu * nv;
	ss_prefix.resize(columns * (SS_SLICES + 1));
	memset(ss_prefix.ptr(), 0, sizeof(float) * ss_prefix.size());
	ss_cell.resize(n);
	ss_weight.resize(n * 4);
	for (uint32_t i = 0; i < n; i++) {
		const float fu = (ss_uv[i].x - umin) / cell;
		const float fv = (ss_uv[i].y - vmin) / cell;
		const int iu = MIN(int(fu), nu - 2);
		const int iv = MIN(int(fv), nv - 2);
		const float tu = CLAMP(fu - float(iu), 0.0f, 1.0f);
		const float tv = CLAMP(fv - float(iv), 0.0f, 1.0f);
		ss_cell[i] = iv * nu + iu;
		float *w = ss_weight.ptr() + i * 4;
		w[0] = (1.0f - tu) * (1.0f - tv);
		w[1] = tu * (1.0f - tv);
		w[2] = (1.0f - tu) * tv;
		w[3] = tu * tv;
		const int sl = MIN(int((dmax - ss_depth[i]) / slice), SS_SLICES - 1);
		const int base = ss_cell[i];
		const int cells[4] = { base, base + 1, base + nu, base + nu + 1 };
		for (int a = 0; a < 4; a++) {
			ss_prefix[cells[a] * (SS_SLICES + 1) + sl + 1] += w[a] * ss_mass[i];
		}
	}
	for (int c = 0; c < columns; c++) {
		float *col = ss_prefix.ptr() + c * (SS_SLICES + 1);
		for (int k = 1; k <= SS_SLICES; k++) {
			col[k] += col[k - 1]; // col[k]: what lies in the slices before slice k
		}
	}
	// Each point's optical depth: its cells' sums to half a slice in front of it (linear between the slices' ends).
	float tmin = 1.0f;
	double tsum = 0.0;
	for (uint32_t i = 0; i < n; i++) {
		const float f = CLAMP((dmax - ss_depth[i]) / slice - 0.5f, 0.0f, float(SS_SLICES));
		const int k = MIN(int(f), SS_SLICES - 1);
		const float fr = f - float(k);
		const int base = ss_cell[i];
		const int cells[4] = { base, base + 1, base + nu, base + nu + 1 };
		const float *w = ss_weight.ptr() + i * 4;
		float tau = 0.0f;
		for (int a = 0; a < 4; a++) {
			const float *col = ss_prefix.ptr() + cells[a] * (SS_SLICES + 1);
			tau += w[a] * (col[k] + (col[k + 1] - col[k]) * fr);
		}
		const float t = Math::exp(-self_shadow_density * tau);
		r_transmittance[i] = t;
		tmin = MIN(tmin, t);
		tsum += t;
	}
	last_self_shadow_min = tmin;
	last_self_shadow_mean = float(tsum / double(n));
}

Vector3 FellowHair3D::_rest_global(int p_guide, int p_point, const Transform3D &p_xform) const {
	return p_xform.xform(rest[p_guide * points + p_point]);
}

void FellowHair3D::_reset_positions() {
	const uint32_t n = rest.size();
	x.resize(n);
	prev.resize(n);
	const Transform3D xf = is_inside_tree() ? get_global_transform() : Transform3D();
	for (uint32_t i = 0; i < n; i++) {
		x[i] = xf.xform(rest[i]);
		prev[i] = x[i];
	}
	last_xform = xf;
	positions_valid = true;
}

void FellowHair3D::reset() {
	if (built) {
		_reset_positions();
		_upload();
	}
}

void FellowHair3D::_gather_colliders(LocalVector<Vector4> &r_spheres, LocalVector<Vector3> &r_capsule_a, LocalVector<Vector3> &r_capsule_b, LocalVector<float> &r_capsule_r) const {
	const Transform3D xf = get_global_transform();
	const Vector3 scale = xf.basis.get_scale();
	const float s = (Math::abs(scale.x) + Math::abs(scale.y) + Math::abs(scale.z)) / 3.0f;
	const Vector3 c = xf.xform(scalp_center);
	r_spheres.push_back(Vector4(c.x, c.y, c.z, (scalp_radius + collision_margin) * s));
	for (int i = 0; i < colliders.size(); i++) {
		const CollisionShape3D *cs = Object::cast_to<CollisionShape3D>(get_node_or_null(colliders[i]));
		if (!cs || cs->is_disabled() || cs->get_shape().is_null()) {
			continue;
		}
		const Transform3D sx = cs->get_global_transform();
		const Vector3 ss = sx.basis.get_scale();
		const float sm = MAX(Math::abs(ss.x), MAX(Math::abs(ss.y), Math::abs(ss.z)));
		if (const SphereShape3D *sphere = Object::cast_to<SphereShape3D>(cs->get_shape().ptr())) {
			r_spheres.push_back(Vector4(sx.origin.x, sx.origin.y, sx.origin.z, sphere->get_radius() * sm + collision_margin));
		} else if (const CapsuleShape3D *capsule = Object::cast_to<CapsuleShape3D>(cs->get_shape().ptr())) {
			const float half = MAX(0.0f, capsule->get_height() * 0.5f - capsule->get_radius());
			r_capsule_a.push_back(sx.xform(Vector3(0, half, 0)));
			r_capsule_b.push_back(sx.xform(Vector3(0, -half, 0)));
			r_capsule_r.push_back(capsule->get_radius() * sm + collision_margin);
		}
	}
}

// Position-based dynamics in substeps: Verlet with damping, gravity and the air's drag; the roots on the scalp; the
// segments' lengths (from the root out, the root's side immovable); the pull to the styled shape in the head's space,
// strongest at the root; out of the spheres and capsules.
// Milestone 126 (decision 0250): what the simulation needs from the scene, read on the main thread — the node's
// transform, gravity, the wind at each guide's middle, the colliders — so that the step itself can run on a worker.
// Returns whether it will run.
bool FellowHair3D::_prepare(double p_delta) {
	prep_run = false;
	if (!built) {
		return false;
	}
	_update_lod();
	bool near = true;
	if (simulation_distance > 0.0f) {
		const Camera3D *camera = get_viewport() ? get_viewport()->get_camera_3d() : nullptr;
		near = !camera || camera->get_global_position().distance_to(get_global_position()) <= simulation_distance;
	}
	simulated = simulating && near;
	if (!simulated) {
		_reset_positions(); // the styled shape, following the head
		return false;
	}
	prep_xf = get_global_transform();
	const int g = int(guide_root.size());
	if (!positions_valid || x.size() != rest.size() || prep_xf.origin.distance_to(last_xform.origin) > 1.0f) {
		_reset_positions(); // the first frame, or a teleport
	}
	prep_dt = float(MIN(p_delta, 1.0 / 20.0));
	if (prep_dt <= 0.0f) {
		return false;
	}
	ProjectSettings *settings = ProjectSettings::get_singleton();
	prep_gravity = Vector3(settings->get_setting("physics/3d/default_gravity_vector", Vector3(0, -1, 0))) * float(settings->get_setting("physics/3d/default_gravity", 9.8)) * gravity_scale;
	prep_wind.resize(g);
	FellowWind3D *fw = FellowWind3D::get_active();
	for (int i = 0; i < g; i++) {
		prep_wind[i] = (fw && wind_scale != 0.0f) ? fw->get_velocity_at(x[i * points + points / 2]) * wind_scale : Vector3();
	}
	prep_spheres.clear();
	prep_cap_a.clear();
	prep_cap_b.clear();
	prep_cap_r.clear();
	_gather_colliders(prep_spheres, prep_cap_a, prep_cap_b, prep_cap_r);
	prep_run = true;
	return true;
}

void FellowHair3D::_simulate() {
	if (!prep_run) {
		return;
	}
	const uint64_t t0 = OS::get_singleton()->get_ticks_usec();
	const Transform3D xf = prep_xf;
	const int g = int(guide_root.size());
	const int n_sub = MAX(1, substeps);
	const float dt = prep_dt / float(n_sub);
	const Vector3 gravity = prep_gravity;
	const LocalVector<Vector3> &wind = prep_wind;
	const LocalVector<Vector4> &spheres = prep_spheres;
	const LocalVector<Vector3> &cap_a = prep_cap_a;
	const LocalVector<Vector3> &cap_b = prep_cap_b;
	const LocalVector<float> &cap_r = prep_cap_r;
	const float decay = Math::exp(-damping * dt);
	for (int sub = 0; sub < n_sub; sub++) {
		// The head's transform within the frame (the roots move smoothly from the last frame's to this one's).
		const float f = float(sub + 1) / float(n_sub);
		Transform3D hx = last_xform.interpolate_with(xf, f);
		for (int i = 0; i < g; i++) {
			const float seg = seg_rest[i] * hx.basis.get_scale().y;
			Vector3 *p = &x[i * points];
			Vector3 *q = &prev[i * points];
			p[0] = hx.xform(rest[i * points]);
			q[0] = p[0];
			for (int k = 1; k < points; k++) {
				const Vector3 v = (p[k] - q[k]) * decay;
				const Vector3 air = (wind[i] - (p[k] - q[k]) / dt) * (drag * dt);
				q[k] = p[k];
				p[k] += v + gravity * (dt * dt) + air * dt;
			}
			// The styled shape, in the head's space: strongest at the root, none at the tip; the points held on the head
			// (hold_distance, milestone 286) with it.
			if (stiffness > 0.0f || !hold.is_empty()) {
				const float *held = hold.is_empty() ? nullptr : &hold[i * points];
				for (int k = 1; k < points; k++) {
					const float along = float(k) / float(segments);
					float pull = stiffness * (1.0f - along) * (1.0f - along);
					if (held) {
						pull = MAX(pull, held[k]);
					}
					if (pull > 0.0f) {
						p[k] = p[k].lerp(hx.xform(rest[i * points + k]), pull);
					}
				}
			}
			// From the root out (one pass: following the root keeps every length exact): each point at its segment's
			// length from the one before (the root's side immovable: hair does not stretch), out of the colliders (tested by
			// squared distance), and at its length again if one moved it — a collider's surface left by at most a little.
			for (int k = 1; k < points; k++) {
				Vector3 d = p[k] - p[k - 1];
				float l2 = d.length_squared();
				if (l2 > 1e-14f) {
					p[k] = p[k - 1] + d * (seg / Math::sqrt(l2));
				}
				bool pushed = false;
				for (const Vector4 &s : spheres) {
					const Vector3 rel(p[k].x - s.x, p[k].y - s.y, p[k].z - s.z);
					const float r2 = rel.length_squared();
					if (r2 < s.w * s.w && r2 > 1e-14f) {
						p[k] = Vector3(s.x, s.y, s.z) + rel * (s.w / Math::sqrt(r2));
						pushed = true;
					}
				}
				for (uint32_t c = 0; c < cap_a.size(); c++) {
					const Vector3 ab = cap_b[c] - cap_a[c];
					const float t = CLAMP((p[k] - cap_a[c]).dot(ab) / MAX(ab.length_squared(), 1e-8f), 0.0f, 1.0f);
					const Vector3 on = cap_a[c] + ab * t;
					const Vector3 rel = p[k] - on;
					const float r2 = rel.length_squared();
					if (r2 < cap_r[c] * cap_r[c] && r2 > 1e-14f) {
						p[k] = on + rel * (cap_r[c] / Math::sqrt(r2));
						pushed = true;
					}
				}
				if (pushed) {
					d = p[k] - p[k - 1];
					l2 = d.length_squared();
					if (l2 > 1e-14f) {
						p[k] = p[k - 1] + d * (seg / Math::sqrt(l2));
					}
				}
			}
		}
	}
	last_xform = xf;
	last_simulate_usec = OS::get_singleton()->get_ticks_usec() - t0; // (global_stats summed on the main thread)
}

// Milestone 126: every hair node of the frame — prepared on the main thread, stepped on the worker threads at once,
// sent to the GPU on the main thread — by the first of them processed in the frame.
void FellowHair3D::_group_task(uint32_t p_index, FellowHair3D *const *p_list) {
	p_list[p_index]->_simulate();
}

void FellowHair3D::_group_process(double p_delta) {
	const uint64_t t0 = OS::get_singleton()->get_ticks_usec();
	LocalVector<FellowHair3D *> all;
	LocalVector<FellowHair3D *> run;
	for (FellowHair3D *h : registry) {
		if (h->is_inside_tree() && h->built) {
			all.push_back(h);
			if (h->_prepare(p_delta)) {
				run.push_back(h);
			}
		}
	}
	if (run.size() == 1) {
		run[0]->_simulate();
	} else if (run.size() > 1) {
		WorkerThreadPool::GroupID group = WorkerThreadPool::get_singleton()->add_template_group_task(this, &FellowHair3D::_group_task, (FellowHair3D *const *)run.ptr(), run.size(), -1, true, SNAME("FellowHair3D"));
		WorkerThreadPool::get_singleton()->wait_for_group_task_completion(group, true); // decision 0628
	}
	// Self-shadowing (decision 0268): the lights read here, the hair's maps on the worker threads.
	LocalVector<FellowHair3D *> shade;
	for (FellowHair3D *h : all) {
		if (h->_prepare_self_shadow()) {
			shade.push_back(h);
		}
	}
	if (shade.size() == 1) {
		shade[0]->_self_shadow_step();
	} else if (shade.size() > 1) {
		WorkerThreadPool::GroupID group = WorkerThreadPool::get_singleton()->add_template_group_task(this, &FellowHair3D::_self_shadow_task, (FellowHair3D *const *)shade.ptr(), shade.size(), -1, true, SNAME("FellowHair3D self-shadow"));
		WorkerThreadPool::get_singleton()->wait_for_group_task_completion(group, true); // decision 0628
	}
	for (FellowHair3D *h : all) {
		if (h->prep_run) {
			global_stats.simulate_usec += h->last_simulate_usec;
		}
		if (h->self_shadow_ready) {
			global_stats.self_shadow_usec += h->last_self_shadow_usec;
		}
		h->_upload();
	}
	global_stats.frames++;
	global_stats.group_usec += OS::get_singleton()->get_ticks_usec() - t0;
	global_stats.simulated += run.size();
}

// This frame's points into its half of the guides' texture (the other half keeps the last frame's), and the strands'
// instance data with that half: the previous frame's instance data (motion vectors) names the other.
void FellowHair3D::_upload() {
	if (!built || guide_image.is_null() || guide_texture.is_null()) {
		return;
	}
	const uint64_t t0 = OS::get_singleton()->get_ticks_usec();
	parity ^= 1;
	const int g = int(guide_root.size());
	Vector<uint8_t> bytes = guide_image->get_data();
	float *px = reinterpret_cast<float *>(bytes.ptrw());
	const Transform3D xf = get_global_transform();
	const bool strands_mode = render_mode == RENDER_MODE_STRANDS;
	Vector3 bmin(1e30f, 1e30f, 1e30f);
	Vector3 bmax(-1e30f, -1e30f, -1e30f);
	for (int i = 0; i < g; i++) {
		for (int k = 0; k < points; k++) {
			const Vector3 p = positions_valid ? x[i * points + k] : xf.xform(rest[i * points + k]);
			if (strands_mode) {
				bmin = bmin.min(p);
				bmax = bmax.max(p);
			}
			float *o = px + ((parity * g + i) * points + k) * 4;
			o[0] = p.x;
			o[1] = p.y;
			o[2] = p.z;
			o[3] = 1.0f;
		}
	}
	// Self-shadowing (decision 0268): each point's share of the light through the hair, in its fourth channel (computed
	// on the worker threads with the simulation; in the editor, here).
	if (self_shadow > 0.0f && Engine::get_singleton()->is_editor_hint() && _prepare_self_shadow()) {
		_self_shadow_step();
	}
	if (self_shadow > 0.0f && self_shadow_ready && int(ss_through.size()) == g * points) {
		for (int i = 0; i < g * points; i++) {
			px[(parity * g * points + i) * 4 + 3] = ss_through[i];
		}
	}
	if (!positions_valid) {
		// Both halves the same: no motion.
		memcpy(px + ((1 - parity) * g * points) * 4, px + (parity * g * points) * 4, sizeof(float) * 4 * g * points);
	}
	guide_image->set_data(points, g * guide_rows, false, Image::FORMAT_RGBAF, bytes);
	guide_texture->update(guide_image);
	float *w = instance_data.ptrw();
	const int strands = instance_data.size() / FLOATS_PER_STRAND;
	for (int s = 0; s < strands; s++) {
		w[s * FLOATS_PER_STRAND + 19] = float(parity);
	}
	RenderingServer::get_singleton()->multimesh_set_buffer(multimesh->get_rid(), instance_data);
	// Decision 0418: the strands drawn by FellowStrands, this frame's half of the guides' texture with them.
	if (strands_mode || strands_cast >= 0) {
		_apply_render_mode();
	}
	if (strands_drawn) {
		// (Catmull-Rom overshoots the points a little; the strands lie between their guides)
		strands_aabb = g > 0 ? AABB(bmin, bmax - bmin).grow(0.02f + root_width * 0.001f * width_scale + frizz * 1.5f) : AABB();
		_send_strand_frame();
	}
	last_upload_usec = OS::get_singleton()->get_ticks_usec() - t0;
	global_stats.upload_usec += last_upload_usec;
}

void FellowHair3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			registry.push_back(this);
			_rebuild();
			set_process_internal(!Engine::get_singleton()->is_editor_hint());
			set_notify_transform(Engine::get_singleton()->is_editor_hint());
		} break;
		case NOTIFICATION_EXIT_TREE: {
			registry.erase(this);
			set_process_internal(false);
			if (strands_drawn) {
				strands_drawn = false;
				RenderingServer::get_singleton()->call_on_render_thread(callable_mp_static(&FellowHair3D::_rt_strands_free).bind(strands_id));
			}
		} break;
		case NOTIFICATION_VISIBILITY_CHANGED: {
			if (strands_drawn) {
				_send_strand_frame();
			}
		} break;
		case NOTIFICATION_INTERNAL_PROCESS: {
			const uint64_t frame = Engine::get_singleton()->get_process_frames();
			if (frame != group_frame) {
				group_frame = frame;
				_group_process(get_process_delta_time());
			}
		} break;
		case NOTIFICATION_TRANSFORM_CHANGED: {
			if (Engine::get_singleton()->is_editor_hint() && built) {
				_reset_positions(); // the editor shows the styled shape where the node is
				_upload();
			}
		} break;
	}
}

AABB FellowHair3D::get_aabb() const {
	if (_shaped() && built) {
		return shaped_aabb.grow(0.05f).merge(AABB(scalp_center - Vector3(1, 1, 1) * scalp_radius, Vector3(2, 2, 2) * scalp_radius));
	}
	const float r = scalp_radius + length * 1.2f;
	return AABB(scalp_center - Vector3(r, r, r), Vector3(r, r, r) * 2.0f);
}

PackedStringArray FellowHair3D::get_configuration_warnings() const {
	PackedStringArray warnings = GeometryInstance3D::get_configuration_warnings();
	if (is_inside_tree() && built && guide_root.size() < 3) {
		warnings.push_back(RTR("Fewer than three guides fit on the scalp: widen Coverage or narrow Forehead Angle."));
	}
	// Decision 0418.
	if (render_mode == RENDER_MODE_STRANDS) {
		// (the Mobile renderer draws them too from milestone 382; Compatibility, milestone 431, draws ribbons with the
		// strands' coverage, blended)
		if (!FellowWarnings::compatibility() && is_inside_tree() && get_viewport() && (get_viewport()->get_msaa_3d() != Viewport::MSAA_DISABLED || get_viewport()->is_using_xr())) {
			warnings.push_back(RTR("Render Mode Strands is not drawn with the viewport's 3D MSAA or in XR: the hair is drawn as ribbons."));
		}
	}
	return warnings;
}

Dictionary FellowHair3D::get_stats() const {
	Dictionary d;
	d["guides"] = int(guide_root.size());
	d["points"] = points;
	d["strands"] = int(instance_data.size() / FLOATS_PER_STRAND);
	d["simulate_usec"] = int64_t(last_simulate_usec);
	d["upload_usec"] = int64_t(last_upload_usec);
	d["visible_strands"] = visible_strands < 0 ? int(instance_data.size() / FLOATS_PER_STRAND) : visible_strands; // milestone 125
	d["width_scale"] = width_scale;
	d["simulated"] = simulated; // the last frame (not beyond simulation_distance, simulating on)
	d["self_shadow_usec"] = int64_t(last_self_shadow_usec); // decision 0268: the last upload's
	d["self_shadow_lit"] = self_shadow_lit; // a directional light found
	d["self_shadow_min"] = last_self_shadow_min; // the least and the mean share of the light a guide's point got
	d["self_shadow_mean"] = last_self_shadow_mean;
	d["strands_drawn"] = strands_drawn; // decision 0418: drawn by the strand rasterizer
	return d;
}

// Every hair node's work since the last reset (milestone 126).
Dictionary FellowHair3D::get_global_stats() {
	Dictionary d;
	d["frames"] = int64_t(global_stats.frames);
	d["group_usec"] = int64_t(global_stats.group_usec);
	d["simulate_usec"] = int64_t(global_stats.simulate_usec);
	d["upload_usec"] = int64_t(global_stats.upload_usec);
	d["simulated"] = int64_t(global_stats.simulated);
	d["self_shadow_usec"] = int64_t(global_stats.self_shadow_usec); // decision 0268
	return d;
}

void FellowHair3D::reset_global_stats() {
	global_stats = GlobalStats();
}

PackedVector3Array FellowHair3D::get_guide_points(int p_guide) const {
	PackedVector3Array out;
	if (p_guide < 0 || p_guide >= int(guide_root.size())) {
		return out;
	}
	const Transform3D xf = is_inside_tree() ? get_global_transform() : Transform3D();
	for (int k = 0; k < points; k++) {
		out.push_back(positions_valid && x.size() == rest.size() ? x[p_guide * points + k] : xf.xform(rest[p_guide * points + k]));
	}
	return out;
}

// Milestone 125: the scalp mesh's faces the roots go on (its painted ones), with their areas' running sum.
bool FellowHair3D::_scalp_mesh_triangles() {
	scalp_tris.clear();
	scalp_cdf.clear();
	if (scalp_mesh.is_null()) {
		return false;
	}
	float total = 0.0f;
	for (int s = 0; s < scalp_mesh->get_surface_count(); s++) {
		if (scalp_mesh->surface_get_primitive_type(s) != Mesh::PRIMITIVE_TRIANGLES) {
			continue;
		}
		const Array arrays = scalp_mesh->surface_get_arrays(s);
		const PackedVector3Array verts = arrays[Mesh::ARRAY_VERTEX];
		const PackedVector3Array normals = arrays[Mesh::ARRAY_NORMAL];
		const PackedColorArray colors = arrays[Mesh::ARRAY_COLOR];
		const PackedInt32Array indices = arrays[Mesh::ARRAY_INDEX];
		const int count = indices.is_empty() ? verts.size() : indices.size();
		for (int i = 0; i + 2 < count; i += 3) {
			const int ia = indices.is_empty() ? i : indices[i];
			const int ib = indices.is_empty() ? i + 1 : indices[i + 1];
			const int ic = indices.is_empty() ? i + 2 : indices[i + 2];
			if (ia >= verts.size() || ib >= verts.size() || ic >= verts.size()) {
				continue;
			}
			if (colors.size() == verts.size() && (colors[ia].r < 0.5f || colors[ib].r < 0.5f || colors[ic].r < 0.5f)) {
				continue; // not painted (all three of its vertices)
			}
			ScalpTri tri;
			tri.a = verts[ia];
			tri.b = verts[ib];
			tri.c = verts[ic];
			// Godot's front faces are clockwise: the outward normal is (c - a) × (b - a).
			const Vector3 face = (tri.c - tri.a).cross(tri.b - tri.a);
			tri.area = face.length() * 0.5f;
			if (tri.area <= 1e-12f) {
				continue;
			}
			const Vector3 fn = face.normalized();
			const bool has_normals = normals.size() == verts.size();
			tri.na = has_normals ? normals[ia] : fn;
			tri.nb = has_normals ? normals[ib] : fn;
			tri.nc = has_normals ? normals[ic] : fn;
			total += tri.area;
			scalp_tris.push_back(tri);
			scalp_cdf.push_back(total);
		}
	}
	return !scalp_tris.is_empty();
}

// A random point on the painted faces (by area), and the mesh's normal there.
void FellowHair3D::_scalp_mesh_sample(RandomPCG &p_rng, Vector3 &r_position, Vector3 &r_normal) const {
	const float u = p_rng.randf() * scalp_cdf[scalp_cdf.size() - 1];
	uint32_t lo = 0;
	uint32_t hi = scalp_cdf.size() - 1;
	while (lo < hi) {
		const uint32_t mid = (lo + hi) / 2;
		if (scalp_cdf[mid] < u) {
			lo = mid + 1;
		} else {
			hi = mid;
		}
	}
	const ScalpTri &tri = scalp_tris[lo];
	const float r1 = Math::sqrt(p_rng.randf());
	const float r2 = p_rng.randf();
	const float wa = 1.0f - r1;
	const float wb = r1 * (1.0f - r2);
	const float wc = r1 * r2;
	r_position = tri.a * wa + tri.b * wb + tri.c * wc;
	r_normal = (tri.na * wa + tri.nb * wb + tri.nc * wc).normalized();
}

// Milestone 125: the strands drawn by the camera's distance — all within lod_distance, then a share falling with the
// square of the distance (the strands' screen size), at least min_strand_share; the drawn ones wider in proportion so
// that the hair's coverage stays (the roots are in random order: any first share covers the scalp).
void FellowHair3D::_update_lod() {
	const int total = int(instance_data.size() / FLOATS_PER_STRAND);
	int visible = total;
	if (lod_distance > 0.0f && total > 0) {
		const Camera3D *camera = get_viewport() ? get_viewport()->get_camera_3d() : nullptr;
		if (camera && camera->get_projection() == Camera3D::PROJECTION_PERSPECTIVE) {
			// The distance at which the hair would look this size through Godot's default 75-degree view: a zoomed
			// camera's far hair keeps its strands.
			const float zoom = Math::tan(Math::deg_to_rad(camera->get_fov()) * 0.5f) / Math::tan(Math::deg_to_rad(75.0f) * 0.5f);
			const float d = camera->get_global_position().distance_to(get_global_position()) * zoom;
			const float share = d > lod_distance ? MAX(min_strand_share, (lod_distance * lod_distance) / (d * d)) : 1.0f;
			visible = CLAMP(int(Math::round(float(total) * share)), 1, total);
		}
	}
	if (visible == visible_strands) {
		return;
	}
	visible_strands = visible;
	width_scale = total > 0 ? float(total) / float(visible) : 1.0f;
	_apply_visible_count();
	if (material.is_valid()) {
		material->set_shader_parameter("width_scale", width_scale);
	}
}

// ------------------------------------------------------------------ decision 0418: the strand rasterizer

// Milestone 431 (decision 0589): Render Mode Strands where there is no strand rasterizer (the Compatibility renderer,
// no compute shaders): the ribbons drawn with the strands' coverage and blended, not dithered.
bool FellowHair3D::_blended_ribbons() const {
	return render_mode == RENDER_MODE_STRANDS && FellowWarnings::compatibility();
}

bool FellowHair3D::_strands_active() const {
	// (Forward+, and from milestone 382 the Mobile renderer: decision 0539)
	const String method = OS::get_singleton()->get_current_rendering_method();
	if (render_mode != RENDER_MODE_STRANDS || (method != "forward_plus" && method != "mobile")) {
		return false;
	}
	// (FellowStrands draws without MSAA and into a single view, as the gas volumes)
	const Viewport *viewport = get_viewport();
	return !viewport || (viewport->get_msaa_3d() == Viewport::MSAA_DISABLED && !viewport->is_using_xr());
}

void FellowHair3D::_apply_visible_count() {
	if (multimesh.is_null()) {
		return;
	}
	const int total = int(instance_data.size() / FLOATS_PER_STRAND);
	int count = (visible_strands < 0 || visible_strands >= total) ? -1 : visible_strands;
	if (strands_drawn && get_cast_shadows_setting() == SHADOW_CASTING_SETTING_OFF) {
		count = 0; // (the ribbons neither drawn nor casting)
	}
	multimesh->set_visible_instance_count(count);
}

// The strands to FellowStrands, or back to the ribbons; the ribbons only casting shadows while the strands are drawn.
void FellowHair3D::_apply_render_mode() {
	const bool active = built && is_inside_tree() && _strands_active();
	if (active && !strands_drawn) {
		strands_drawn = true;
		_send_strands();
	} else if (!active && strands_drawn) {
		strands_drawn = false;
		RenderingServer::get_singleton()->call_on_render_thread(callable_mp_static(&FellowHair3D::_rt_strands_free).bind(strands_id));
	}
	// (GeometryInstance3D gives the instance its setting when it is set: the node's own setting watched too)
	const int setting = int(get_cast_shadows_setting());
	int cast = setting;
	if (strands_drawn && cast != SHADOW_CASTING_SETTING_OFF) {
		cast = SHADOW_CASTING_SETTING_SHADOWS_ONLY;
	}
	if (cast != strands_cast || setting != strands_cast_setting) {
		strands_cast = cast;
		strands_cast_setting = setting;
		RenderingServer::get_singleton()->instance_geometry_set_cast_shadows_setting(get_instance(), RSE::ShadowCastingSetting(cast));
		_apply_visible_count();
	}
}

// The strands' guides, weights, seeds and length shares (fellow_strands.glsl's Strands: two vec4 a strand).
void FellowHair3D::_send_strands() {
	const int strands = int(instance_data.size() / FLOATS_PER_STRAND);
	PackedByteArray bytes;
	bytes.resize(int64_t(strands) * 32);
	float *o = reinterpret_cast<float *>(bytes.ptrw());
	const float *w = instance_data.ptr();
	for (int s = 0; s < strands; s++) {
		const float *i = w + s * FLOATS_PER_STRAND;
		float *d = o + s * 8;
		d[0] = i[16]; // the first guide
		d[1] = i[12]; // the second, the third
		d[2] = i[13];
		d[3] = i[14]; // their weights
		d[4] = i[15];
		d[5] = i[17]; // the seed
		d[6] = i[18]; // the length's share
		d[7] = 0.0f;
	}
	RenderingServer::get_singleton()->call_on_render_thread(callable_mp_static(&FellowHair3D::_rt_strands).bind(strands_id, bytes));
}

// This frame's parameters: the guides' texture and its half, the strands drawn, the look (the ribbons' material's).
void FellowHair3D::_send_strand_frame() {
	if (!built || guide_texture.is_null()) {
		return;
	}
	RendererRD::FellowStrands::SetUBO u;
	memset(&u, 0, sizeof(u));
	const int g = int(guide_root.size());
	const int total = int(instance_data.size() / FLOATS_PER_STRAND);
	u.info[0] = g;
	u.info[1] = points;
	u.info[2] = parity * g;
	u.info[3] = visible_strands < 0 ? total : MIN(visible_strands, total);
	u.info2[0] = STRIP_SEGMENTS;
	u.info2[1] = ((self_shadow > 0.0f && self_shadow_point) ? 1 : 0) | (guide_rows == 3 ? 2 : 0) | (shading == SHADING_FIBRES ? 4 : 0); // (2: decision 0613's colours, 4: 0614's fibres)
	if (shading == SHADING_FIBRES) {
		const Vector3 centre = get_global_transform().xform(scalp_center);
		u.grass_wind[0] = centre.x; // (decision 0614: for hair, the scalp's centre, world)
		u.grass_wind[1] = centre.y;
		u.grass_wind[2] = centre.z;
		u.grass_shape[0] = fibre_roughness; // (the fibres' longitudinal roughness and cuticle tilt, radians)
		u.grass_shape[1] = 0.035f;
	}
	u.info2[2] = (1 - parity) * g; // the last frame's half (the same as this one's without motion)
	u.widths[0] = root_width * 0.001f;
	u.widths[1] = tip_width * 0.001f;
	u.widths[2] = width_scale;
	u.widths[3] = frizz_frequency; // (decision 0482)
	const Color rc = root_color.srgb_to_linear(); // (the material's colours are source_color)
	const Color tc = tip_color.srgb_to_linear();
	u.root_color[0] = rc.r;
	u.root_color[1] = rc.g;
	u.root_color[2] = rc.b;
	u.root_color[3] = color_variation;
	u.tip_color[0] = tc.r;
	u.tip_color[1] = tc.g;
	u.tip_color[2] = tc.b;
	u.tip_color[3] = root_occlusion;
	u.spec[0] = specular_shift;
	u.spec[1] = specular_strength;
	u.spec[2] = specular_sharpness;
	u.spec[3] = transmission;
	u.shade[0] = 0.45f; // the material's layer_occlusion
	u.shade[1] = self_shadow;
	u.shade[2] = clump; // (decision 0482)
	u.shade[3] = frizz;
	u.self_shadow_dir[0] = self_shadow_dir.x;
	u.self_shadow_dir[1] = self_shadow_dir.y;
	u.self_shadow_dir[2] = self_shadow_dir.z;
	PackedByteArray params;
	params.resize(sizeof(u));
	memcpy(params.ptrw(), &u, sizeof(u));
	RenderingServer::get_singleton()->call_on_render_thread(callable_mp_static(&FellowHair3D::_rt_strand_frame).bind(strands_id, guide_texture->get_rid(), params, strands_aabb, is_visible_in_tree(), get_layer_mask()));
}

void FellowHair3D::_rt_strands(uint32_t p_id, PackedByteArray p_strands) {
	if (RendererRD::FellowStrands *fs = RendererRD::FellowStrands::get_singleton()) {
		fs->set_strands(p_id, p_strands);
	}
}

void FellowHair3D::_rt_strand_frame(uint32_t p_id, RID p_guides, PackedByteArray p_params, AABB p_aabb, bool p_visible, uint32_t p_layers) {
	RendererRD::FellowStrands *fs = RendererRD::FellowStrands::get_singleton_if_exists();
	if (!fs || p_params.size() != int64_t(sizeof(RendererRD::FellowStrands::SetUBO))) {
		return;
	}
	RendererRD::FellowStrands::SetUBO u;
	memcpy(&u, p_params.ptr(), sizeof(u));
	fs->set_frame(p_id, p_guides, u, p_aabb, p_visible, p_layers);
}

void FellowHair3D::_rt_strands_free(uint32_t p_id) {
	if (RendererRD::FellowStrands *fs = RendererRD::FellowStrands::get_singleton_if_exists()) {
		fs->free_set(p_id);
	}
}

void FellowHair3D::set_render_mode(RenderMode p_mode) {
	if (render_mode == p_mode) {
		return;
	}
	render_mode = p_mode;
	_update_shader(); // (milestone 431: Compatibility's strands are blended ribbons)
	if (built) {
		_upload();
	}
	update_configuration_warnings();
}

void FellowHair3D::set_scalp_mesh(const Ref<Mesh> &p_mesh) {
	scalp_mesh = p_mesh;
	_rebuild();
}

// A guide's styled shape where the node is now (global): the simulated points' targets.
PackedVector3Array FellowHair3D::get_guide_rest_points(int p_guide) const {
	PackedVector3Array out;
	if (p_guide < 0 || p_guide >= int(guide_root.size())) {
		return out;
	}
	const Transform3D xf = is_inside_tree() ? get_global_transform() : Transform3D();
	for (int k = 0; k < points; k++) {
		out.push_back(xf.xform(rest[p_guide * points + k]));
	}
	return out;
}

void FellowHair3D::set_hold_distance(float p_distance) {
	hold_distance = MAX(0.0f, p_distance);
	_update_hold();
}

// Milestone 286: each guide's points from the root on while their styled shape lies within hold_distance of the scalp's
// sphere, held (1); the next three fading to free (0).
void FellowHair3D::_update_hold() {
	hold.clear();
	if (hold_distance <= 0.0f || points < 2 || rest.size() != guide_root.size() * uint32_t(points)) {
		return;
	}
	const int g = int(guide_root.size());
	hold.resize(g * points);
	const float reach = scalp_radius + hold_distance;
	for (int i = 0; i < g; i++) {
		int last = 0; // the last point held
		while (last + 1 < points && rest[i * points + last + 1].distance_to(scalp_center) <= reach) {
			last++;
		}
		for (int k = 0; k < points; k++) {
			hold[i * points + k] = k <= last ? 1.0f : MAX(0.0f, 1.0f - float(k - last) / 3.0f);
		}
	}
}

#define FELLOW_HAIR_REBUILD_SETTER(m_name, m_type, m_value) \
	void FellowHair3D::set_##m_name(m_type p_value) { \
		m_name = m_value; \
		_rebuild(); \
	}
#define FELLOW_HAIR_LOOK_SETTER(m_name, m_type, m_value) \
	void FellowHair3D::set_##m_name(m_type p_value) { \
		m_name = m_value; \
		_update_material(); \
	}

FELLOW_HAIR_REBUILD_SETTER(scalp_radius, float, MAX(0.001f, p_value))
FELLOW_HAIR_REBUILD_SETTER(scalp_center, const Vector3 &, p_value)
FELLOW_HAIR_REBUILD_SETTER(coverage, float, CLAMP(p_value, 1.0f, 180.0f))
FELLOW_HAIR_REBUILD_SETTER(forehead_angle, float, CLAMP(p_value, 0.0f, 180.0f))
FELLOW_HAIR_REBUILD_SETTER(guide_count, int, CLAMP(p_value, 3, 4096))
FELLOW_HAIR_REBUILD_SETTER(strand_count, int, CLAMP(p_value, 0, 200000))
FELLOW_HAIR_REBUILD_SETTER(segments, int, CLAMP(p_value, 2, 64))
FELLOW_HAIR_REBUILD_SETTER(length, float, MAX(0.001f, p_value))
FELLOW_HAIR_REBUILD_SETTER(length_variation, float, CLAMP(p_value, 0.0f, 0.95f))
FELLOW_HAIR_REBUILD_SETTER(curl, float, MAX(0.0f, p_value))
FELLOW_HAIR_REBUILD_SETTER(curl_frequency, float, MAX(0.0f, p_value))
FELLOW_HAIR_REBUILD_SETTER(spread, float, CLAMP(p_value, 0.0f, 1.0f))
FELLOW_HAIR_REBUILD_SETTER(seed, int, p_value)
FELLOW_HAIR_LOOK_SETTER(root_width, float, MAX(0.001f, p_value))
FELLOW_HAIR_LOOK_SETTER(tip_width, float, MAX(0.001f, p_value))
FELLOW_HAIR_LOOK_SETTER(root_color, const Color &, p_value)
FELLOW_HAIR_LOOK_SETTER(tip_color, const Color &, p_value)
FELLOW_HAIR_LOOK_SETTER(color_variation, float, CLAMP(p_value, 0.0f, 1.0f))
FELLOW_HAIR_LOOK_SETTER(specular_shift, float, CLAMP(p_value, -1.0f, 1.0f))
FELLOW_HAIR_LOOK_SETTER(specular_strength, float, MAX(0.0f, p_value))
FELLOW_HAIR_LOOK_SETTER(specular_sharpness, float, MAX(1.0f, p_value))
FELLOW_HAIR_LOOK_SETTER(transmission, float, MAX(0.0f, p_value))
FELLOW_HAIR_LOOK_SETTER(root_occlusion, float, CLAMP(p_value, 0.0f, 1.0f))
FELLOW_HAIR_LOOK_SETTER(clump, float, CLAMP(p_value, 0.0f, 1.0f))
FELLOW_HAIR_LOOK_SETTER(frizz, float, CLAMP(p_value, 0.0f, 0.1f))
FELLOW_HAIR_LOOK_SETTER(frizz_frequency, float, CLAMP(p_value, 0.0f, 50.0f))

void FellowHair3D::set_guide_shapes(const PackedVector3Array &p_points) {
	guide_shapes = p_points;
	_rebuild();
}

void FellowHair3D::set_shading(Shading p_shading) {
	shading = CLAMP(int(p_shading), 0, 1); // (sent with the strands' next frame)
}

void FellowHair3D::set_fibre_roughness(float p_roughness) {
	fibre_roughness = CLAMP(p_roughness, 0.05f, 1.0f);
}

void FellowHair3D::set_guide_colors(const PackedColorArray &p_colors) {
	guide_colors = p_colors;
	_rebuild();
}

void FellowHair3D::set_guide_shape_points(int p_points) {
	guide_shape_points = MAX(0, p_points);
	_rebuild();
}

void FellowHair3D::set_self_shadow(float p_self_shadow) {
	const float v = CLAMP(p_self_shadow, 0.0f, 1.0f);
	const bool switched = (v > 0.0f) != (self_shadow > 0.0f);
	self_shadow = v;
	if (switched) {
		_update_shader();
		if (built && Engine::get_singleton()->is_editor_hint()) {
			_upload(); // the points' shares written (or 1 again); in a game, the next frame's upload
		}
	} else {
		_update_material();
	}
}

void FellowHair3D::set_self_shadow_density(float p_density) {
	self_shadow_density = MAX(0.0f, p_density);
	if (built && self_shadow > 0.0f && Engine::get_singleton()->is_editor_hint()) {
		_upload();
	}
}

void FellowHair3D::set_self_shadow_light(const NodePath &p_light) {
	self_shadow_light = p_light;
	self_shadow_light_id = ObjectID();
	self_shadow_search_frame = 0;
}

void FellowHair3D::set_simulating(bool p_simulating) {
	simulating = p_simulating;
	if (!simulating) {
		reset();
	}
}

void FellowHair3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("reset"), &FellowHair3D::reset);
	ClassDB::bind_method(D_METHOD("get_stats"), &FellowHair3D::get_stats);
	ClassDB::bind_method(D_METHOD("get_guide_points", "guide"), &FellowHair3D::get_guide_points);
	ClassDB::bind_method(D_METHOD("get_guide_rest_points", "guide"), &FellowHair3D::get_guide_rest_points);
	ClassDB::bind_method(D_METHOD("get_point_count"), &FellowHair3D::get_point_count);
	ClassDB::bind_static_method("FellowHair3D", D_METHOD("get_global_stats"), &FellowHair3D::get_global_stats);
	ClassDB::bind_static_method("FellowHair3D", D_METHOD("reset_global_stats"), &FellowHair3D::reset_global_stats);
	ClassDB::bind_method(D_METHOD("set_scalp_mesh", "mesh"), &FellowHair3D::set_scalp_mesh);
	ClassDB::bind_method(D_METHOD("get_scalp_mesh"), &FellowHair3D::get_scalp_mesh);
	ClassDB::bind_method(D_METHOD("set_guide_shapes", "points"), &FellowHair3D::set_guide_shapes);
	ClassDB::bind_method(D_METHOD("get_guide_shapes"), &FellowHair3D::get_guide_shapes);
	ClassDB::bind_method(D_METHOD("set_shading", "shading"), &FellowHair3D::set_shading);
	ClassDB::bind_method(D_METHOD("get_shading"), &FellowHair3D::get_shading);
	ClassDB::bind_method(D_METHOD("set_fibre_roughness", "roughness"), &FellowHair3D::set_fibre_roughness);
	ClassDB::bind_method(D_METHOD("get_fibre_roughness"), &FellowHair3D::get_fibre_roughness);
	ClassDB::bind_method(D_METHOD("set_guide_colors", "colors"), &FellowHair3D::set_guide_colors);
	ClassDB::bind_method(D_METHOD("get_guide_colors"), &FellowHair3D::get_guide_colors);
	ClassDB::bind_method(D_METHOD("set_guide_shape_points", "points"), &FellowHair3D::set_guide_shape_points);
	ClassDB::bind_method(D_METHOD("get_guide_shape_points"), &FellowHair3D::get_guide_shape_points);
	ClassDB::bind_method(D_METHOD("set_lod_distance", "distance"), &FellowHair3D::set_lod_distance);
	ClassDB::bind_method(D_METHOD("get_lod_distance"), &FellowHair3D::get_lod_distance);
	ClassDB::bind_method(D_METHOD("set_min_strand_share", "share"), &FellowHair3D::set_min_strand_share);
	ClassDB::bind_method(D_METHOD("get_min_strand_share"), &FellowHair3D::get_min_strand_share);
	ClassDB::bind_method(D_METHOD("set_simulation_distance", "distance"), &FellowHair3D::set_simulation_distance);
	ClassDB::bind_method(D_METHOD("get_simulation_distance"), &FellowHair3D::get_simulation_distance);

#define FELLOW_HAIR_BIND(m_name, m_getter) \
	ClassDB::bind_method(D_METHOD("set_" #m_name, "value"), &FellowHair3D::set_##m_name); \
	ClassDB::bind_method(D_METHOD(#m_getter), &FellowHair3D::m_getter);
	FELLOW_HAIR_BIND(scalp_radius, get_scalp_radius)
	FELLOW_HAIR_BIND(scalp_center, get_scalp_center)
	FELLOW_HAIR_BIND(coverage, get_coverage)
	FELLOW_HAIR_BIND(forehead_angle, get_forehead_angle)
	FELLOW_HAIR_BIND(guide_count, get_guide_count)
	FELLOW_HAIR_BIND(strand_count, get_strand_count)
	FELLOW_HAIR_BIND(segments, get_segments)
	FELLOW_HAIR_BIND(length, get_length)
	FELLOW_HAIR_BIND(length_variation, get_length_variation)
	FELLOW_HAIR_BIND(curl, get_curl)
	FELLOW_HAIR_BIND(curl_frequency, get_curl_frequency)
	FELLOW_HAIR_BIND(spread, get_spread)
	FELLOW_HAIR_BIND(seed, get_seed)
	FELLOW_HAIR_BIND(simulating, is_simulating)
	FELLOW_HAIR_BIND(stiffness, get_stiffness)
	FELLOW_HAIR_BIND(hold_distance, get_hold_distance)
	FELLOW_HAIR_BIND(damping, get_damping)
	FELLOW_HAIR_BIND(gravity_scale, get_gravity_scale)
	FELLOW_HAIR_BIND(wind_scale, get_wind_scale)
	FELLOW_HAIR_BIND(drag, get_drag)
	FELLOW_HAIR_BIND(collision_margin, get_collision_margin)
	FELLOW_HAIR_BIND(colliders, get_colliders)
	FELLOW_HAIR_BIND(substeps, get_substeps)
	FELLOW_HAIR_BIND(root_width, get_root_width)
	FELLOW_HAIR_BIND(tip_width, get_tip_width)
	FELLOW_HAIR_BIND(root_color, get_root_color)
	FELLOW_HAIR_BIND(tip_color, get_tip_color)
	FELLOW_HAIR_BIND(color_variation, get_color_variation)
	FELLOW_HAIR_BIND(specular_shift, get_specular_shift)
	FELLOW_HAIR_BIND(clump, get_clump)
	FELLOW_HAIR_BIND(frizz, get_frizz)
	FELLOW_HAIR_BIND(frizz_frequency, get_frizz_frequency)
	FELLOW_HAIR_BIND(specular_strength, get_specular_strength)
	FELLOW_HAIR_BIND(specular_sharpness, get_specular_sharpness)
	FELLOW_HAIR_BIND(transmission, get_transmission)
	FELLOW_HAIR_BIND(root_occlusion, get_root_occlusion)
	FELLOW_HAIR_BIND(self_shadow, get_self_shadow)
	FELLOW_HAIR_BIND(self_shadow_density, get_self_shadow_density)
	FELLOW_HAIR_BIND(self_shadow_light, get_self_shadow_light)
	FELLOW_HAIR_BIND(render_mode, get_render_mode)
#undef FELLOW_HAIR_BIND

	ADD_GROUP("Scalp", "");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "scalp_radius", PROPERTY_HINT_RANGE, "0.01,1,0.001,or_greater,suffix:m"), "set_scalp_radius", "get_scalp_radius");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "scalp_center", PROPERTY_HINT_NONE, "suffix:m"), "set_scalp_center", "get_scalp_center");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "coverage", PROPERTY_HINT_RANGE, "1,180,0.1,degrees"), "set_coverage", "get_coverage");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "forehead_angle", PROPERTY_HINT_RANGE, "0,180,0.1,degrees"), "set_forehead_angle", "get_forehead_angle");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "scalp_mesh", PROPERTY_HINT_RESOURCE_TYPE, "Mesh"), "set_scalp_mesh", "get_scalp_mesh");
	ADD_GROUP("Strands", "");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "guide_count", PROPERTY_HINT_RANGE, "3,1024,1,or_greater"), "set_guide_count", "get_guide_count");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_VECTOR3_ARRAY, "guide_shapes"), "set_guide_shapes", "get_guide_shapes");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "guide_shape_points", PROPERTY_HINT_RANGE, "0,256,1,or_greater"), "set_guide_shape_points", "get_guide_shape_points");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_COLOR_ARRAY, "guide_colors"), "set_guide_colors", "get_guide_colors");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "shading", PROPERTY_HINT_ENUM, "Kajiya-Kay,Fibres"), "set_shading", "get_shading");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "fibre_roughness", PROPERTY_HINT_RANGE, "0.05,1,0.01"), "set_fibre_roughness", "get_fibre_roughness");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "strand_count", PROPERTY_HINT_RANGE, "0,50000,1,or_greater"), "set_strand_count", "get_strand_count");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "segments", PROPERTY_HINT_RANGE, "2,64,1"), "set_segments", "get_segments");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "length", PROPERTY_HINT_RANGE, "0.01,2,0.001,or_greater,suffix:m"), "set_length", "get_length");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "length_variation", PROPERTY_HINT_RANGE, "0,0.95,0.01"), "set_length_variation", "get_length_variation");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "curl", PROPERTY_HINT_RANGE, "0,0.05,0.0005,or_greater,suffix:m"), "set_curl", "get_curl");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "curl_frequency", PROPERTY_HINT_RANGE, "0,100,0.1,or_greater"), "set_curl_frequency", "get_curl_frequency");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "spread", PROPERTY_HINT_RANGE, "0,1,0.01"), "set_spread", "get_spread");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "clump", PROPERTY_HINT_RANGE, "0,1,0.01"), "set_clump", "get_clump");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "frizz", PROPERTY_HINT_RANGE, "0,0.1,0.0005,suffix:m"), "set_frizz", "get_frizz");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "frizz_frequency", PROPERTY_HINT_RANGE, "0,50,0.1"), "set_frizz_frequency", "get_frizz_frequency");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "seed"), "set_seed", "get_seed");
	ADD_GROUP("Motion", "");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "simulating"), "set_simulating", "is_simulating");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "stiffness", PROPERTY_HINT_RANGE, "0,1,0.01"), "set_stiffness", "get_stiffness");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "hold_distance", PROPERTY_HINT_RANGE, "0,0.2,0.001,or_greater,suffix:m"), "set_hold_distance", "get_hold_distance");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "damping", PROPERTY_HINT_RANGE, "0,20,0.01,or_greater"), "set_damping", "get_damping");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "gravity_scale", PROPERTY_HINT_RANGE, "-2,4,0.01"), "set_gravity_scale", "get_gravity_scale");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "wind_scale", PROPERTY_HINT_RANGE, "0,4,0.01"), "set_wind_scale", "get_wind_scale");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "drag", PROPERTY_HINT_RANGE, "0,10,0.01,or_greater"), "set_drag", "get_drag");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "collision_margin", PROPERTY_HINT_RANGE, "0,0.1,0.001,or_greater,suffix:m"), "set_collision_margin", "get_collision_margin");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "colliders", PROPERTY_HINT_ARRAY_TYPE, MAKE_RESOURCE_TYPE_HINT("NodePath")), "set_colliders", "get_colliders");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "substeps", PROPERTY_HINT_RANGE, "1,16,1"), "set_substeps", "get_substeps");
	ADD_GROUP("Level of Detail", "");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "lod_distance", PROPERTY_HINT_RANGE, "0,50,0.1,or_greater,suffix:m"), "set_lod_distance", "get_lod_distance");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "min_strand_share", PROPERTY_HINT_RANGE, "0.001,1,0.001"), "set_min_strand_share", "get_min_strand_share");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "simulation_distance", PROPERTY_HINT_RANGE, "0,500,0.1,or_greater,suffix:m"), "set_simulation_distance", "get_simulation_distance");
	ADD_GROUP("Look", "");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "render_mode", PROPERTY_HINT_ENUM, "Ribbons,Strands"), "set_render_mode", "get_render_mode");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "root_width", PROPERTY_HINT_RANGE, "0.001,5,0.001,or_greater,suffix:mm"), "set_root_width", "get_root_width");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "tip_width", PROPERTY_HINT_RANGE, "0.001,5,0.001,or_greater,suffix:mm"), "set_tip_width", "get_tip_width");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "root_color", PROPERTY_HINT_COLOR_NO_ALPHA), "set_root_color", "get_root_color");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "tip_color", PROPERTY_HINT_COLOR_NO_ALPHA), "set_tip_color", "get_tip_color");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "color_variation", PROPERTY_HINT_RANGE, "0,1,0.01"), "set_color_variation", "get_color_variation");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "specular_shift", PROPERTY_HINT_RANGE, "-1,1,0.01"), "set_specular_shift", "get_specular_shift");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "specular_strength", PROPERTY_HINT_RANGE, "0,4,0.01,or_greater"), "set_specular_strength", "get_specular_strength");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "specular_sharpness", PROPERTY_HINT_RANGE, "1,1000,1"), "set_specular_sharpness", "get_specular_sharpness");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "transmission", PROPERTY_HINT_RANGE, "0,4,0.01"), "set_transmission", "get_transmission");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "root_occlusion", PROPERTY_HINT_RANGE, "0,1,0.01"), "set_root_occlusion", "get_root_occlusion");
	ADD_GROUP("Self Shadow", "");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "self_shadow", PROPERTY_HINT_RANGE, "0,1,0.01"), "set_self_shadow", "get_self_shadow");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "self_shadow_density", PROPERTY_HINT_RANGE, "0,8,0.01,or_greater"), "set_self_shadow_density", "get_self_shadow_density");
	ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "self_shadow_light", PROPERTY_HINT_NODE_PATH_VALID_TYPES, "DirectionalLight3D,OmniLight3D,SpotLight3D"), "set_self_shadow_light", "get_self_shadow_light");

	BIND_ENUM_CONSTANT(RENDER_MODE_RIBBONS);
	BIND_ENUM_CONSTANT(RENDER_MODE_STRANDS);
	BIND_ENUM_CONSTANT(SHADING_KAJIYA_KAY);
	BIND_ENUM_CONSTANT(SHADING_FIBRES);
}
