#[compute]

#version 450

#VERSION_DEFINES

layout(local_size_x = 64, local_size_y = 1, local_size_z = 1) in;

#define MAX_CASCADES 8

layout(set = 0, binding = 1) uniform texture3D sdf_cascades[MAX_CASCADES];
layout(set = 0, binding = 2) uniform sampler linear_sampler;
layout(set = 0, binding = 3) uniform sampler linear_sampler_with_mipmaps;

layout(set = 0, binding = 4, std430) restrict readonly buffer DispatchData {
	uint x;
	uint y;
	uint z;
	uint total_count;
}
dispatch_data;

struct ProcessVoxel {
	uint position; // xyz 7 bit packed, extra 11 bits for neighbors.
	uint albedo; // rgb bits 0-15 albedo, bits 16-21 are normal bits (set if geometry exists toward that side), extra 11 bits for neighbors.
	uint light; // rgbe8985 encoded total saved light, extra 2 bits for neighbors.
	uint light_aniso; // 55555 light anisotropy, extra 2 bits for neighbors.
	//total neighbors: 26
};

#ifdef MODE_PROCESS_STATIC
layout(set = 0, binding = 5, std430) restrict buffer ProcessVoxels {
#else
layout(set = 0, binding = 5, std430) restrict buffer readonly ProcessVoxels {
#endif
	ProcessVoxel data[];
}
process_voxels;

layout(r32ui, set = 0, binding = 6) uniform restrict uimage3D dst_light;
layout(rgba8, set = 0, binding = 7) uniform restrict image3D dst_aniso0;
layout(rg8, set = 0, binding = 8) uniform restrict image3D dst_aniso1;

struct CascadeData {
	vec3 offset; //offset of (0,0,0) in world coordinates
	float to_cell; // 1/bounds * grid_size
	ivec3 probe_world_offset;
	uint pad;
	vec4 pad2;
};

layout(set = 0, binding = 9, std140) uniform Cascades {
	CascadeData data[MAX_CASCADES];
}
cascades;

// FellowEngine (decision 0437): thin covers (FellowGICover3D), at bindings 13 and 14.
#define FELLOW_GI_COVER_BINDING 13
#include "../fellow_gi_cover_inc.glsl"

#define LIGHT_TYPE_DIRECTIONAL 0
#define LIGHT_TYPE_OMNI 1
#define LIGHT_TYPE_SPOT 2
#define LIGHT_TYPE_AREA 3

#include "../area_lights_inc.glsl"

struct Light {
	vec3 color;
	float energy;

	vec3 direction;
	bool has_shadow;

	vec3 position;
	float attenuation;

	uint type;
	float cos_spot_angle;
	float inv_spot_attenuation;
	float radius;

	vec4 area_width;
	vec4 area_height;
	vec4 area_projector_rect;
};

layout(set = 0, binding = 10, std140) buffer restrict readonly Lights {
	Light data[];
}
lights;

layout(set = 0, binding = 11) uniform texture2DArray lightprobe_texture;
layout(set = 0, binding = 12) uniform texture3D occlusion_texture;

layout(set = 1, binding = 0) uniform texture2D area_light_atlas;
// FellowEngine (milestone 317, decision 0469): the decal atlas, where omni and spot lights' projectors are.
layout(set = 1, binding = 1) uniform texture2D fellow_projector_atlas;

#include "../fellow_projector_inc.glsl"

// FellowEngine (milestone 324, decision 0476): a directional light's function (FellowLightFunction3D), repeated.
layout(set = 1, binding = 2) uniform sampler2D fellow_light_function;

layout(push_constant, std430) uniform Params {
	vec3 grid_size;
	uint max_cascades;

	uint cascade;
	uint light_count;
	uint process_offset;
	uint process_increment;

	int probe_axis_size;
	float bounce_feedback;
	float y_mult;
	bool use_occlusion;

	uint fellow_flags; // FellowEngine (milestone 328): bit 0, a cell's bounce light only from the probes it sees
	float fellow_vis_share; // (bit 0) the share of its probes' weight a face's light is divided by at least
	uint fellow_pad1;
	uint fellow_pad2;
}
params;

vec2 octahedron_wrap(vec2 v) {
	vec2 signVal;
	signVal.x = v.x >= 0.0 ? 1.0 : -1.0;
	signVal.y = v.y >= 0.0 ? 1.0 : -1.0;
	return (1.0 - abs(v.yx)) * signVal;
}

vec2 octahedron_encode(vec3 n) {
	// https://twitter.com/Stubbesaurus/status/937994790553227264
	n /= (abs(n.x) + abs(n.y) + abs(n.z));
	n.xy = n.z >= 0.0 ? n.xy : octahedron_wrap(n.xy);
	n.xy = n.xy * 0.5 + 0.5;
	return n.xy;
}

float get_omni_attenuation(float distance, float inv_range, float decay) {
	float nd = distance * inv_range;
	nd *= nd;
	nd *= nd; // nd^4
	nd = max(1.0 - nd, 0.0);
	nd *= nd; // nd^2
	return nd * pow(max(distance, 0.0001), -decay);
}

void compute_area_light(uint index, vec3 position, out float attenuation, out vec3 light_vec, out float light_distance, out vec3 texture_color) {
	vec3 area_width = lights.data[index].area_width.xyz;
	vec3 area_height = lights.data[index].area_height.xyz;
	vec3 area_direction = lights.data[index].direction;
	float a_len = length(area_width);
	float b_len = length(area_height);
	vec3 area_width_norm = normalize(area_width);
	vec3 area_height_norm = normalize(area_height);
	float a_half_len = a_len / 2.0;
	float b_half_len = b_len / 2.0;
	vec3 light_center = lights.data[index].position;
	vec3 light_to_vert = position - light_center;
	vec3 pos_local_to_light = vec3(dot(light_to_vert, area_width_norm), dot(light_to_vert, area_height_norm), dot(light_to_vert, -area_direction)); // position in LIGHT SPACE
	vec3 closest_point_local_to_light = vec3(clamp(pos_local_to_light.x, -a_half_len, a_half_len), clamp(pos_local_to_light.y, -b_half_len, b_half_len), 0.0); // LIGHT SPACE
	float inv_center_range = lights.data[index].inv_spot_attenuation;
	vec3 closest_point_on_light = light_center + closest_point_local_to_light.x * area_width_norm + closest_point_local_to_light.y * area_height_norm; // VIEW SPACE
	vec3 light_rel_vec = closest_point_on_light - position;
	light_distance = length(light_rel_vec);
	light_vec = light_rel_vec / light_distance;
	float EPSILON = 1e-4f;
	if (light_distance < EPSILON) {
		light_vec = area_direction;
	}
	float max_mipmap = lights.data[index].cos_spot_angle;

	if (light_distance * inv_center_range >= 1.0) { // position in range
		attenuation = 0.0;
		return;
	}

	vec3 h_area_width = area_width / 2.0;
	vec3 h_area_height = area_height / 2.0;
	vec3 light_points[4];
	light_points[0] = lights.data[index].position - h_area_width - h_area_height - position;
	light_points[1] = lights.data[index].position + h_area_width - h_area_height - position;
	light_points[2] = lights.data[index].position + h_area_width + h_area_height - position;
	light_points[3] = lights.data[index].position - h_area_width + h_area_height - position;

	attenuation = get_omni_attenuation(light_distance, 1.0 / lights.data[index].radius, lights.data[index].attenuation - 2.0);
	float ltc_diffuse = 0.0;
	vec3 normal = light_vec;
	ltc_evaluate_diff(normal, light_points, lights.data[index].area_projector_rect, max_mipmap, area_light_atlas, linear_sampler_with_mipmaps, ltc_diffuse, texture_color);
	attenuation *= ltc_diffuse;
}

// FellowEngine (decision 0437): a shadow ray through the cascades as in main(), again (from beyond a thin cover's cloth):
// whether it hit a cell before p_distance (SDFGI's space), where (SDFGI's space) and the size of a cell there.
bool fellow_shadow_march(vec3 p_pos, vec3 p_dir, float p_distance, out vec3 r_hit_pos, out float r_cell) {
	vec3 ray_pos = p_pos;
	vec3 inv_dir = 1.0 / p_dir;
	vec3 pos_to_uvw = 1.0 / params.grid_size;
	float light_distance = p_distance;
	r_hit_pos = vec3(0.0);
	r_cell = 0.0;
	for (uint j = params.cascade; j < params.max_cascades; j++) {
		vec3 pos = (ray_pos - cascades.data[j].offset) * cascades.data[j].to_cell;
		float local_distance = light_distance * cascades.data[j].to_cell;
		if (any(lessThan(pos, vec3(0.0))) || any(greaterThanEqual(pos, params.grid_size))) {
			continue;
		}
		vec3 t0 = -pos * inv_dir;
		vec3 t1 = (params.grid_size - pos) * inv_dir;
		vec3 tmax = max(t0, t1);
		float max_advance = min(min(tmax.x, min(tmax.y, tmax.z)), local_distance);
		float advance = 0.0;
		while (advance < max_advance) {
			vec3 uvw = (pos + p_dir * advance) * pos_to_uvw;
			float distance = texture(sampler3D(sdf_cascades[j], linear_sampler), uvw).r * 255.0 - 1.0;
			if (distance < 0.001) {
				r_hit_pos = (pos + p_dir * advance) / cascades.data[j].to_cell + cascades.data[j].offset;
				r_cell = 1.0 / cascades.data[j].to_cell;
				return true;
			}
			advance += distance;
		}
		if (advance >= local_distance) {
			return false;
		}
		pos += p_dir * max_advance;
		ray_pos = pos / cascades.data[j].to_cell + cascades.data[j].offset;
		light_distance -= max_advance / cascades.data[j].to_cell;
	}
	return false;
}

// FellowEngine (milestone 328, decision 0480): whether the probe at p_probe (this cascade's cells) is seen from p_from,
// the empty cell in front of the face that takes the light: the distance field marched from there to a cell short of the
// probe; a cell of the field's (a wall, a board) on the way hides it. With walls thinner than a cell, a small room's cells
// otherwise take their bounce light from probes outside it (the room 1.6 m between probes): a closet of boards lit as the
// open air. Marched from the face's own cell instead, the surface's next cells (sampled between solid and empty) hid every
// probe within 30 degrees of the surface.
bool fellow_probe_seen(vec3 p_from, vec3 p_probe) {
	// A probe inside a solid (a slab, a wall) is seen by no face (decision 0447's test: its rays see both sides).
	if (texture(sampler3D(sdf_cascades[params.cascade], linear_sampler), p_probe / params.grid_size).r * 255.0 - 1.0 < 0.05) {
		return false;
	}
	vec3 d = p_probe - p_from;
	float len = length(d);
	if (len <= 1.0) {
		return true;
	}
	vec3 dir = d / len;
	float t = 0.5;
	for (int s = 0; s < 24; s++) {
		if (t >= len - 1.0) {
			return true;
		}
		float dist = texture(sampler3D(sdf_cascades[params.cascade], linear_sampler), (p_from + dir * t) / params.grid_size).r * 255.0 - 1.0;
		if (dist < 0.001) {
			return false;
		}
		t += max(dist, 0.25);
	}
	return true;
}

void main() {
	uint voxel_index = uint(gl_GlobalInvocationID.x);

	//used for skipping voxels every N frames
	if (params.process_increment > 1) {
		voxel_index *= params.process_increment;
		voxel_index += params.process_offset;
	}

	if (voxel_index >= dispatch_data.total_count) {
		return;
	}

	uint voxel_position = process_voxels.data[voxel_index].position;

	//keep for storing to texture
	ivec3 positioni = ivec3((uvec3(voxel_position, voxel_position, voxel_position) >> uvec3(0, 7, 14)) & uvec3(0x7F));

	vec3 position = vec3(positioni) + vec3(0.5);
	position /= cascades.data[params.cascade].to_cell;
	position += cascades.data[params.cascade].offset;

	uint voxel_albedo = process_voxels.data[voxel_index].albedo;

	vec3 albedo = vec3(uvec3(voxel_albedo >> 10, voxel_albedo >> 5, voxel_albedo) & uvec3(0x1F)) / float(0x1F);
	vec3 light_accum[6] = vec3[](vec3(0.0), vec3(0.0), vec3(0.0), vec3(0.0), vec3(0.0), vec3(0.0));
	uint valid_aniso = (voxel_albedo >> 15) & 0x3F;

	const vec3 aniso_dir[6] = vec3[](
			vec3(1, 0, 0),
			vec3(0, 1, 0),
			vec3(0, 0, 1),
			vec3(-1, 0, 0),
			vec3(0, -1, 0),
			vec3(0, 0, -1));

	// Add indirect light first, in order to save computation resources
#ifdef MODE_PROCESS_DYNAMIC
	if (params.bounce_feedback > 0.001) {
		vec3 feedback = (params.bounce_feedback < 1.0) ? (albedo * params.bounce_feedback) : mix(albedo, vec3(1.0), params.bounce_feedback - 1.0);
		vec3 pos = (vec3(positioni) + vec3(0.5)) * float(params.probe_axis_size - 1) / params.grid_size;
		ivec3 probe_base_pos = ivec3(pos);

		float weight_accum[6] = float[](0, 0, 0, 0, 0, 0);
		float fellow_weight_all[6] = float[](0, 0, 0, 0, 0, 0); // (milestone 328: the probes' weight, seen or not)

		ivec3 tex_pos = ivec3(probe_base_pos.xy, int(params.cascade));
		tex_pos.x += probe_base_pos.z * int(params.probe_axis_size);

		tex_pos.xy = tex_pos.xy * (OCT_SIZE + 2) + ivec2(1);

		vec3 base_tex_posf = vec3(tex_pos);
		vec2 tex_pixel_size = 1.0 / vec2(ivec2((OCT_SIZE + 2) * params.probe_axis_size * params.probe_axis_size, (OCT_SIZE + 2) * params.probe_axis_size));
		vec3 probe_uv_offset = vec3(ivec3(OCT_SIZE + 2, OCT_SIZE + 2, (OCT_SIZE + 2) * params.probe_axis_size)) * tex_pixel_size.xyx;

		for (uint j = 0; j < 8; j++) {
			ivec3 offset = (ivec3(j) >> ivec3(0, 1, 2)) & ivec3(1, 1, 1);
			ivec3 probe_posi = probe_base_pos;
			probe_posi += offset;

			// Compute weight

			vec3 probe_pos = vec3(probe_posi);
			vec3 probe_to_pos = pos - probe_pos;
			vec3 probe_dir = normalize(-probe_to_pos);
			// Milestone 328 (decision 0480): a probe a face does not see gives it no bounce light.
			vec3 fellow_probe_cell = probe_pos * params.grid_size / float(params.probe_axis_size - 1);

			// Compute lightprobe texture position

			vec3 trilinear = vec3(1.0) - abs(probe_to_pos);

			for (uint k = 0; k < 6; k++) {
				if (bool(valid_aniso & (1 << k))) {
					vec3 n = aniso_dir[k];
					float weight = trilinear.x * trilinear.y * trilinear.z * max(0, dot(n, probe_dir));

					if (weight > 0.0 && params.use_occlusion) {
						ivec3 occ_indexv = abs((cascades.data[params.cascade].probe_world_offset + probe_posi) & ivec3(1, 1, 1)) * ivec3(1, 2, 4);
						vec4 occ_mask = mix(vec4(0.0), vec4(1.0), equal(ivec4(occ_indexv.x | occ_indexv.y), ivec4(0, 1, 2, 3)));

						vec3 occ_pos = (vec3(positioni) + aniso_dir[k] + vec3(0.5)) / params.grid_size;
						occ_pos.z += float(params.cascade);
						if (occ_indexv.z != 0) { //z bit is on, means index is >=4, so make it switch to the other half of textures
							occ_pos.x += 1.0;
						}
						occ_pos *= vec3(0.5, 1.0, 1.0 / float(params.max_cascades)); //renormalize
						float occlusion = dot(textureLod(sampler3D(occlusion_texture, linear_sampler), occ_pos, 0.0), occ_mask);

						weight *= occlusion;
					}

					if (weight > 0.0 && (params.fellow_flags & 1u) != 0u) {
						fellow_weight_all[k] += weight;
						if (!fellow_probe_seen(vec3(positioni) + vec3(0.5) + n, fellow_probe_cell)) {
							weight = 0.0;
						}
					}

					if (weight > 0.0) {
						vec3 tex_posf = base_tex_posf + vec3(octahedron_encode(n) * float(OCT_SIZE), 0.0);
						tex_posf.xy *= tex_pixel_size;

						vec3 pos_uvw = tex_posf;
						pos_uvw.xy += vec2(offset.xy) * probe_uv_offset.xy;
						pos_uvw.x += float(offset.z) * probe_uv_offset.z;
						vec3 indirect_light = textureLod(sampler2DArray(lightprobe_texture, linear_sampler), pos_uvw, 0.0).rgb;

						light_accum[k] += indirect_light * weight;
						weight_accum[k] += weight;
					}
				}
			}
		}

		for (uint k = 0; k < 6; k++) {
			if (weight_accum[k] > 0.0) {
				// (milestone 328: a face that sees less than fellow_vis_share of its probes' weight takes that share of
				// their light; the probes it sees through a doorway are not the light of the room it is in)
				light_accum[k] /= (params.fellow_flags & 1u) != 0u ? max(weight_accum[k], params.fellow_vis_share * fellow_weight_all[k]) : weight_accum[k];
				light_accum[k] *= feedback;
			}
		}
	}

#endif

	{
		uint rgbe = process_voxels.data[voxel_index].light;

		//read rgbe8985
		float r = float((rgbe & 0xff) << 1);
		float g = float((rgbe >> 8) & 0x1ff);
		float b = float(((rgbe >> 17) & 0xff) << 1);
		float e = float((rgbe >> 25) & 0x1F);
		float m = pow(2.0, e - 15.0 - 9.0);

		vec3 l = vec3(r, g, b) * m;

		uint aniso = process_voxels.data[voxel_index].light_aniso;
		for (uint i = 0; i < 6; i++) {
			float strength = ((aniso >> (i * 5)) & 0x1F) / float(0x1F);
			light_accum[i] += l * strength;
		}
	}

	// Raytrace light

	vec3 pos_to_uvw = 1.0 / params.grid_size;
	vec3 uvw_ofs = pos_to_uvw * 0.5;

	for (uint i = 0; i < params.light_count; i++) {
		float attenuation = 1.0;
		vec3 direction;
		float light_distance = 1e20;
		vec3 texture_color = vec3(1.0);

		switch (lights.data[i].type) {
			case LIGHT_TYPE_DIRECTIONAL: {
				direction = -lights.data[i].direction;
				if (lights.data[i].area_projector_rect.x > 0.0) {
					// Milestone 324: the light's function at the cell's place on the light's plane, at the mip whose texels
					// are the cell's size.
					vec2 lf_uv = vec2(dot(position, lights.data[i].area_width.xyz) + lights.data[i].area_width.w, dot(position, lights.data[i].area_height.xyz) + lights.data[i].area_height.w);
					float texels_per_cell = max(length(lights.data[i].area_width.xyz), length(lights.data[i].area_height.xyz)) * float(textureSize(fellow_light_function, 0).x) / cascades.data[params.cascade].to_cell;
					texture_color = mix(vec3(1.0), textureLod(fellow_light_function, lf_uv, max(log2(texels_per_cell), 0.0)).rgb, lights.data[i].area_projector_rect.x);
				}
			} break;
			case LIGHT_TYPE_OMNI: {
				vec3 rel_vec = lights.data[i].position - position;
				direction = normalize(rel_vec);
				light_distance = length(rel_vec);
				rel_vec.y /= params.y_mult;
				attenuation = get_omni_attenuation(light_distance, 1.0 / lights.data[i].radius, lights.data[i].attenuation);
				if (lights.data[i].area_height.w > 0.5) {
					// Milestone 317: the light's projector (rel_vec unscaled: the world's).
					texture_color = fellow_gi_projector(-rel_vec, lights.data[i].area_width, lights.data[i].area_height, lights.data[i].area_projector_rect, fellow_projector_atlas, linear_sampler);
				}

			} break;
			case LIGHT_TYPE_SPOT: {
				vec3 rel_vec = lights.data[i].position - position;
				direction = normalize(rel_vec);
				light_distance = length(rel_vec);
				rel_vec.y /= params.y_mult;
				attenuation = get_omni_attenuation(light_distance, 1.0 / lights.data[i].radius, lights.data[i].attenuation);

				float cos_spot_angle = lights.data[i].cos_spot_angle;
				float cos_angle = dot(-direction, lights.data[i].direction);

				if (cos_angle < cos_spot_angle) {
					continue;
				}

				float scos = max(cos_angle, cos_spot_angle);
				float spot_rim = max(0.0001, (1.0 - scos) / (1.0 - cos_spot_angle));
				attenuation *= 1.0 - pow(spot_rim, lights.data[i].inv_spot_attenuation);
				if (lights.data[i].area_height.w > 0.5) {
					// Milestone 317: the light's projector.
					texture_color = fellow_gi_projector(-rel_vec, lights.data[i].area_width, lights.data[i].area_height, lights.data[i].area_projector_rect, fellow_projector_atlas, linear_sampler);
				}
			} break;
			case LIGHT_TYPE_AREA: {
				float EPSILON = 1e-7f;
				vec3 area_width = lights.data[i].area_width.xyz;
				vec3 area_height = lights.data[i].area_height.xyz;
				if (dot(area_width, area_width) < EPSILON || dot(area_height, area_height) < EPSILON) {
					continue; // area is 0
				}
				if (dot(lights.data[i].direction, position - lights.data[i].position) <= 0) {
					continue; // position is behind light
				}
				compute_area_light(i, position, attenuation, direction, light_distance, texture_color);
			} break;
		}

		if (attenuation < 0.001) {
			continue;
		}

		bool hit = false;

		vec3 ray_pos = position;
		vec3 ray_dir = direction;
		vec3 inv_dir = 1.0 / ray_dir;
		float fellow_light_distance = light_distance; // FellowEngine (decision 0437)

		//this is how to properly bias outgoing rays
		float cell_size = 1.0 / cascades.data[params.cascade].to_cell;
		ray_pos += sign(direction) * cell_size * 0.48; // go almost to the box edge but remain inside
		ray_pos += ray_dir * 0.4 * cell_size; //apply a small bias from there
		vec3 fellow_ray_from = ray_pos; // FellowEngine (decision 0437)
		vec3 fellow_hit_pos = vec3(0.0);
		float fellow_hit_cell = 0.0;

		for (uint j = params.cascade; j < params.max_cascades; j++) {
			//convert to local bounds
			vec3 pos = ray_pos - cascades.data[j].offset;
			pos *= cascades.data[j].to_cell;
			float local_distance = light_distance * cascades.data[j].to_cell;

			if (any(lessThan(pos, vec3(0.0))) || any(greaterThanEqual(pos, params.grid_size))) {
				continue; //already past bounds for this cascade, goto next
			}

			//find maximum advance distance (until reaching bounds)
			vec3 t0 = -pos * inv_dir;
			vec3 t1 = (params.grid_size - pos) * inv_dir;
			vec3 tmax = max(t0, t1);
			float max_advance = min(tmax.x, min(tmax.y, tmax.z));

			max_advance = min(local_distance, max_advance);

			float advance = 0.0;
			float occlusion = 1.0;

			while (advance < max_advance) {
				//read how much to advance from SDF
				vec3 uvw = (pos + ray_dir * advance) * pos_to_uvw;

				float distance = texture(sampler3D(sdf_cascades[j], linear_sampler), uvw).r * 255.0 - 1.0;
				if (distance < 0.001) {
					//consider hit
					hit = true;
					fellow_hit_pos = uvw * params.grid_size / cascades.data[j].to_cell + cascades.data[j].offset; // FellowEngine (0437)
					fellow_hit_cell = 1.0 / cascades.data[j].to_cell;
					break;
				}

				occlusion = min(occlusion, distance);

				advance += distance;
			}

			if (hit) {
				attenuation *= occlusion;
				break;
			}

			if (advance >= local_distance) {
				break; //past light distance, abandon search
			}
			//change ray origin to collision with bounds
			pos += ray_dir * max_advance;
			pos /= cascades.data[j].to_cell;
			pos += cascades.data[j].offset;
			light_distance -= max_advance / cascades.data[j].to_cell;
			ray_pos = pos;
		}

		// FellowEngine (decision 0437): a shadow ray that ended on a thin cover's cloth (FellowGICover3D) lets the light
		// through for the share the cover's mask leaves open where it crosses, and goes on from beyond the cloth's cells.
		if (hit && fellow_gi_covers.count.x > 0u) {
			vec3 to_w = vec3(1.0, 1.0 / params.y_mult, 1.0);
			vec3 from_w = fellow_ray_from * to_w;
			float k = length(direction * to_w); // world metres per metre of SDFGI's space along the ray
			vec3 dir_w = direction * to_w / k;
			uvec2 passed = fellow_gi_covers_holding(from_w, 2.0 / cascades.data[params.cascade].to_cell);
			for (int pass = 0; pass < 5 && hit; pass++) {
				float cover;
				float exit_t;
				int c = fellow_gi_cover_hit(from_w, dir_w, fellow_hit_pos * to_w, 2.0 * fellow_hit_cell, passed, linear_sampler, cover, exit_t);
				if (c < 0) {
					break;
				}
				attenuation *= 1.0 - cover;
				if (attenuation < 0.001) {
					break;
				}
				passed = fellow_gi_cover_pass(passed, uint(c));
				float base = max(exit_t / k, distance(fellow_ray_from, fellow_hit_pos)) + fellow_hit_cell;
				hit = base < fellow_light_distance && fellow_shadow_march(fellow_ray_from + direction * base, direction, fellow_light_distance - base, fellow_hit_pos, fellow_hit_cell);
			}
		}

		if (!hit) {
			vec3 light = albedo * lights.data[i].color.rgb * texture_color * lights.data[i].energy * attenuation;

			for (int j = 0; j < 6; j++) {
				if (bool(valid_aniso & (1 << j))) {
					light_accum[j] += max(0.0, dot(aniso_dir[j], direction)) * light;
				}
			}
		}
	}

	// Store the light in the light texture

	float lumas[6];
	vec3 light_total = vec3(0);

	for (int i = 0; i < 6; i++) {
		light_total += light_accum[i];
		lumas[i] = max(light_accum[i].r, max(light_accum[i].g, light_accum[i].b));
	}

	float luma_total = max(light_total.r, max(light_total.g, light_total.b));

	uint light_total_rgbe;

	{
		//compress to RGBE9995 to save space

		const float pow2to9 = 512.0f;
		const float B = 15.0f;
		const float N = 9.0f;
		const float LN2 = 0.6931471805599453094172321215;

		float cRed = clamp(light_total.r, 0.0, 65408.0);
		float cGreen = clamp(light_total.g, 0.0, 65408.0);
		float cBlue = clamp(light_total.b, 0.0, 65408.0);

		float cMax = max(cRed, max(cGreen, cBlue));

		float expp = max(-B - 1.0f, floor(log(cMax) / LN2)) + 1.0f + B;

		float sMax = floor((cMax / pow(2.0f, expp - B - N)) + 0.5f);

		float exps = expp + 1.0f;

		if (0.0 <= sMax && sMax < pow2to9) {
			exps = expp;
		}

		float sRed = floor((cRed / pow(2.0f, exps - B - N)) + 0.5f);
		float sGreen = floor((cGreen / pow(2.0f, exps - B - N)) + 0.5f);
		float sBlue = floor((cBlue / pow(2.0f, exps - B - N)) + 0.5f);
#ifdef MODE_PROCESS_STATIC
		//since its self-save, use RGBE8985
		light_total_rgbe = ((uint(sRed) & 0x1FF) >> 1) | ((uint(sGreen) & 0x1FF) << 8) | (((uint(sBlue) & 0x1FF) >> 1) << 17) | ((uint(exps) & 0x1F) << 25);

#else
		light_total_rgbe = (uint(sRed) & 0x1FF) | ((uint(sGreen) & 0x1FF) << 9) | ((uint(sBlue) & 0x1FF) << 18) | ((uint(exps) & 0x1F) << 27);
#endif
	}

#ifdef MODE_PROCESS_DYNAMIC

	vec4 aniso0;
	aniso0.r = lumas[0] / luma_total;
	aniso0.g = lumas[1] / luma_total;
	aniso0.b = lumas[2] / luma_total;
	aniso0.a = lumas[3] / luma_total;

	vec2 aniso1;
	aniso1.r = lumas[4] / luma_total;
	aniso1.g = lumas[5] / luma_total;
#ifdef FELLOW_ANISO_UNLIT_ZERO
	// FellowEngine (decision 0440): an unlit cell's shares are 0 / 0, which a driver stores in a UNORM image as 0 or as 1.
	if (!(luma_total > 0.0)) {
		aniso0 = vec4(0.0);
		aniso1 = vec2(0.0);
	}
#endif

	//save to 3D textures
	imageStore(dst_aniso0, positioni, aniso0);
	imageStore(dst_aniso1, positioni, vec4(aniso1, 0.0, 0.0));
	imageStore(dst_light, positioni, uvec4(light_total_rgbe));

	//also fill neighbors, so light interpolation during the indirect pass works

	//recover the neighbor list from the leftover bits
	uint neighbors = (voxel_albedo >> 21) | ((voxel_position >> 21) << 11) | ((process_voxels.data[voxel_index].light >> 30) << 22) | ((process_voxels.data[voxel_index].light_aniso >> 30) << 24);

	const uint max_neighbours = 26;
	const ivec3 neighbour_positions[max_neighbours] = ivec3[](
			ivec3(-1, -1, -1),
			ivec3(-1, -1, 0),
			ivec3(-1, -1, 1),
			ivec3(-1, 0, -1),
			ivec3(-1, 0, 0),
			ivec3(-1, 0, 1),
			ivec3(-1, 1, -1),
			ivec3(-1, 1, 0),
			ivec3(-1, 1, 1),
			ivec3(0, -1, -1),
			ivec3(0, -1, 0),
			ivec3(0, -1, 1),
			ivec3(0, 0, -1),
			ivec3(0, 0, 1),
			ivec3(0, 1, -1),
			ivec3(0, 1, 0),
			ivec3(0, 1, 1),
			ivec3(1, -1, -1),
			ivec3(1, -1, 0),
			ivec3(1, -1, 1),
			ivec3(1, 0, -1),
			ivec3(1, 0, 0),
			ivec3(1, 0, 1),
			ivec3(1, 1, -1),
			ivec3(1, 1, 0),
			ivec3(1, 1, 1));

	for (uint i = 0; i < max_neighbours; i++) {
		if (bool(neighbors & (1 << i))) {
			ivec3 neighbour_pos = positioni + neighbour_positions[i];
			imageStore(dst_light, neighbour_pos, uvec4(light_total_rgbe));
			imageStore(dst_aniso0, neighbour_pos, aniso0);
			imageStore(dst_aniso1, neighbour_pos, vec4(aniso1, 0.0, 0.0));
		}
	}

#endif

#ifdef MODE_PROCESS_STATIC

	//save back the anisotropic

	uint light = process_voxels.data[voxel_index].light & (3 << 30);
	light |= light_total_rgbe;
	process_voxels.data[voxel_index].light = light; //replace

	uint light_aniso = process_voxels.data[voxel_index].light_aniso & (3 << 30);
	for (int i = 0; i < 6; i++) {
		light_aniso |= min(31, uint((lumas[i] / luma_total) * 31.0)) << (i * 5);
	}

	process_voxels.data[voxel_index].light_aniso = light_aniso;

#endif
}
