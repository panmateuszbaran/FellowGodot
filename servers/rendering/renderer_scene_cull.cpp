/**************************************************************************/
/*  renderer_scene_cull.cpp                                               */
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

#include "renderer_scene_cull.h"

#include "core/config/engine.h"
#include "core/config/project_settings.h"
#include "core/math/geometry_3d.h"
#include "core/object/callable_mp.h"
#include "core/object/worker_thread_pool.h"
#include "core/os/os.h"
#include "servers/rendering/fellow_depth_fit.h"
#include "servers/rendering/fellow_gi_follow.h"
#include "servers/rendering/fellow_positional_shadow_cache.h"
#include "servers/rendering/fellow_settings.h"
#include "servers/rendering/fellow_texture_streaming.h"
#include "servers/rendering/rendering_light_culler.h"
#include "servers/rendering/rendering_server.h"
#include "servers/rendering/rendering_server_default.h"

#ifndef XR_DISABLED
#include "servers/xr/xr_interface.h"
#include "servers/xr/xr_server.h"
#endif

//#define DEBUG_CULL_TIME
#ifdef DEBUG_CULL_TIME
#include "core/os/os.h"
#endif

/* HALTON SEQUENCE */

#ifndef _3D_DISABLED
static float get_halton_value(int p_index, int p_base) {
	float f = 1;
	float r = 0;
	while (p_index > 0) {
		f = f / static_cast<float>(p_base);
		r = r + f * (p_index % p_base);
		p_index = p_index / p_base;
	}
	return r * 2.0f - 1.0f;
}
#endif // _3D_DISABLED

/* EVENT QUEUING */

void RendererSceneCull::tick() {
	if (_interpolation_data.interpolation_enabled) {
		update_interpolation_tick(true);
	}
}

void RendererSceneCull::pre_draw(bool p_will_draw) {
	if (_interpolation_data.interpolation_enabled) {
		update_interpolation_frame(p_will_draw);
	}
}

/* CAMERA API */

RID RendererSceneCull::camera_allocate() {
	return camera_owner.allocate_rid();
}
void RendererSceneCull::camera_initialize(RID p_rid) {
	camera_owner.initialize_rid(p_rid);
}

void RendererSceneCull::camera_set_perspective(RID p_camera, float p_fovy_degrees, float p_z_near, float p_z_far) {
	Camera *camera = camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);
	camera->type = Camera::PERSPECTIVE;
	camera->fov = p_fovy_degrees;
	camera->znear = p_z_near;
	camera->zfar = p_z_far;
}

void RendererSceneCull::camera_set_orthogonal(RID p_camera, float p_size, float p_z_near, float p_z_far) {
	Camera *camera = camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);
	camera->type = Camera::ORTHOGONAL;
	camera->size = p_size;
	camera->znear = p_z_near;
	camera->zfar = p_z_far;
}

void RendererSceneCull::camera_set_frustum(RID p_camera, float p_size, Vector2 p_offset, float p_z_near, float p_z_far) {
	Camera *camera = camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);
	camera->type = Camera::FRUSTUM;
	camera->size = p_size;
	camera->offset = p_offset;
	camera->znear = p_z_near;
	camera->zfar = p_z_far;
}

void RendererSceneCull::camera_set_transform(RID p_camera, const Transform3D &p_transform) {
	Camera *camera = camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);

	camera->transform = p_transform.orthonormalized();
}

void RendererSceneCull::camera_set_cull_mask(RID p_camera, uint32_t p_layers) {
	Camera *camera = camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);

	camera->visible_layers = p_layers;
}

void RendererSceneCull::camera_set_environment(RID p_camera, RID p_env) {
	Camera *camera = camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);
	camera->env = p_env;
}

void RendererSceneCull::camera_set_camera_attributes(RID p_camera, RID p_attributes) {
	Camera *camera = camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);
	camera->attributes = p_attributes;
}

void RendererSceneCull::camera_set_compositor(RID p_camera, RID p_compositor) {
	Camera *camera = camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);
	camera->compositor = p_compositor;
}

void RendererSceneCull::camera_set_use_vertical_aspect(RID p_camera, bool p_enable) {
	Camera *camera = camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);
	camera->vaspect = p_enable;
}

bool RendererSceneCull::is_camera(RID p_camera) const {
	return camera_owner.owns(p_camera);
}

/* OCCLUDER API */

RID RendererSceneCull::occluder_allocate() {
	return RendererSceneOcclusionCull::get_singleton()->occluder_allocate();
}

void RendererSceneCull::occluder_initialize(RID p_rid) {
	RendererSceneOcclusionCull::get_singleton()->occluder_initialize(p_rid);
}

void RendererSceneCull::occluder_set_mesh(RID p_occluder, const PackedVector3Array &p_vertices, const PackedInt32Array &p_indices) {
	RendererSceneOcclusionCull::get_singleton()->occluder_set_mesh(p_occluder, p_vertices, p_indices);
}

/* SCENARIO API */

void RendererSceneCull::_instance_pair(Instance *p_A, Instance *p_B) {
	RendererSceneCull *self = (RendererSceneCull *)singleton;
	Instance *A = p_A;
	Instance *B = p_B;

	//instance indices are designed so greater always contains lesser
	if (A->base_type > B->base_type) {
		SWAP(A, B); //lesser always first
	}

	if (B->base_type == RSE::INSTANCE_LIGHT && ((1 << A->base_type) & RSE::INSTANCE_GEOMETRY_MASK)) {
		InstanceLightData *light = static_cast<InstanceLightData *>(B->base_data);
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(A->base_data);

		if (!(light->cull_mask & A->layer_mask)) {
			// Early return if the object's layer mask doesn't match the light's cull mask.
			return;
		}

		geom->lights.insert(B);
		light->geometries.insert(A);

		if (geom->can_cast_shadows) {
			light->make_shadow_dirty();
		}

		if (A->scenario && A->array_index >= 0) {
			InstanceData &idata = A->scenario->instance_data[A->array_index];
			idata.flags |= InstanceData::FLAG_GEOM_LIGHTING_DIRTY;
		}

		if (light->uses_projector) {
			geom->projector_count++;
			if (geom->projector_count == 1) {
				InstanceData &idata = A->scenario->instance_data[A->array_index];
				idata.flags |= InstanceData::FLAG_GEOM_PROJECTOR_SOFTSHADOW_DIRTY;
			}
		}

		if (light->uses_softshadow) {
			geom->softshadow_count++;
			if (geom->softshadow_count == 1) {
				InstanceData &idata = A->scenario->instance_data[A->array_index];
				idata.flags |= InstanceData::FLAG_GEOM_PROJECTOR_SOFTSHADOW_DIRTY;
			}
		}

	} else if (self->geometry_instance_pair_mask & (1 << RSE::INSTANCE_REFLECTION_PROBE) && B->base_type == RSE::INSTANCE_REFLECTION_PROBE && ((1 << A->base_type) & RSE::INSTANCE_GEOMETRY_MASK)) {
		if (!(A->layer_mask & RSG::light_storage->reflection_probe_get_reflection_mask(B->base))) {
			// Early return if the object's layer mask doesn't match the reflection mask.
			return;
		}

		InstanceReflectionProbeData *reflection_probe = static_cast<InstanceReflectionProbeData *>(B->base_data);
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(A->base_data);

		geom->reflection_probes.insert(B);
		reflection_probe->geometries.insert(A);

		if (A->scenario && A->array_index >= 0) {
			InstanceData &idata = A->scenario->instance_data[A->array_index];
			idata.flags |= InstanceData::FLAG_GEOM_REFLECTION_DIRTY;
		}

	} else if (self->geometry_instance_pair_mask & (1 << RSE::INSTANCE_DECAL) && B->base_type == RSE::INSTANCE_DECAL && ((1 << A->base_type) & RSE::INSTANCE_GEOMETRY_MASK)) {
		InstanceDecalData *decal = static_cast<InstanceDecalData *>(B->base_data);
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(A->base_data);

		if (!(decal->cull_mask & A->layer_mask)) {
			// Early return if the object's layer mask doesn't match the decal's cull mask.
			return;
		}

		geom->decals.insert(B);
		decal->geometries.insert(A);

		if (A->scenario && A->array_index >= 0) {
			InstanceData &idata = A->scenario->instance_data[A->array_index];
			idata.flags |= InstanceData::FLAG_GEOM_DECAL_DIRTY;
		}

	} else if (B->base_type == RSE::INSTANCE_LIGHTMAP && ((1 << A->base_type) & RSE::INSTANCE_GEOMETRY_MASK)) {
		InstanceLightmapData *lightmap_data = static_cast<InstanceLightmapData *>(B->base_data);
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(A->base_data);

		if (A->dynamic_gi) {
			geom->lightmap_captures.insert(B);
			lightmap_data->geometries.insert(A);

			if (A->scenario && A->array_index >= 0) {
				InstanceData &idata = A->scenario->instance_data[A->array_index];
				idata.flags |= InstanceData::FLAG_LIGHTMAP_CAPTURE;
			}
			((RendererSceneCull *)self)->_instance_queue_update(A, false, false); //need to update capture
		}

	} else if (self->geometry_instance_pair_mask & (1 << RSE::INSTANCE_VOXEL_GI) && B->base_type == RSE::INSTANCE_VOXEL_GI && ((1 << A->base_type) & RSE::INSTANCE_GEOMETRY_MASK)) {
		InstanceVoxelGIData *voxel_gi = static_cast<InstanceVoxelGIData *>(B->base_data);
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(A->base_data);

		geom->voxel_gi_instances.insert(B);

		if (A->dynamic_gi) {
			voxel_gi->dynamic_geometries.insert(A);
		} else {
			voxel_gi->geometries.insert(A);
		}

		if (A->scenario && A->array_index >= 0) {
			InstanceData &idata = A->scenario->instance_data[A->array_index];
			idata.flags |= InstanceData::FLAG_GEOM_VOXEL_GI_DIRTY;
		}

	} else if (B->base_type == RSE::INSTANCE_VOXEL_GI && A->base_type == RSE::INSTANCE_LIGHT) {
		InstanceVoxelGIData *voxel_gi = static_cast<InstanceVoxelGIData *>(B->base_data);
		voxel_gi->lights.insert(A);
	} else if (B->base_type == RSE::INSTANCE_PARTICLES_COLLISION && A->base_type == RSE::INSTANCE_PARTICLES) {
		InstanceParticlesCollisionData *collision = static_cast<InstanceParticlesCollisionData *>(B->base_data);

		if ((collision->cull_mask & A->layer_mask)) {
			RSG::particles_storage->particles_add_collision(A->base, collision->instance);
		}
	}
}

void RendererSceneCull::_instance_unpair(Instance *p_A, Instance *p_B) {
	RendererSceneCull *self = singleton;
	Instance *A = p_A;
	Instance *B = p_B;

	//instance indices are designed so greater always contains lesser
	if (A->base_type > B->base_type) {
		SWAP(A, B); //lesser always first
	}

	if (B->base_type == RSE::INSTANCE_LIGHT && ((1 << A->base_type) & RSE::INSTANCE_GEOMETRY_MASK)) {
		InstanceLightData *light = static_cast<InstanceLightData *>(B->base_data);
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(A->base_data);

		if (!(light->cull_mask & A->layer_mask)) {
			// Early return if the object's layer mask doesn't match the light's cull mask.
			return;
		}

		geom->lights.erase(B);
		light->geometries.erase(A);

		if (geom->can_cast_shadows) {
			light->make_shadow_dirty();
		}

		if (A->scenario && A->array_index >= 0) {
			InstanceData &idata = A->scenario->instance_data[A->array_index];
			idata.flags |= InstanceData::FLAG_GEOM_LIGHTING_DIRTY;
		}

		if (light->uses_projector) {
#ifdef DEBUG_ENABLED
			if (geom->projector_count == 0) {
				ERR_PRINT("geom->projector_count==0 - BUG!");
			}
#endif
			geom->projector_count--;
			if (geom->projector_count == 0) {
				InstanceData &idata = A->scenario->instance_data[A->array_index];
				idata.flags |= InstanceData::FLAG_GEOM_PROJECTOR_SOFTSHADOW_DIRTY;
			}
		}

		if (light->uses_softshadow) {
#ifdef DEBUG_ENABLED
			if (geom->softshadow_count == 0) {
				ERR_PRINT("geom->softshadow_count==0 - BUG!");
			}
#endif
			geom->softshadow_count--;
			if (geom->softshadow_count == 0) {
				InstanceData &idata = A->scenario->instance_data[A->array_index];
				idata.flags |= InstanceData::FLAG_GEOM_PROJECTOR_SOFTSHADOW_DIRTY;
			}
		}

	} else if (self->geometry_instance_pair_mask & (1 << RSE::INSTANCE_REFLECTION_PROBE) && B->base_type == RSE::INSTANCE_REFLECTION_PROBE && ((1 << A->base_type) & RSE::INSTANCE_GEOMETRY_MASK)) {
		InstanceReflectionProbeData *reflection_probe = static_cast<InstanceReflectionProbeData *>(B->base_data);
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(A->base_data);

		geom->reflection_probes.erase(B);
		reflection_probe->geometries.erase(A);

		if (A->scenario && A->array_index >= 0) {
			InstanceData &idata = A->scenario->instance_data[A->array_index];
			idata.flags |= InstanceData::FLAG_GEOM_REFLECTION_DIRTY;
		}

	} else if (self->geometry_instance_pair_mask & (1 << RSE::INSTANCE_DECAL) && B->base_type == RSE::INSTANCE_DECAL && ((1 << A->base_type) & RSE::INSTANCE_GEOMETRY_MASK)) {
		InstanceDecalData *decal = static_cast<InstanceDecalData *>(B->base_data);
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(A->base_data);

		if (!(decal->cull_mask & A->layer_mask)) {
			// Early return if the object's layer mask doesn't match the decal's cull mask.
			return;
		}

		geom->decals.erase(B);
		decal->geometries.erase(A);

		if (A->scenario && A->array_index >= 0) {
			InstanceData &idata = A->scenario->instance_data[A->array_index];
			idata.flags |= InstanceData::FLAG_GEOM_DECAL_DIRTY;
		}

	} else if (B->base_type == RSE::INSTANCE_LIGHTMAP && ((1 << A->base_type) & RSE::INSTANCE_GEOMETRY_MASK)) {
		InstanceLightmapData *lightmap_data = static_cast<InstanceLightmapData *>(B->base_data);
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(A->base_data);
		if (A->dynamic_gi) {
			geom->lightmap_captures.erase(B);

			if (geom->lightmap_captures.is_empty() && A->scenario && A->array_index >= 0) {
				InstanceData &idata = A->scenario->instance_data[A->array_index];
				idata.flags &= ~InstanceData::FLAG_LIGHTMAP_CAPTURE;
			}

			lightmap_data->geometries.erase(A);
			self->_instance_queue_update(A, false, false); //need to update capture
		}

	} else if (self->geometry_instance_pair_mask & (1 << RSE::INSTANCE_VOXEL_GI) && B->base_type == RSE::INSTANCE_VOXEL_GI && ((1 << A->base_type) & RSE::INSTANCE_GEOMETRY_MASK)) {
		InstanceVoxelGIData *voxel_gi = static_cast<InstanceVoxelGIData *>(B->base_data);
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(A->base_data);

		geom->voxel_gi_instances.erase(B);
		if (A->dynamic_gi) {
			voxel_gi->dynamic_geometries.erase(A);
		} else {
			voxel_gi->geometries.erase(A);
		}

		if (A->scenario && A->array_index >= 0) {
			InstanceData &idata = A->scenario->instance_data[A->array_index];
			idata.flags |= InstanceData::FLAG_GEOM_VOXEL_GI_DIRTY;
		}

	} else if (B->base_type == RSE::INSTANCE_VOXEL_GI && A->base_type == RSE::INSTANCE_LIGHT) {
		InstanceVoxelGIData *voxel_gi = static_cast<InstanceVoxelGIData *>(B->base_data);
		voxel_gi->lights.erase(A);
	} else if (B->base_type == RSE::INSTANCE_PARTICLES_COLLISION && A->base_type == RSE::INSTANCE_PARTICLES) {
		InstanceParticlesCollisionData *collision = static_cast<InstanceParticlesCollisionData *>(B->base_data);

		if ((collision->cull_mask & A->layer_mask)) {
			RSG::particles_storage->particles_remove_collision(A->base, collision->instance);
		}
	}
}

RID RendererSceneCull::scenario_allocate() {
	return scenario_owner.allocate_rid();
}
void RendererSceneCull::scenario_initialize(RID p_rid) {
	scenario_owner.initialize_rid(p_rid);

	Scenario *scenario = scenario_owner.get_or_null(p_rid);
	scenario->self = p_rid;

	scenario->reflection_probe_shadow_atlas = RSG::light_storage->shadow_atlas_create();
	RSG::light_storage->shadow_atlas_set_size(scenario->reflection_probe_shadow_atlas, 1024); //make enough shadows for close distance, don't bother with rest
	RSG::light_storage->shadow_atlas_set_quadrant_subdivision(scenario->reflection_probe_shadow_atlas, 0, 4);
	RSG::light_storage->shadow_atlas_set_quadrant_subdivision(scenario->reflection_probe_shadow_atlas, 1, 4);
	RSG::light_storage->shadow_atlas_set_quadrant_subdivision(scenario->reflection_probe_shadow_atlas, 2, 4);
	RSG::light_storage->shadow_atlas_set_quadrant_subdivision(scenario->reflection_probe_shadow_atlas, 3, 8);

	scenario->reflection_atlas = RSG::light_storage->reflection_atlas_create();

	scenario->instance_aabbs.set_page_pool(&instance_aabb_page_pool);
	scenario->instance_data.set_page_pool(&instance_data_page_pool);
	scenario->instance_visibility.set_page_pool(&instance_visibility_data_page_pool);

	RendererSceneOcclusionCull::get_singleton()->add_scenario(p_rid);
}

void RendererSceneCull::scenario_set_environment(RID p_scenario, RID p_environment) {
	Scenario *scenario = scenario_owner.get_or_null(p_scenario);
	ERR_FAIL_NULL(scenario);
	scenario->environment = p_environment;
}

void RendererSceneCull::scenario_set_camera_attributes(RID p_scenario, RID p_camera_attributes) {
	Scenario *scenario = scenario_owner.get_or_null(p_scenario);
	ERR_FAIL_NULL(scenario);
	scenario->camera_attributes = p_camera_attributes;
}

void RendererSceneCull::scenario_set_compositor(RID p_scenario, RID p_compositor) {
	Scenario *scenario = scenario_owner.get_or_null(p_scenario);
	ERR_FAIL_NULL(scenario);
	scenario->compositor = p_compositor;
}

void RendererSceneCull::scenario_set_fallback_environment(RID p_scenario, RID p_environment) {
	Scenario *scenario = scenario_owner.get_or_null(p_scenario);
	ERR_FAIL_NULL(scenario);
	scenario->fallback_environment = p_environment;
}

void RendererSceneCull::scenario_set_reflection_atlas_size(RID p_scenario, int p_reflection_size, int p_reflection_count) {
	Scenario *scenario = scenario_owner.get_or_null(p_scenario);
	ERR_FAIL_NULL(scenario);
	RSG::light_storage->reflection_atlas_set_size(scenario->reflection_atlas, p_reflection_size, p_reflection_count);
}

bool RendererSceneCull::is_scenario(RID p_scenario) const {
	return scenario_owner.owns(p_scenario);
}

RID RendererSceneCull::scenario_get_environment(RID p_scenario) {
	Scenario *scenario = scenario_owner.get_or_null(p_scenario);
	ERR_FAIL_NULL_V(scenario, RID());
	return scenario->environment;
}

void RendererSceneCull::scenario_remove_viewport_visibility_mask(RID p_scenario, RID p_viewport) {
	Scenario *scenario = scenario_owner.get_or_null(p_scenario);
	ERR_FAIL_NULL(scenario);
	if (!scenario->viewport_visibility_masks.has(p_viewport)) {
		return;
	}

	uint64_t mask = scenario->viewport_visibility_masks[p_viewport];
	scenario->used_viewport_visibility_bits &= ~mask;
	scenario->viewport_visibility_masks.erase(p_viewport);
}

void RendererSceneCull::scenario_add_viewport_visibility_mask(RID p_scenario, RID p_viewport) {
	Scenario *scenario = scenario_owner.get_or_null(p_scenario);
	ERR_FAIL_NULL(scenario);
	ERR_FAIL_COND(scenario->viewport_visibility_masks.has(p_viewport));

	uint64_t new_mask = 1;
	while (new_mask & scenario->used_viewport_visibility_bits) {
		new_mask <<= 1;
	}

	if (new_mask == 0) {
		ERR_PRINT("Only 64 viewports per scenario allowed when using visibility ranges.");
		new_mask = ((uint64_t)1) << 63;
	}

	scenario->viewport_visibility_masks[p_viewport] = new_mask;
	scenario->used_viewport_visibility_bits |= new_mask;
}

/* INSTANCING API */

void RendererSceneCull::_instance_queue_update(Instance *p_instance, bool p_update_aabb, bool p_update_dependencies, bool p_shadow_relevant) const {
	if (p_shadow_relevant) {
		p_instance->fellow_shadow_relevant_update = true; // FellowEngine (decision 0222)
		if (p_instance->fellow_gi_event_frame == 0) {
			// Decision 0397: the first frame drawn with the change: this one while its draw updates the scene (a
			// material's values changed before its render), else the next.
			p_instance->fellow_gi_event_frame = RSG::rasterizer->get_frame_number() + (fellow_in_scene_update ? 0 : 1);
		}
	}
	if (p_update_aabb) {
		p_instance->update_aabb = true;
	}
	if (p_update_dependencies) {
		p_instance->update_dependencies = true;
	}

	if (p_instance->update_item.in_list()) {
		return;
	}

	_instance_update_list.add(&p_instance->update_item);
}

RID RendererSceneCull::instance_allocate() {
	return instance_owner.allocate_rid();
}
void RendererSceneCull::instance_initialize(RID p_rid) {
	instance_owner.initialize_rid(p_rid);
	Instance *instance = instance_owner.get_or_null(p_rid);
	instance->self = p_rid;
	instance->fellow_change_frame = RSG::rasterizer->get_frame_number();
}

void RendererSceneCull::_instance_update_mesh_instance(Instance *p_instance) const {
	bool needs_instance = RSG::mesh_storage->mesh_needs_instance(p_instance->base, p_instance->skeleton.is_valid());
	if (needs_instance != p_instance->mesh_instance.is_valid()) {
		if (needs_instance) {
			p_instance->mesh_instance = RSG::mesh_storage->mesh_instance_create(p_instance->base);

		} else {
			RSG::mesh_storage->mesh_instance_free(p_instance->mesh_instance);
			p_instance->mesh_instance = RID();
		}

		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(p_instance->base_data);
		geom->geometry_instance->set_mesh_instance(p_instance->mesh_instance);

		if (p_instance->scenario && p_instance->array_index >= 0) {
			InstanceData &idata = p_instance->scenario->instance_data[p_instance->array_index];
			if (p_instance->mesh_instance.is_valid()) {
				idata.flags |= InstanceData::FLAG_USES_MESH_INSTANCE;
			} else {
				idata.flags &= ~InstanceData::FLAG_USES_MESH_INSTANCE;
			}
		}
	}

	if (p_instance->mesh_instance.is_valid()) {
		RSG::mesh_storage->mesh_instance_set_skeleton(p_instance->mesh_instance, p_instance->skeleton);
	}
}

void RendererSceneCull::instance_set_base(RID p_instance, RID p_base) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	Scenario *scenario = instance->scenario;

	if (instance->base_type != RSE::INSTANCE_NONE) {
		//free anything related to that base

		if (scenario && instance->indexer_id.is_valid()) {
			_unpair_instance(instance);
		}

		if (instance->mesh_instance.is_valid()) {
			RSG::mesh_storage->mesh_instance_free(instance->mesh_instance);
			instance->mesh_instance = RID();
			// no need to set instance data flag here, as it was freed above
		}

		switch (instance->base_type) {
			case RSE::INSTANCE_MESH:
			case RSE::INSTANCE_MULTIMESH:
			case RSE::INSTANCE_PARTICLES: {
				InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(instance->base_data);
				scene_render->geometry_instance_free(geom->geometry_instance);
			} break;
			case RSE::INSTANCE_LIGHT: {
				InstanceLightData *light = static_cast<InstanceLightData *>(instance->base_data);

				if (scenario && instance->visible && RSG::light_storage->light_get_type(instance->base) != RSE::LIGHT_DIRECTIONAL && light->bake_mode == RSE::LIGHT_BAKE_DYNAMIC) {
					scenario->dynamic_lights.erase(light->instance);
				}

#ifdef DEBUG_ENABLED
				if (light->geometries.size()) {
					ERR_PRINT("BUG, indexing did not unpair geometries from light.");
				}
#endif
				if (scenario && light->D) {
					scenario->directional_lights.erase(light->D);
					light->D = nullptr;
				}
				RSG::light_storage->light_instance_free(light->instance);
			} break;
			case RSE::INSTANCE_PARTICLES_COLLISION: {
				InstanceParticlesCollisionData *collision = static_cast<InstanceParticlesCollisionData *>(instance->base_data);
				RSG::utilities->free(collision->instance);
			} break;
			case RSE::INSTANCE_FOG_VOLUME: {
				InstanceFogVolumeData *volume = static_cast<InstanceFogVolumeData *>(instance->base_data);
				scene_render->free(volume->instance);
			} break;
			case RSE::INSTANCE_VISIBLITY_NOTIFIER: {
				//none
			} break;
			case RSE::INSTANCE_REFLECTION_PROBE: {
				InstanceReflectionProbeData *reflection_probe = static_cast<InstanceReflectionProbeData *>(instance->base_data);
				RSG::light_storage->reflection_probe_instance_free(reflection_probe->instance);
				if (reflection_probe->update_list.in_list()) {
					reflection_probe_render_list.remove(&reflection_probe->update_list);
				}
			} break;
			case RSE::INSTANCE_DECAL: {
				InstanceDecalData *decal = static_cast<InstanceDecalData *>(instance->base_data);
				RSG::texture_storage->decal_instance_free(decal->instance);

			} break;
			case RSE::INSTANCE_LIGHTMAP: {
				InstanceLightmapData *lightmap_data = static_cast<InstanceLightmapData *>(instance->base_data);
				//erase dependencies, since no longer a lightmap
				while (lightmap_data->users.begin()) {
					instance_geometry_set_lightmap((*lightmap_data->users.begin())->self, RID(), Rect2(), 0);
				}
				RSG::light_storage->lightmap_instance_free(lightmap_data->instance);
			} break;
			case RSE::INSTANCE_VOXEL_GI: {
				InstanceVoxelGIData *voxel_gi = static_cast<InstanceVoxelGIData *>(instance->base_data);
#ifdef DEBUG_ENABLED
				if (voxel_gi->geometries.size()) {
					ERR_PRINT("BUG, indexing did not unpair geometries from VoxelGI.");
				}
#endif
#ifdef DEBUG_ENABLED
				if (voxel_gi->lights.size()) {
					ERR_PRINT("BUG, indexing did not unpair lights from VoxelGI.");
				}
#endif
				if (voxel_gi->update_element.in_list()) {
					voxel_gi_update_list.remove(&voxel_gi->update_element);
				}

				scene_render->free(voxel_gi->probe_instance);

			} break;
			case RSE::INSTANCE_OCCLUDER: {
				if (scenario && instance->visible) {
					RendererSceneOcclusionCull::get_singleton()->scenario_remove_instance(instance->scenario->self, p_instance);
				}
			} break;
			default: {
			}
		}

		if (instance->base_data) {
			memdelete(instance->base_data);
			instance->base_data = nullptr;
		}

		instance->materials.clear();
	}

	instance->base_type = RSE::INSTANCE_NONE;
	instance->base = RID();

	if (p_base.is_valid()) {
		instance->base_type = RSG::utilities->get_base_type(p_base);

		// fix up a specific malfunctioning case before the switch, so it can be handled
		if (instance->base_type == RSE::INSTANCE_NONE && RendererSceneOcclusionCull::get_singleton()->is_occluder(p_base)) {
			instance->base_type = RSE::INSTANCE_OCCLUDER;
		}

		switch (instance->base_type) {
			case RSE::INSTANCE_NONE: {
				ERR_PRINT_ONCE("unimplemented base type encountered in renderer scene cull");
				return;
			}
			case RSE::INSTANCE_LIGHT: {
				InstanceLightData *light = memnew(InstanceLightData);

				if (scenario && RSG::light_storage->light_get_type(p_base) == RSE::LIGHT_DIRECTIONAL) {
					light->D = scenario->directional_lights.push_back(instance);
				}

				light->instance = RSG::light_storage->light_instance_create(p_base);

				instance->base_data = light;
			} break;
			case RSE::INSTANCE_MESH:
			case RSE::INSTANCE_MULTIMESH:
			case RSE::INSTANCE_PARTICLES: {
				InstanceGeometryData *geom = memnew(InstanceGeometryData);
				instance->base_data = geom;
				geom->geometry_instance = scene_render->geometry_instance_create(p_base);

				ERR_FAIL_NULL(geom->geometry_instance);

				geom->geometry_instance->set_skeleton(instance->skeleton);
				geom->geometry_instance->set_material_override(instance->material_override);
				geom->geometry_instance->set_material_overlay(instance->material_overlay);
				geom->geometry_instance->set_surface_materials(instance->materials);
				geom->geometry_instance->set_transform(instance->transform, instance->aabb, instance->transformed_aabb);
				geom->geometry_instance->set_layer_mask(instance->layer_mask);
				geom->geometry_instance->set_pivot_data(instance->sorting_offset, instance->use_aabb_center);
				geom->geometry_instance->set_lod_bias(instance->lod_bias);
				geom->geometry_instance->set_fellow_extra_margin(instance->extra_margin);
				geom->geometry_instance->set_fellow_instance_range(instance->fellow_range_begin, instance->fellow_range_end, instance->fellow_vertices_bounded);
				geom->geometry_instance->set_fellow_instance_range_fade(instance->fellow_range_fade);
				geom->geometry_instance->set_fellow_instance_range_margins(instance->fellow_range_begin_margin, instance->fellow_range_end_margin);
				geom->geometry_instance->set_fellow_dither_alpha(instance->fellow_dither_alpha, instance->fellow_dither_other);
				geom->geometry_instance->set_fellow_hlod_proxy(instance->fellow_hlod_role == RenderingServer::FELLOW_HLOD_PROXY, instance->fellow_hlod_role == RenderingServer::FELLOW_HLOD_MEMBER);
				geom->geometry_instance->set_transparency(instance->transparency);
				geom->geometry_instance->set_use_baked_light(instance->baked_light);
				geom->geometry_instance->set_use_dynamic_gi(instance->dynamic_gi);
				geom->geometry_instance->set_use_lightmap(RID(), instance->lightmap_uv_scale, instance->lightmap_slice_index);
				geom->geometry_instance->set_instance_shader_uniforms_offset(instance->instance_uniforms.location());
				geom->geometry_instance->set_cast_double_sided_shadows(instance->cast_shadows == RSE::SHADOW_CASTING_SETTING_DOUBLE_SIDED);
				if (instance->lightmap_sh.size() == 9) {
					geom->geometry_instance->set_lightmap_capture(instance->lightmap_sh.ptr());
				}

				for (Instance *E : instance->visibility_dependencies) {
					Instance *dep_instance = E;
					ERR_CONTINUE(dep_instance->array_index == -1);
					ERR_CONTINUE(dep_instance->scenario->instance_data[dep_instance->array_index].parent_array_index != -1);
					dep_instance->scenario->instance_data[dep_instance->array_index].parent_array_index = instance->array_index;
				}
			} break;
			case RSE::INSTANCE_PARTICLES_COLLISION: {
				InstanceParticlesCollisionData *collision = memnew(InstanceParticlesCollisionData);
				collision->instance = RSG::particles_storage->particles_collision_instance_create(p_base);
				RSG::particles_storage->particles_collision_instance_set_active(collision->instance, instance->visible);
				instance->base_data = collision;
			} break;
			case RSE::INSTANCE_FOG_VOLUME: {
				InstanceFogVolumeData *volume = memnew(InstanceFogVolumeData);
				volume->instance = scene_render->fog_volume_instance_create(p_base);
				scene_render->fog_volume_instance_set_active(volume->instance, instance->visible);
				instance->base_data = volume;
			} break;
			case RSE::INSTANCE_VISIBLITY_NOTIFIER: {
				InstanceVisibilityNotifierData *vnd = memnew(InstanceVisibilityNotifierData);
				vnd->base = p_base;
				instance->base_data = vnd;
			} break;
			case RSE::INSTANCE_REFLECTION_PROBE: {
				InstanceReflectionProbeData *reflection_probe = memnew(InstanceReflectionProbeData);
				reflection_probe->owner = instance;
				instance->base_data = reflection_probe;

				reflection_probe->instance = RSG::light_storage->reflection_probe_instance_create(p_base);
			} break;
			case RSE::INSTANCE_DECAL: {
				InstanceDecalData *decal = memnew(InstanceDecalData);
				decal->owner = instance;
				instance->base_data = decal;

				decal->instance = RSG::texture_storage->decal_instance_create(p_base);
				RSG::texture_storage->decal_instance_set_sorting_offset(decal->instance, instance->sorting_offset);
			} break;
			case RSE::INSTANCE_LIGHTMAP: {
				InstanceLightmapData *lightmap_data = memnew(InstanceLightmapData);
				instance->base_data = lightmap_data;
				lightmap_data->instance = RSG::light_storage->lightmap_instance_create(p_base);
			} break;
			case RSE::INSTANCE_VOXEL_GI: {
				InstanceVoxelGIData *voxel_gi = memnew(InstanceVoxelGIData);
				instance->base_data = voxel_gi;
				voxel_gi->owner = instance;

				if (scenario && !voxel_gi->update_element.in_list()) {
					voxel_gi_update_list.add(&voxel_gi->update_element);
				}

				voxel_gi->probe_instance = scene_render->voxel_gi_instance_create(p_base);

			} break;
			case RSE::INSTANCE_OCCLUDER: {
				if (scenario) {
					RendererSceneOcclusionCull::get_singleton()->scenario_set_instance(scenario->self, p_instance, p_base, instance->transform, instance->visible);
				}
			} break;
			default: {
			}
		}

		instance->base = p_base;

		if (instance->base_type == RSE::INSTANCE_MESH) {
			_instance_update_mesh_instance(instance);
		}

		//forcefully update the dependency now, so if for some reason it gets removed, we can immediately clear it
		RSG::utilities->base_update_dependency(p_base, &instance->dependency_tracker);
	}

	_instance_queue_update(instance, true, true);
}

void RendererSceneCull::instance_set_scenario(RID p_instance, RID p_scenario) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	if (instance->scenario) {
		instance->scenario->instances.remove(&instance->scenario_item);

		if (instance->indexer_id.is_valid()) {
			_unpair_instance(instance);
		}
		// Decision 0397: leaving its scenario, what it had put off is logged now (it cannot wait).
		if (instance->scenario->fellow_gi_unsettled.erase(instance) && instance->fellow_gi_pending && Fellow::sdfgi_follow_changes()) {
			_fellow_gi_log(instance, _fellow_gi_take_pending(instance, instance->transformed_aabb));
		}
		instance->fellow_gi_pending = false;

		switch (instance->base_type) {
			case RSE::INSTANCE_LIGHT: {
				InstanceLightData *light = static_cast<InstanceLightData *>(instance->base_data);
				if (instance->visible && RSG::light_storage->light_get_type(instance->base) != RSE::LIGHT_DIRECTIONAL && light->bake_mode == RSE::LIGHT_BAKE_DYNAMIC) {
					instance->scenario->dynamic_lights.erase(light->instance);
				}

#ifdef DEBUG_ENABLED
				if (light->geometries.size()) {
					ERR_PRINT("BUG, indexing did not unpair geometries from light.");
				}
#endif
				if (light->D) {
					instance->scenario->directional_lights.erase(light->D);
					light->D = nullptr;
				}
			} break;
			case RSE::INSTANCE_REFLECTION_PROBE: {
				InstanceReflectionProbeData *reflection_probe = static_cast<InstanceReflectionProbeData *>(instance->base_data);
				RSG::light_storage->reflection_probe_release_atlas_index(reflection_probe->instance);

			} break;
			case RSE::INSTANCE_PARTICLES_COLLISION: {
				heightfield_particle_colliders_update_list.erase(instance);
			} break;
			case RSE::INSTANCE_VOXEL_GI: {
				InstanceVoxelGIData *voxel_gi = static_cast<InstanceVoxelGIData *>(instance->base_data);

#ifdef DEBUG_ENABLED
				if (voxel_gi->geometries.size()) {
					ERR_PRINT("BUG, indexing did not unpair geometries from VoxelGI.");
				}
#endif
#ifdef DEBUG_ENABLED
				if (voxel_gi->lights.size()) {
					ERR_PRINT("BUG, indexing did not unpair lights from VoxelGI.");
				}
#endif

				if (voxel_gi->update_element.in_list()) {
					voxel_gi_update_list.remove(&voxel_gi->update_element);
				}
			} break;
			case RSE::INSTANCE_OCCLUDER: {
				if (instance->visible) {
					RendererSceneOcclusionCull::get_singleton()->scenario_remove_instance(instance->scenario->self, p_instance);
				}
			} break;
			default: {
			}
		}

		instance->scenario = nullptr;
	}

	if (p_scenario.is_valid()) {
		Scenario *scenario = scenario_owner.get_or_null(p_scenario);
		ERR_FAIL_NULL(scenario);

		instance->scenario = scenario;

		scenario->instances.add(&instance->scenario_item);

		switch (instance->base_type) {
			case RSE::INSTANCE_LIGHT: {
				InstanceLightData *light = static_cast<InstanceLightData *>(instance->base_data);

				if (RSG::light_storage->light_get_type(instance->base) == RSE::LIGHT_DIRECTIONAL) {
					light->D = scenario->directional_lights.push_back(instance);
				}
			} break;
			case RSE::INSTANCE_VOXEL_GI: {
				InstanceVoxelGIData *voxel_gi = static_cast<InstanceVoxelGIData *>(instance->base_data);
				if (!voxel_gi->update_element.in_list()) {
					voxel_gi_update_list.add(&voxel_gi->update_element);
				}
			} break;
			case RSE::INSTANCE_OCCLUDER: {
				RendererSceneOcclusionCull::get_singleton()->scenario_set_instance(scenario->self, p_instance, instance->base, instance->transform, instance->visible);
			} break;
			default: {
			}
		}

		_instance_queue_update(instance, true, true);
	}
}

void RendererSceneCull::instance_set_layer_mask(RID p_instance, uint32_t p_mask) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	if (instance->layer_mask == p_mask) {
		return;
	}
	_fellow_shadow_instance_changed(instance);

	// Particles always need to be unpaired. Geometry may need to be unpaired, but only if lights or decals use pairing.
	// Needs to happen before layer mask changes so we can avoid attempting to unpair something that was never paired.
	if (instance->base_type == RSE::INSTANCE_PARTICLES ||
			(((geometry_instance_pair_mask & (1 << RSE::INSTANCE_LIGHT)) || (geometry_instance_pair_mask & (1 << RSE::INSTANCE_DECAL))) && ((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK))) {
		_unpair_instance(instance);
		singleton->_instance_queue_update(instance, false, false);
	}

	instance->layer_mask = p_mask;
	if (instance->scenario && instance->array_index >= 0) {
		instance->scenario->instance_data[instance->array_index].layer_mask = p_mask;
	}

	if (((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) && instance->base_data) {
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(instance->base_data);
		ERR_FAIL_NULL(geom->geometry_instance);
		geom->geometry_instance->set_layer_mask(p_mask);

		if (geom->can_cast_shadows) {
			for (HashSet<RendererSceneCull::Instance *>::Iterator I = geom->lights.begin(); I != geom->lights.end(); ++I) {
				InstanceLightData *light = static_cast<InstanceLightData *>((*I)->base_data);
				light->make_shadow_dirty();
			}
		}
	}
}

void RendererSceneCull::instance_set_pivot_data(RID p_instance, float p_sorting_offset, bool p_use_aabb_center) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	instance->sorting_offset = p_sorting_offset;
	instance->use_aabb_center = p_use_aabb_center;

	if (((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) && instance->base_data) {
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(instance->base_data);
		ERR_FAIL_NULL(geom->geometry_instance);
		geom->geometry_instance->set_pivot_data(p_sorting_offset, p_use_aabb_center);
	} else if (instance->base_type == RSE::INSTANCE_DECAL && instance->base_data) {
		InstanceDecalData *decal = static_cast<InstanceDecalData *>(instance->base_data);
		RSG::texture_storage->decal_instance_set_sorting_offset(decal->instance, instance->sorting_offset);
	}
}

void RendererSceneCull::instance_geometry_set_transparency(RID p_instance, float p_transparency) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	instance->transparency = p_transparency;
	_fellow_shadow_instance_changed(instance);

	if (((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) && instance->base_data) {
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(instance->base_data);
		ERR_FAIL_NULL(geom->geometry_instance);
		geom->geometry_instance->set_transparency(p_transparency);
	}
}

void RendererSceneCull::instance_set_transform(RID p_instance, const Transform3D &p_transform) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	if (instance->transform == p_transform) {
		return; // Must be checked to avoid worst evil.
	}

#ifdef DEBUG_ENABLED

	for (int i = 0; i < 4; i++) {
		const Vector3 &v = i < 3 ? p_transform.basis.rows[i] : p_transform.origin;
		ERR_FAIL_COND(!v.is_finite());
	}

#endif
	instance->transform = p_transform;
	_instance_queue_update(instance, true);
}

void RendererSceneCull::instance_attach_object_instance_id(RID p_instance, ObjectID p_id) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	instance->object_id = p_id;
}

void RendererSceneCull::instance_set_blend_shape_weight(RID p_instance, int p_shape, float p_weight) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	if (instance->update_item.in_list()) {
		_update_dirty_instance(instance);
	}

	if (instance->mesh_instance.is_valid()) {
		RSG::mesh_storage->mesh_instance_set_blend_shape_weight(instance->mesh_instance, p_shape, p_weight);
	}

	_instance_queue_update(instance, false, false);
}

void RendererSceneCull::instance_set_surface_override_material(RID p_instance, int p_surface, RID p_material) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	if (instance->base_type == RSE::INSTANCE_MESH) {
		//may not have been updated yet, may also have not been set yet. When updated will be correcte, worst case
		instance->materials.resize(MAX(p_surface + 1, RSG::mesh_storage->mesh_get_surface_count(instance->base)));
	}

	ERR_FAIL_INDEX(p_surface, instance->materials.size());

	instance->materials.write[p_surface] = p_material;

	_instance_queue_update(instance, false, true);
}

void RendererSceneCull::instance_set_visible(RID p_instance, bool p_visible) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	if (instance->visible == p_visible) {
		return;
	}

	instance->visible = p_visible;

	if (p_visible) {
		if (instance->scenario != nullptr) {
			_instance_queue_update(instance, true, false);
		}
	} else if (instance->indexer_id.is_valid()) {
		_unpair_instance(instance);
	}

	if (instance->base_type == RSE::INSTANCE_LIGHT) {
		InstanceLightData *light = static_cast<InstanceLightData *>(instance->base_data);
		if (instance->scenario && RSG::light_storage->light_get_type(instance->base) != RSE::LIGHT_DIRECTIONAL && light->bake_mode == RSE::LIGHT_BAKE_DYNAMIC) {
			if (p_visible) {
				instance->scenario->dynamic_lights.push_back(light->instance);
			} else {
				instance->scenario->dynamic_lights.erase(light->instance);
			}
		}
	}

	if (instance->base_type == RSE::INSTANCE_PARTICLES_COLLISION) {
		InstanceParticlesCollisionData *collision = static_cast<InstanceParticlesCollisionData *>(instance->base_data);
		RSG::particles_storage->particles_collision_instance_set_active(collision->instance, p_visible);
	}

	if (instance->base_type == RSE::INSTANCE_FOG_VOLUME) {
		InstanceFogVolumeData *volume = static_cast<InstanceFogVolumeData *>(instance->base_data);
		scene_render->fog_volume_instance_set_active(volume->instance, p_visible);
	}

	if (instance->base_type == RSE::INSTANCE_OCCLUDER) {
		if (instance->scenario) {
			RendererSceneOcclusionCull::get_singleton()->scenario_set_instance(instance->scenario->self, p_instance, instance->base, instance->transform, p_visible);
		}
	}
}

void RendererSceneCull::instance_teleport(RID p_instance) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);
	instance->teleported = true;
}

void RendererSceneCull::instance_set_custom_aabb(RID p_instance, AABB p_aabb) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	if (p_aabb != AABB()) {
		// Set custom AABB
		if (instance->custom_aabb == nullptr) {
			instance->custom_aabb = memnew(AABB);
		}
		*instance->custom_aabb = p_aabb;

	} else {
		// Clear custom AABB
		if (instance->custom_aabb != nullptr) {
			memdelete(instance->custom_aabb);
			instance->custom_aabb = nullptr;
		}
	}

	if (instance->scenario) {
		_instance_queue_update(instance, true, false);
	}
}

void RendererSceneCull::instance_attach_skeleton(RID p_instance, RID p_skeleton) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	if (instance->skeleton == p_skeleton) {
		return;
	}

	instance->skeleton = p_skeleton;

	if (p_skeleton.is_valid()) {
		//update the dependency now, so if cleared, we remove it
		RSG::mesh_storage->skeleton_update_dependency(p_skeleton, &instance->dependency_tracker);
	}

	_instance_queue_update(instance, true, true);

	if (((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) && instance->base_data) {
		_instance_update_mesh_instance(instance);

		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(instance->base_data);
		ERR_FAIL_NULL(geom->geometry_instance);
		geom->geometry_instance->set_skeleton(p_skeleton);
	}
}

void RendererSceneCull::instance_set_extra_visibility_margin(RID p_instance, real_t p_margin) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	instance->extra_margin = p_margin;
	_instance_queue_update(instance, true, false);
	if (((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) && instance->base_data) {
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(instance->base_data);
		if (geom->geometry_instance) {
			geom->geometry_instance->set_fellow_extra_margin(p_margin);
		}
	}
}

void RendererSceneCull::fellow_texture_streaming_update() {
	FellowTextureStreaming *ts = FellowTextureStreaming::get_singleton();
	ts->begin_frame();
	if (!ts->has_textures()) {
		fellow_stream_scenarios.clear();
		return;
	}
	const LocalVector<FellowTextureStreaming::Camera> &cams = ts->get_eval_cameras();
	if (!cams.is_empty()) {
		const uint64_t t0 = OS::get_singleton()->get_ticks_usec();
		if (fellow_stream_scenarios.is_empty()) {
			// A cycle starts: the scenarios the cameras rendered, fixed until it ends.
			for (const FellowTextureStreaming::Camera &c : cams) {
				if (fellow_stream_scenarios.find(c.scenario) < 0) {
					fellow_stream_scenarios.push_back(c.scenario);
				}
			}
			fellow_stream_scenario_index = 0;
			fellow_stream_instance_index = 0;
		}
		const float user_bias = GLOBAL_GET_CACHED(float, "rendering/fellow/streaming/texture_lod_bias");
		int budget = MAX(1, GLOBAL_GET_CACHED(int, "rendering/fellow/streaming/texture_instances_per_frame"));
		uint64_t refs = 0;
		const FellowTextureStreaming::Camera *scams[8];
		while (budget > 0 && fellow_stream_scenario_index < fellow_stream_scenarios.size()) {
			Scenario *scenario = scenario_owner.get_or_null(fellow_stream_scenarios[fellow_stream_scenario_index]);
			uint32_t ncams = 0;
			if (scenario) {
				for (const FellowTextureStreaming::Camera &c : cams) {
					if (c.scenario == fellow_stream_scenarios[fellow_stream_scenario_index] && ncams < 8) {
						scams[ncams++] = &c;
					}
				}
			}
			if (scenario == nullptr || ncams == 0) {
				fellow_stream_scenario_index++;
				fellow_stream_instance_index = 0;
				continue;
			}
			const uint32_t count = scenario->instance_data.size();
			while (budget > 0 && fellow_stream_instance_index < count) {
				InstanceData &idata = scenario->instance_data[fellow_stream_instance_index++];
				budget--;
				const uint32_t base_type = idata.flags & InstanceData::FLAG_BASE_TYPE_MASK;
				if (!((1 << base_type) & RSE::INSTANCE_GEOMETRY_MASK) || idata.instance == nullptr) {
					continue;
				}
				Instance *ins = idata.instance;
				// The finest pixels per world unit any camera can have on the instance: its box's nearest view depth
				// (perspective; the distance to the box when it is behind the camera).
				const AABB &ab = ins->transformed_aabb;
				const Vector3 center = ab.get_center();
				const Vector3 half = ab.size * 0.5f;
				float ppu = 0.0f;
				float bias = 1e30f;
				for (uint32_t c = 0; c < ncams; c++) {
					const FellowTextureStreaming::Camera &cam = *scams[c];
					float p;
					if (cam.orthogonal) {
						p = cam.pixels_per_unit;
					} else {
						const Vector3 rel = center - cam.position;
						const float zc = rel.dot(cam.forward);
						const float ze = Math::abs(cam.forward.x) * half.x + Math::abs(cam.forward.y) * half.y + Math::abs(cam.forward.z) * half.z;
						float depth;
						if (zc + ze <= 0.0f) {
							depth = (rel.abs() - half).max(Vector3()).length();
						} else {
							depth = zc - ze;
						}
						p = cam.pixels_per_unit / MAX(depth, MAX(cam.z_near, 1e-3f));
					}
					ppu = MAX(ppu, p);
					bias = MIN(bias, cam.mip_bias);
				}
				bias += user_bias;
				const Basis &b = ins->transform.basis;
				const float scale = MIN(b.get_column(0).length(), MIN(b.get_column(1).length(), b.get_column(2).length()));

				auto reference_mesh = [&](RID p_mesh, bool p_instance_materials) {
					if (p_mesh.is_null()) {
						return;
					}
					const int surfaces = RSG::mesh_storage->mesh_get_surface_count(p_mesh);
					for (int i = 0; i < surfaces; i++) {
						RID mat;
						if (ins->material_override.is_valid()) {
							mat = ins->material_override;
						} else if (p_instance_materials && i < ins->materials.size() && ins->materials[i].is_valid()) {
							mat = ins->materials[i];
						} else {
							mat = RSG::mesh_storage->mesh_surface_get_material(p_mesh, i);
						}
						const float density = RSG::mesh_storage->mesh_surface_get_fellow_uv_density(p_mesh, i);
						if (mat.is_valid()) {
							ts->reference_material(mat, ppu, scale, density, bias);
						}
						if (ins->material_overlay.is_valid()) {
							ts->reference_material(ins->material_overlay, ppu, scale, density, bias);
						}
						refs++;
					}
				};
				switch (ins->base_type) {
					case RSE::INSTANCE_MESH:
						reference_mesh(ins->base, true);
						break;
					case RSE::INSTANCE_MULTIMESH:
						reference_mesh(RSG::mesh_storage->multimesh_get_mesh(ins->base), false);
						break;
					case RSE::INSTANCE_PARTICLES: {
						const int passes = RSG::particles_storage->particles_get_draw_passes(ins->base);
						for (int i = 0; i < passes; i++) {
							reference_mesh(RSG::particles_storage->particles_get_draw_pass_mesh(ins->base, i), false);
						}
					} break;
					default:
						break;
				}
			}
			if (fellow_stream_instance_index >= count) {
				fellow_stream_scenario_index++;
				fellow_stream_instance_index = 0;
			}
		}
		if (fellow_stream_scenario_index >= fellow_stream_scenarios.size()) {
			ts->end_cycle();
			fellow_stream_scenarios.clear();
		}
		ts->add_eval_time(OS::get_singleton()->get_ticks_usec() - t0, refs);
	}
	ts->update();
}

void RendererSceneCull::fellow_instance_set_hlod(RID p_instance, int p_role, float p_distance, float p_end_distance) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);
	instance->fellow_hlod_role = (uint8_t)CLAMP(p_role, 0, 2);
	instance->fellow_hlod_distance = p_distance;
	instance->fellow_hlod_end = MAX(0.0f, p_end_distance);
	if (instance->scenario && instance->array_index >= 0) {
		InstanceData &idata = instance->scenario->instance_data[instance->array_index];
		idata.flags &= ~(InstanceData::FLAG_FELLOW_HLOD_PROXY | InstanceData::FLAG_FELLOW_HLOD_MEMBER);
		if (instance->fellow_hlod_role == RenderingServer::FELLOW_HLOD_PROXY) {
			idata.flags |= InstanceData::FLAG_FELLOW_HLOD_PROXY;
		} else if (instance->fellow_hlod_role == RenderingServer::FELLOW_HLOD_MEMBER) {
			idata.flags |= InstanceData::FLAG_FELLOW_HLOD_MEMBER;
		}
	}
	if (((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) && instance->base_data) {
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(instance->base_data);
		if (geom->geometry_instance) {
			geom->geometry_instance->set_fellow_hlod_proxy(instance->fellow_hlod_role == RenderingServer::FELLOW_HLOD_PROXY, instance->fellow_hlod_role == RenderingServer::FELLOW_HLOD_MEMBER);
		}
	}
	// The directional shadow cache's view of the instance changed (decision 0004).
	_fellow_shadow_instance_changed(instance);
}

void RendererSceneCull::fellow_instance_set_instance_range(RID p_instance, float p_begin, float p_end, bool p_vertices_bounded) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);
	instance->fellow_range_begin = MAX(0.0f, p_begin);
	instance->fellow_range_end = MAX(0.0f, p_end);
	instance->fellow_vertices_bounded = p_vertices_bounded;
	if (((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) && instance->base_data) {
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(instance->base_data);
		if (geom->geometry_instance) {
			geom->geometry_instance->set_fellow_instance_range(instance->fellow_range_begin, instance->fellow_range_end, p_vertices_bounded);
		}
	}
}

void RendererSceneCull::fellow_instance_set_instance_range_fade(RID p_instance, float p_fade) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);
	instance->fellow_range_fade = MAX(0.0f, p_fade);
	if (((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) && instance->base_data) {
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(instance->base_data);
		if (geom->geometry_instance) {
			geom->geometry_instance->set_fellow_instance_range_fade(instance->fellow_range_fade);
		}
	}
}

void RendererSceneCull::fellow_instance_set_instance_range_margins(RID p_instance, float p_begin_margin, float p_end_margin) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);
	instance->fellow_range_begin_margin = MAX(0.0f, p_begin_margin);
	instance->fellow_range_end_margin = MAX(0.0f, p_end_margin);
	if (((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) && instance->base_data) {
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(instance->base_data);
		if (geom->geometry_instance) {
			geom->geometry_instance->set_fellow_instance_range_margins(instance->fellow_range_begin_margin, instance->fellow_range_end_margin);
		}
	}
}

void RendererSceneCull::fellow_instance_set_dither_alpha(RID p_instance, float p_alpha, bool p_other_share) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);
	const bool was_dithered = instance->fellow_dither_alpha < 1.0f;
	instance->fellow_dither_alpha = CLAMP(p_alpha, 0.0f, 1.0f);
	instance->fellow_dither_other = p_other_share;
	if (was_dithered || instance->fellow_dither_alpha < 1.0f) {
		_fellow_shadow_fading(instance, true); // decision 0260: its shadow fades too
	}
	if (((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) && instance->base_data) {
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(instance->base_data);
		if (geom->geometry_instance) {
			geom->geometry_instance->set_fellow_dither_alpha(instance->fellow_dither_alpha, instance->fellow_dither_other);
		}
	}
}

void RendererSceneCull::instance_set_ignore_culling(RID p_instance, bool p_enabled) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);
	instance->ignore_all_culling = p_enabled;

	if (instance->scenario && instance->array_index >= 0) {
		InstanceData &idata = instance->scenario->instance_data[instance->array_index];
		if (instance->ignore_all_culling) {
			idata.flags |= InstanceData::FLAG_IGNORE_ALL_CULLING;
		} else {
			idata.flags &= ~InstanceData::FLAG_IGNORE_ALL_CULLING;
		}
	}
}

Vector<ObjectID> RendererSceneCull::instances_cull_aabb(const AABB &p_aabb, RID p_scenario) const {
	Vector<ObjectID> instances;
	Scenario *scenario = scenario_owner.get_or_null(p_scenario);
	ERR_FAIL_NULL_V(scenario, instances);

	update_dirty_instances(); // check dirty instances before culling

	struct CullAABB {
		Vector<ObjectID> instances;
		_FORCE_INLINE_ bool operator()(void *p_data) {
			Instance *p_instance = (Instance *)p_data;
			if (!p_instance->object_id.is_null()) {
				instances.push_back(p_instance->object_id);
			}
			return false;
		}
	};

	CullAABB cull_aabb;
	scenario->indexers[Scenario::INDEXER_GEOMETRY].aabb_query(p_aabb, cull_aabb);
	scenario->indexers[Scenario::INDEXER_VOLUMES].aabb_query(p_aabb, cull_aabb);
	return cull_aabb.instances;
}

Vector<ObjectID> RendererSceneCull::instances_cull_ray(const Vector3 &p_from, const Vector3 &p_to, RID p_scenario) const {
	Vector<ObjectID> instances;
	Scenario *scenario = scenario_owner.get_or_null(p_scenario);
	ERR_FAIL_NULL_V(scenario, instances);
	update_dirty_instances(); // check dirty instances before culling

	struct CullRay {
		Vector<ObjectID> instances;
		_FORCE_INLINE_ bool operator()(void *p_data) {
			Instance *p_instance = (Instance *)p_data;
			if (!p_instance->object_id.is_null()) {
				instances.push_back(p_instance->object_id);
			}
			return false;
		}
	};

	CullRay cull_ray;
	scenario->indexers[Scenario::INDEXER_GEOMETRY].ray_query(p_from, p_to, cull_ray);
	scenario->indexers[Scenario::INDEXER_VOLUMES].ray_query(p_from, p_to, cull_ray);
	return cull_ray.instances;
}

Vector<ObjectID> RendererSceneCull::instances_cull_convex(const Vector<Plane> &p_convex, RID p_scenario) const {
	Vector<ObjectID> instances;
	Scenario *scenario = scenario_owner.get_or_null(p_scenario);
	ERR_FAIL_NULL_V(scenario, instances);
	update_dirty_instances(); // check dirty instances before culling

	Vector<Vector3> points = Geometry3D::compute_convex_mesh_points(&p_convex[0], p_convex.size());

	struct CullConvex {
		Vector<ObjectID> instances;
		_FORCE_INLINE_ bool operator()(void *p_data) {
			Instance *p_instance = (Instance *)p_data;
			if (!p_instance->object_id.is_null()) {
				instances.push_back(p_instance->object_id);
			}
			return false;
		}
	};

	CullConvex cull_convex;
	scenario->indexers[Scenario::INDEXER_GEOMETRY].convex_query(p_convex.ptr(), p_convex.size(), points.ptr(), points.size(), cull_convex);
	scenario->indexers[Scenario::INDEXER_VOLUMES].convex_query(p_convex.ptr(), p_convex.size(), points.ptr(), points.size(), cull_convex);
	return cull_convex.instances;
}

void RendererSceneCull::instance_geometry_set_flag(RID p_instance, RSE::InstanceFlags p_flags, bool p_enabled) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	//ERR_FAIL_COND(((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK));
	_fellow_shadow_instance_changed(instance);

	switch (p_flags) {
		case RSE::INSTANCE_FLAG_USE_BAKED_LIGHT: {
			instance->baked_light = p_enabled;

			if (instance->scenario && instance->array_index >= 0) {
				InstanceData &idata = instance->scenario->instance_data[instance->array_index];
				if (instance->baked_light) {
					idata.flags |= InstanceData::FLAG_USES_BAKED_LIGHT;
				} else {
					idata.flags &= ~InstanceData::FLAG_USES_BAKED_LIGHT;
				}
			}

			if (((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) && instance->base_data) {
				InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(instance->base_data);
				ERR_FAIL_NULL(geom->geometry_instance);
				geom->geometry_instance->set_use_baked_light(p_enabled);
			}

		} break;
		case RSE::INSTANCE_FLAG_USE_DYNAMIC_GI: {
			if (p_enabled == instance->dynamic_gi) {
				//bye, redundant
				return;
			}

			if (instance->indexer_id.is_valid()) {
				_unpair_instance(instance);
				_instance_queue_update(instance, true, true);
			}

			//once out of octree, can be changed
			instance->dynamic_gi = p_enabled;

			if (((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) && instance->base_data) {
				InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(instance->base_data);
				ERR_FAIL_NULL(geom->geometry_instance);
				geom->geometry_instance->set_use_dynamic_gi(p_enabled);
			}

		} break;
		case RSE::INSTANCE_FLAG_DRAW_NEXT_FRAME_IF_VISIBLE: {
			instance->redraw_if_visible = p_enabled;

			if (instance->scenario && instance->array_index >= 0) {
				InstanceData &idata = instance->scenario->instance_data[instance->array_index];
				if (instance->redraw_if_visible) {
					idata.flags |= InstanceData::FLAG_REDRAW_IF_VISIBLE;
				} else {
					idata.flags &= ~InstanceData::FLAG_REDRAW_IF_VISIBLE;
				}
			}

		} break;
		case RSE::INSTANCE_FLAG_IGNORE_OCCLUSION_CULLING: {
			instance->ignore_occlusion_culling = p_enabled;

			if (instance->scenario && instance->array_index >= 0) {
				InstanceData &idata = instance->scenario->instance_data[instance->array_index];
				if (instance->ignore_occlusion_culling) {
					idata.flags |= InstanceData::FLAG_IGNORE_OCCLUSION_CULLING;
				} else {
					idata.flags &= ~InstanceData::FLAG_IGNORE_OCCLUSION_CULLING;
				}
			}
		} break;
		default: {
		}
	}
}

void RendererSceneCull::instance_geometry_set_cast_shadows_setting(RID p_instance, RSE::ShadowCastingSetting p_shadow_casting_setting) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	_fellow_shadow_instance_changed(instance);
	instance->cast_shadows = p_shadow_casting_setting;
	_fellow_shadow_instance_changed(instance); // FellowEngine: a non-caster that starts casting (skipped before)

	if (instance->scenario && instance->array_index >= 0) {
		InstanceData &idata = instance->scenario->instance_data[instance->array_index];

		if (instance->cast_shadows != RSE::SHADOW_CASTING_SETTING_OFF) {
			idata.flags |= InstanceData::FLAG_CAST_SHADOWS;
		} else {
			idata.flags &= ~InstanceData::FLAG_CAST_SHADOWS;
		}

		if (instance->cast_shadows == RSE::SHADOW_CASTING_SETTING_SHADOWS_ONLY) {
			idata.flags |= InstanceData::FLAG_CAST_SHADOWS_ONLY;
		} else {
			idata.flags &= ~InstanceData::FLAG_CAST_SHADOWS_ONLY;
		}
	}

	if (((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) && instance->base_data) {
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(instance->base_data);
		ERR_FAIL_NULL(geom->geometry_instance);

		geom->geometry_instance->set_cast_double_sided_shadows(instance->cast_shadows == RSE::SHADOW_CASTING_SETTING_DOUBLE_SIDED);
	}

	_instance_queue_update(instance, false, true);
}

void RendererSceneCull::instance_geometry_set_material_override(RID p_instance, RID p_material) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	instance->material_override = p_material;
	_instance_queue_update(instance, false, true);

	if (((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) && instance->base_data) {
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(instance->base_data);
		ERR_FAIL_NULL(geom->geometry_instance);
		geom->geometry_instance->set_material_override(p_material);
	}
}

void RendererSceneCull::instance_geometry_set_material_overlay(RID p_instance, RID p_material) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	instance->material_overlay = p_material;
	_instance_queue_update(instance, false, true);

	if (((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) && instance->base_data) {
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(instance->base_data);
		ERR_FAIL_NULL(geom->geometry_instance);
		geom->geometry_instance->set_material_overlay(p_material);
	}
}

void RendererSceneCull::instance_geometry_set_visibility_range(RID p_instance, float p_min, float p_max, float p_min_margin, float p_max_margin, RSE::VisibilityRangeFadeMode p_fade_mode) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	instance->visibility_range_begin = p_min;
	instance->visibility_range_end = p_max;
	instance->visibility_range_begin_margin = p_min_margin;
	instance->visibility_range_end_margin = p_max_margin;
	instance->visibility_range_fade_mode = p_fade_mode;

	_update_instance_visibility_dependencies(instance);

	if (instance->scenario && instance->visibility_index != -1) {
		InstanceVisibilityData &vd = instance->scenario->instance_visibility[instance->visibility_index];
		vd.range_begin = instance->visibility_range_begin;
		vd.range_end = instance->visibility_range_end;
		vd.range_begin_margin = instance->visibility_range_begin_margin;
		vd.range_end_margin = instance->visibility_range_end_margin;
		vd.fade_mode = p_fade_mode;
	}
}

void RendererSceneCull::instance_set_visibility_parent(RID p_instance, RID p_parent_instance) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	Instance *old_parent = instance->visibility_parent;
	if (old_parent) {
		old_parent->visibility_dependencies.erase(instance);
		instance->visibility_parent = nullptr;
		_update_instance_visibility_depth(old_parent);
	}

	Instance *parent = instance_owner.get_or_null(p_parent_instance);
	ERR_FAIL_COND(p_parent_instance.is_valid() && !parent);

	if (parent) {
		parent->visibility_dependencies.insert(instance);
		instance->visibility_parent = parent;

		bool cycle_detected = _update_instance_visibility_depth(parent);
		if (cycle_detected) {
			ERR_PRINT("Cycle detected in the visibility dependencies tree. The latest change to visibility_parent will have no effect.");
			parent->visibility_dependencies.erase(instance);
			instance->visibility_parent = nullptr;
		}
	}

	_update_instance_visibility_dependencies(instance);
}

bool RendererSceneCull::_update_instance_visibility_depth(Instance *p_instance) {
	bool cycle_detected = false;
	HashSet<Instance *> traversed_nodes;

	{
		Instance *instance = p_instance;
		while (instance) {
			if (!instance->visibility_dependencies.is_empty()) {
				uint32_t depth = 0;
				for (const Instance *E : instance->visibility_dependencies) {
					depth = MAX(depth, E->visibility_dependencies_depth);
				}
				instance->visibility_dependencies_depth = depth + 1;
			} else {
				instance->visibility_dependencies_depth = 0;
			}

			if (instance->scenario && instance->visibility_index != -1) {
				instance->scenario->instance_visibility.move(instance->visibility_index, instance->visibility_dependencies_depth);
			}

			traversed_nodes.insert(instance);

			instance = instance->visibility_parent;
			if (traversed_nodes.has(instance)) {
				cycle_detected = true;
				break;
			}
		}
	}

	return cycle_detected;
}

void RendererSceneCull::_update_instance_visibility_dependencies(Instance *p_instance) const {
	bool is_geometry_instance = ((1 << p_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) && p_instance->base_data;
	bool has_visibility_range = p_instance->visibility_range_begin > 0.0 || p_instance->visibility_range_end > 0.0;
	bool needs_visibility_cull = has_visibility_range && is_geometry_instance && p_instance->array_index != -1;

	if (!needs_visibility_cull && p_instance->visibility_index != -1) {
		p_instance->scenario->instance_visibility.remove_at(p_instance->visibility_index);
		p_instance->visibility_index = -1;
	} else if (needs_visibility_cull && p_instance->visibility_index == -1) {
		InstanceVisibilityData vd;
		vd.instance = p_instance;
		vd.range_begin = p_instance->visibility_range_begin;
		vd.range_end = p_instance->visibility_range_end;
		vd.range_begin_margin = p_instance->visibility_range_begin_margin;
		vd.range_end_margin = p_instance->visibility_range_end_margin;
		vd.position = p_instance->transformed_aabb.get_center();
		vd.array_index = p_instance->array_index;
		vd.fade_mode = p_instance->visibility_range_fade_mode;

		p_instance->scenario->instance_visibility.insert(vd, p_instance->visibility_dependencies_depth);
	}

	if (p_instance->scenario && p_instance->array_index != -1) {
		InstanceData &idata = p_instance->scenario->instance_data[p_instance->array_index];
		idata.visibility_index = p_instance->visibility_index;

		if (is_geometry_instance) {
			if (has_visibility_range && p_instance->visibility_range_fade_mode == RSE::VISIBILITY_RANGE_FADE_SELF) {
				bool begin_enabled = p_instance->visibility_range_begin > 0.0f;
				float begin_min = p_instance->visibility_range_begin - p_instance->visibility_range_begin_margin;
				float begin_max = p_instance->visibility_range_begin + p_instance->visibility_range_begin_margin;
				bool end_enabled = p_instance->visibility_range_end > 0.0f;
				float end_min = p_instance->visibility_range_end - p_instance->visibility_range_end_margin;
				float end_max = p_instance->visibility_range_end + p_instance->visibility_range_end_margin;
				idata.instance_geometry->set_fade_range(begin_enabled, begin_min, begin_max, end_enabled, end_min, end_max);
			} else {
				idata.instance_geometry->set_fade_range(false, 0.0f, 0.0f, false, 0.0f, 0.0f);
			}
		}

		if ((has_visibility_range || p_instance->visibility_parent) && (p_instance->visibility_index == -1 || p_instance->visibility_dependencies_depth == 0)) {
			idata.flags |= InstanceData::FLAG_VISIBILITY_DEPENDENCY_NEEDS_CHECK;
		} else {
			idata.flags &= ~InstanceData::FLAG_VISIBILITY_DEPENDENCY_NEEDS_CHECK;
		}

		if (p_instance->visibility_parent) {
			idata.parent_array_index = p_instance->visibility_parent->array_index;
		} else {
			idata.parent_array_index = -1;
			if (is_geometry_instance) {
				idata.instance_geometry->set_parent_fade_alpha(1.0f);
			}
		}
	}
}

void RendererSceneCull::instance_geometry_set_lightmap(RID p_instance, RID p_lightmap, const Rect2 &p_lightmap_uv_scale, int p_slice_index) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	if (instance->lightmap) {
		InstanceLightmapData *lightmap_data = static_cast<InstanceLightmapData *>(((Instance *)instance->lightmap)->base_data);
		lightmap_data->users.erase(instance);
		instance->lightmap = nullptr;
	}

	Instance *lightmap_instance = instance_owner.get_or_null(p_lightmap);

	instance->lightmap = lightmap_instance;
	instance->lightmap_uv_scale = p_lightmap_uv_scale;
	instance->lightmap_slice_index = p_slice_index;

	RID lightmap_instance_rid;

	if (lightmap_instance) {
		InstanceLightmapData *lightmap_data = static_cast<InstanceLightmapData *>(lightmap_instance->base_data);
		lightmap_data->users.insert(instance);
		lightmap_instance_rid = lightmap_data->instance;
	}

	if (((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) && instance->base_data) {
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(instance->base_data);
		ERR_FAIL_NULL(geom->geometry_instance);
		geom->geometry_instance->set_use_lightmap(lightmap_instance_rid, p_lightmap_uv_scale, p_slice_index);
	}
}

void RendererSceneCull::instance_geometry_set_lod_bias(RID p_instance, float p_lod_bias) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	instance->lod_bias = p_lod_bias;
	_fellow_shadow_instance_changed(instance);

	if (((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) && instance->base_data) {
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(instance->base_data);
		ERR_FAIL_NULL(geom->geometry_instance);
		geom->geometry_instance->set_lod_bias(p_lod_bias);
	}
}

void RendererSceneCull::instance_geometry_set_shader_parameter(RID p_instance, const StringName &p_parameter, const Variant &p_value) {
	Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	instance->instance_uniforms.set(instance->self, p_parameter, p_value);
	_fellow_shadow_instance_changed(instance);
}

Variant RendererSceneCull::instance_geometry_get_shader_parameter(RID p_instance, const StringName &p_parameter) const {
	const Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(instance, Variant());

	return instance->instance_uniforms.get(p_parameter);
}

Variant RendererSceneCull::instance_geometry_get_shader_parameter_default_value(RID p_instance, const StringName &p_parameter) const {
	const Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL_V(instance, Variant());

	return instance->instance_uniforms.get_default(p_parameter);
}

void RendererSceneCull::mesh_generate_pipelines(RID p_mesh, bool p_background_compilation) {
	scene_render->mesh_generate_pipelines(p_mesh, p_background_compilation);
}

uint32_t RendererSceneCull::get_pipeline_compilations(RSE::PipelineSource p_source) {
	return scene_render->get_pipeline_compilations(p_source);
}

void RendererSceneCull::instance_geometry_get_shader_parameter_list(RID p_instance, List<PropertyInfo> *p_parameters) const {
	ERR_FAIL_NULL(p_parameters);
	const Instance *instance = instance_owner.get_or_null(p_instance);
	ERR_FAIL_NULL(instance);

	update_dirty_instances();

	instance->instance_uniforms.get_property_list(*p_parameters);
}

void RendererSceneCull::_update_instance(Instance *p_instance) const {
	p_instance->version++;
	// FellowEngine: SDFGI follows the scene (decision 0397): a GI instance added is logged once placed; changed, its
	// boxes before and after are logged once it has stayed put (_fellow_gi_changes_for_view).
	bool fellow_gi_after = false;
	if (Fellow::sdfgi_follow_changes() && _fellow_gi_relevant(p_instance) && (p_instance->fellow_shadow_relevant_update || p_instance->array_index < 0)) {
		const uint64_t frame = RSG::rasterizer->get_frame_number();
		const uint64_t event_frame = p_instance->fellow_gi_event_frame != 0 ? p_instance->fellow_gi_event_frame : frame;
		if (p_instance->array_index < 0) {
			fellow_gi_after = true; // added (its box once placed; not counted as a change of its own)
			p_instance->fellow_gi_added_frame = event_frame;
		} else if (event_frame <= p_instance->fellow_gi_added_frame) {
			fellow_gi_after = true; // part of its addition (its materials made after it was placed, before it was drawn)
		} else {
			// Changed: its box before joins the ones to log, logged with its box once it has stayed put for 30 frames
			// (a move, a door swinging, a cart pushed: one refresh when it is done, not one a frame).
			_fellow_gi_defer(p_instance, p_instance->transformed_aabb);
		}
		if (p_instance->array_index >= 0) {
			p_instance->fellow_gi_change_frame = frame;
		}
	}
	const AABB fellow_gi_before = p_instance->transformed_aabb;
	const uint64_t fellow_gi_event_frame = p_instance->fellow_gi_event_frame;
	p_instance->fellow_gi_event_frame = 0;
	if (p_instance->fellow_shadow_relevant_update) {
		_fellow_shadow_instance_changed(p_instance); // before the transformed AABB changes: log the cached position
	}
	p_instance->fellow_shadow_relevant_update = false;

	// When not using interpolation the transform is used straight.
	const Transform3D *instance_xform = &p_instance->transform;

	// Can possibly use the most up to date current transform here when using physics interpolation ...
	// uncomment the next line for this..
	//if (_interpolation_data.interpolation_enabled && p_instance->interpolated) {
	//    instance_xform = &p_instance->transform_curr;
	//}
	// However it does seem that using the interpolated transform (transform) works for keeping AABBs
	// up to date to avoid culling errors.

	if (p_instance->base_type == RSE::INSTANCE_LIGHT) {
		InstanceLightData *light = static_cast<InstanceLightData *>(p_instance->base_data);

		RSG::light_storage->light_instance_set_transform(light->instance, *instance_xform);
		RSG::light_storage->light_instance_set_aabb(light->instance, instance_xform->xform(p_instance->aabb));
		light->make_shadow_dirty();

		RSE::LightBakeMode bake_mode = RSG::light_storage->light_get_bake_mode(p_instance->base);
		if (RSG::light_storage->light_get_type(p_instance->base) != RSE::LIGHT_DIRECTIONAL && bake_mode != light->bake_mode) {
			if (p_instance->visible && p_instance->scenario && light->bake_mode == RSE::LIGHT_BAKE_DYNAMIC) {
				p_instance->scenario->dynamic_lights.erase(light->instance);
			}

			light->bake_mode = bake_mode;

			if (p_instance->visible && p_instance->scenario && light->bake_mode == RSE::LIGHT_BAKE_DYNAMIC) {
				p_instance->scenario->dynamic_lights.push_back(light->instance);
			}
		}

		uint32_t max_sdfgi_cascade = RSG::light_storage->light_get_max_sdfgi_cascade(p_instance->base);
		if (light->max_sdfgi_cascade != max_sdfgi_cascade) {
			light->max_sdfgi_cascade = max_sdfgi_cascade; //should most likely make sdfgi dirty in scenario
		}
		light->cull_mask = RSG::light_storage->light_get_cull_mask(p_instance->base);
	} else if (p_instance->base_type == RSE::INSTANCE_REFLECTION_PROBE) {
		InstanceReflectionProbeData *reflection_probe = static_cast<InstanceReflectionProbeData *>(p_instance->base_data);

		RSG::light_storage->reflection_probe_instance_set_transform(reflection_probe->instance, *instance_xform);

		if (p_instance->scenario && p_instance->array_index >= 0) {
			InstanceData &idata = p_instance->scenario->instance_data[p_instance->array_index];
			idata.flags |= InstanceData::FLAG_REFLECTION_PROBE_DIRTY;
		}
	} else if (p_instance->base_type == RSE::INSTANCE_DECAL) {
		InstanceDecalData *decal = static_cast<InstanceDecalData *>(p_instance->base_data);

		RSG::texture_storage->decal_instance_set_transform(decal->instance, *instance_xform);
		decal->cull_mask = RSG::texture_storage->decal_get_cull_mask(p_instance->base);
	} else if (p_instance->base_type == RSE::INSTANCE_LIGHTMAP) {
		InstanceLightmapData *lightmap = static_cast<InstanceLightmapData *>(p_instance->base_data);

		RSG::light_storage->lightmap_instance_set_transform(lightmap->instance, *instance_xform);
	} else if (p_instance->base_type == RSE::INSTANCE_VOXEL_GI) {
		InstanceVoxelGIData *voxel_gi = static_cast<InstanceVoxelGIData *>(p_instance->base_data);

		scene_render->voxel_gi_instance_set_transform_to_data(voxel_gi->probe_instance, *instance_xform);
	} else if (p_instance->base_type == RSE::INSTANCE_PARTICLES) {
		RSG::particles_storage->particles_set_emission_transform(p_instance->base, *instance_xform);
	} else if (p_instance->base_type == RSE::INSTANCE_PARTICLES_COLLISION) {
		InstanceParticlesCollisionData *collision = static_cast<InstanceParticlesCollisionData *>(p_instance->base_data);

		//remove materials no longer used and un-own them
		if (RSG::particles_storage->particles_collision_is_heightfield(p_instance->base)) {
			heightfield_particle_colliders_update_list.insert(p_instance);
		}
		RSG::particles_storage->particles_collision_instance_set_transform(collision->instance, *instance_xform);
		collision->cull_mask = RSG::particles_storage->particles_collision_get_cull_mask(p_instance->base);
	} else if (p_instance->base_type == RSE::INSTANCE_FOG_VOLUME) {
		InstanceFogVolumeData *volume = static_cast<InstanceFogVolumeData *>(p_instance->base_data);
		scene_render->fog_volume_instance_set_transform(volume->instance, *instance_xform);
	} else if (p_instance->base_type == RSE::INSTANCE_OCCLUDER) {
		if (p_instance->scenario) {
			RendererSceneOcclusionCull::get_singleton()->scenario_set_instance(p_instance->scenario->self, p_instance->self, p_instance->base, *instance_xform, p_instance->visible);
		}
	} else if (p_instance->base_type == RSE::INSTANCE_NONE) {
		return;
	}

	if (!p_instance->aabb.has_surface()) {
		return;
	}

	if (p_instance->base_type == RSE::INSTANCE_LIGHTMAP) {
		//if this moved, update the captured objects
		InstanceLightmapData *lightmap_data = static_cast<InstanceLightmapData *>(p_instance->base_data);
		//erase dependencies, since no longer a lightmap

		for (Instance *E : lightmap_data->geometries) {
			Instance *geom = E;
			_instance_queue_update(geom, true, false);
		}
	}

	AABB new_aabb;
	new_aabb = instance_xform->xform(p_instance->aabb);
	p_instance->transformed_aabb = new_aabb;

	if ((1 << p_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) {
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(p_instance->base_data);
		//make sure lights are updated if it casts shadow

		if (geom->can_cast_shadows) {
			for (const Instance *E : geom->lights) {
				InstanceLightData *light = static_cast<InstanceLightData *>(E->base_data);
				light->make_shadow_dirty();
			}
		}

		if (!p_instance->lightmap && geom->lightmap_captures.size()) {
			//affected by lightmap captures, must update capture info!
			_update_instance_lightmap_captures(p_instance);
		} else {
			if (!p_instance->lightmap_sh.is_empty()) {
				p_instance->lightmap_sh.clear(); //don't need SH
				p_instance->lightmap_target_sh.clear(); //don't need SH
				ERR_FAIL_NULL(geom->geometry_instance);
				geom->geometry_instance->set_lightmap_capture(nullptr);
			}
		}

		ERR_FAIL_NULL(geom->geometry_instance);

		geom->geometry_instance->set_transform(*instance_xform, p_instance->aabb, p_instance->transformed_aabb);
		if (p_instance->teleported) {
			geom->geometry_instance->reset_motion_vectors();
		}
	}

	// note: we had to remove is equal approx check here, it meant that det == 0.000004 won't work, which is the case for some of our scenes.
	if (p_instance->scenario == nullptr || !p_instance->visible || instance_xform->basis.determinant() == 0) {
		p_instance->prev_transformed_aabb = p_instance->transformed_aabb;
		return;
	}

	//quantize to improve moving object performance
	AABB bvh_aabb = p_instance->transformed_aabb;

	if (p_instance->indexer_id.is_valid() && bvh_aabb != p_instance->prev_transformed_aabb) {
		//assume motion, see if bounds need to be quantized
		AABB motion_aabb = bvh_aabb.merge(p_instance->prev_transformed_aabb);
		float motion_longest_axis = motion_aabb.get_longest_axis_size();
		float longest_axis = p_instance->transformed_aabb.get_longest_axis_size();

		if (motion_longest_axis < longest_axis * 2) {
			//moved but not a lot, use motion aabb quantizing
			float quantize_size = Math::pow(2.0, Math::ceil(Math::log(motion_longest_axis) / Math::log(2.0))) * 0.5; //one fifth
			bvh_aabb.quantize(quantize_size);
		}
	}

	if (!p_instance->indexer_id.is_valid()) {
		if ((1 << p_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) {
			p_instance->indexer_id = p_instance->scenario->indexers[Scenario::INDEXER_GEOMETRY].insert(bvh_aabb, p_instance);
		} else {
			p_instance->indexer_id = p_instance->scenario->indexers[Scenario::INDEXER_VOLUMES].insert(bvh_aabb, p_instance);
		}

		p_instance->array_index = p_instance->scenario->instance_data.size();
		InstanceData idata;
		idata.instance = p_instance;
		idata.layer_mask = p_instance->layer_mask;
		idata.flags = p_instance->base_type; //changing it means de-indexing, so this never needs to be changed later
		idata.base_rid = p_instance->base;
		idata.parent_array_index = p_instance->visibility_parent ? p_instance->visibility_parent->array_index : -1;
		idata.visibility_index = p_instance->visibility_index;
		idata.occlusion_timeout = 0;

		for (Instance *E : p_instance->visibility_dependencies) {
			Instance *dep_instance = E;
			if (dep_instance->array_index != -1) {
				dep_instance->scenario->instance_data[dep_instance->array_index].parent_array_index = p_instance->array_index;
			}
		}

		switch (p_instance->base_type) {
			case RSE::INSTANCE_MESH:
			case RSE::INSTANCE_MULTIMESH:
			case RSE::INSTANCE_PARTICLES: {
				InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(p_instance->base_data);
				idata.instance_geometry = geom->geometry_instance;
			} break;
			case RSE::INSTANCE_LIGHT: {
				InstanceLightData *light_data = static_cast<InstanceLightData *>(p_instance->base_data);
				idata.instance_data_rid = light_data->instance.get_id();
				light_data->uses_projector = RSG::light_storage->light_has_projector(p_instance->base);
				light_data->uses_softshadow = RSG::light_storage->light_get_type(p_instance->base) == RSE::LIGHT_AREA || RSG::light_storage->light_get_param(p_instance->base, RSE::LIGHT_PARAM_SIZE) > CMP_EPSILON;
			} break;
			case RSE::INSTANCE_REFLECTION_PROBE: {
				idata.instance_data_rid = static_cast<InstanceReflectionProbeData *>(p_instance->base_data)->instance.get_id();
			} break;
			case RSE::INSTANCE_DECAL: {
				idata.instance_data_rid = static_cast<InstanceDecalData *>(p_instance->base_data)->instance.get_id();
			} break;
			case RSE::INSTANCE_LIGHTMAP: {
				idata.instance_data_rid = static_cast<InstanceLightmapData *>(p_instance->base_data)->instance.get_id();
			} break;
			case RSE::INSTANCE_VOXEL_GI: {
				idata.instance_data_rid = static_cast<InstanceVoxelGIData *>(p_instance->base_data)->probe_instance.get_id();
			} break;
			case RSE::INSTANCE_FOG_VOLUME: {
				idata.instance_data_rid = static_cast<InstanceFogVolumeData *>(p_instance->base_data)->instance.get_id();
			} break;
			case RSE::INSTANCE_VISIBLITY_NOTIFIER: {
				idata.visibility_notifier = static_cast<InstanceVisibilityNotifierData *>(p_instance->base_data);
			} break;
			default: {
			}
		}

		if (p_instance->base_type == RSE::INSTANCE_REFLECTION_PROBE) {
			//always dirty when added
			idata.flags |= InstanceData::FLAG_REFLECTION_PROBE_DIRTY;
		}
		if (p_instance->cast_shadows != RSE::SHADOW_CASTING_SETTING_OFF) {
			idata.flags |= InstanceData::FLAG_CAST_SHADOWS;
		}
		if (p_instance->cast_shadows == RSE::SHADOW_CASTING_SETTING_SHADOWS_ONLY) {
			idata.flags |= InstanceData::FLAG_CAST_SHADOWS_ONLY;
		}
		if (p_instance->redraw_if_visible) {
			idata.flags |= InstanceData::FLAG_REDRAW_IF_VISIBLE;
		}
		// dirty flags should not be set here, since no pairing has happened
		if (p_instance->baked_light) {
			idata.flags |= InstanceData::FLAG_USES_BAKED_LIGHT;
		}
		if (p_instance->mesh_instance.is_valid()) {
			idata.flags |= InstanceData::FLAG_USES_MESH_INSTANCE;
		}
		if (p_instance->ignore_occlusion_culling) {
			idata.flags |= InstanceData::FLAG_IGNORE_OCCLUSION_CULLING;
		}
		if (p_instance->ignore_all_culling) {
			idata.flags |= InstanceData::FLAG_IGNORE_ALL_CULLING;
		}
		if (p_instance->fellow_hlod_role == RenderingServer::FELLOW_HLOD_PROXY) {
			idata.flags |= InstanceData::FLAG_FELLOW_HLOD_PROXY;
		} else if (p_instance->fellow_hlod_role == RenderingServer::FELLOW_HLOD_MEMBER) {
			idata.flags |= InstanceData::FLAG_FELLOW_HLOD_MEMBER;
		}

		p_instance->scenario->instance_data.push_back(idata);
		p_instance->scenario->instance_aabbs.push_back(InstanceBounds(p_instance->transformed_aabb));
		_fellow_vsm_sync_instance_data(p_instance); // decision 0396
		_update_instance_visibility_dependencies(p_instance);
	} else {
		if ((1 << p_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) {
			p_instance->scenario->indexers[Scenario::INDEXER_GEOMETRY].update(p_instance->indexer_id, bvh_aabb);
		} else {
			p_instance->scenario->indexers[Scenario::INDEXER_VOLUMES].update(p_instance->indexer_id, bvh_aabb);
		}
		p_instance->scenario->instance_aabbs[p_instance->array_index] = InstanceBounds(p_instance->transformed_aabb);
	}

	if (p_instance->visibility_index != -1) {
		p_instance->scenario->instance_visibility[p_instance->visibility_index].position = p_instance->transformed_aabb.get_center();
	}

	//move instance and repair
	pair_pass++;

	PairInstances pair;

	pair.instance = p_instance;
	pair.pair_allocator = &pair_allocator;
	pair.pair_pass = pair_pass;
	pair.pair_mask = 0;

	if ((1 << p_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) {
		pair.pair_mask |= 1 << RSE::INSTANCE_LIGHT;
		pair.pair_mask |= 1 << RSE::INSTANCE_VOXEL_GI;
		pair.pair_mask |= 1 << RSE::INSTANCE_LIGHTMAP;
		if (p_instance->base_type == RSE::INSTANCE_PARTICLES) {
			pair.pair_mask |= 1 << RSE::INSTANCE_PARTICLES_COLLISION;
		}

		pair.pair_mask |= geometry_instance_pair_mask;

		pair.bvh2 = &p_instance->scenario->indexers[Scenario::INDEXER_VOLUMES];
	} else if (p_instance->base_type == RSE::INSTANCE_LIGHT) {
		pair.pair_mask |= RSE::INSTANCE_GEOMETRY_MASK;
		pair.bvh = &p_instance->scenario->indexers[Scenario::INDEXER_GEOMETRY];

		RSE::LightBakeMode bake_mode = RSG::light_storage->light_get_bake_mode(p_instance->base);
		if (bake_mode == RSE::LIGHT_BAKE_STATIC || bake_mode == RSE::LIGHT_BAKE_DYNAMIC) {
			pair.pair_mask |= (1 << RSE::INSTANCE_VOXEL_GI);
			pair.bvh2 = &p_instance->scenario->indexers[Scenario::INDEXER_VOLUMES];
		}
	} else if (p_instance->base_type == RSE::INSTANCE_LIGHTMAP) {
		pair.pair_mask = RSE::INSTANCE_GEOMETRY_MASK;
		pair.bvh = &p_instance->scenario->indexers[Scenario::INDEXER_GEOMETRY];
	} else if (geometry_instance_pair_mask & (1 << RSE::INSTANCE_REFLECTION_PROBE) && (p_instance->base_type == RSE::INSTANCE_REFLECTION_PROBE)) {
		pair.pair_mask = RSE::INSTANCE_GEOMETRY_MASK;
		pair.bvh = &p_instance->scenario->indexers[Scenario::INDEXER_GEOMETRY];
	} else if (geometry_instance_pair_mask & (1 << RSE::INSTANCE_DECAL) && (p_instance->base_type == RSE::INSTANCE_DECAL)) {
		pair.pair_mask = RSE::INSTANCE_GEOMETRY_MASK;
		pair.bvh = &p_instance->scenario->indexers[Scenario::INDEXER_GEOMETRY];
	} else if (p_instance->base_type == RSE::INSTANCE_PARTICLES_COLLISION) {
		pair.pair_mask = (1 << RSE::INSTANCE_PARTICLES);
		pair.bvh = &p_instance->scenario->indexers[Scenario::INDEXER_GEOMETRY];
	} else if (p_instance->base_type == RSE::INSTANCE_VOXEL_GI) {
		//lights and geometries
		pair.pair_mask = RSE::INSTANCE_GEOMETRY_MASK | (1 << RSE::INSTANCE_LIGHT);
		pair.bvh = &p_instance->scenario->indexers[Scenario::INDEXER_GEOMETRY];
		pair.bvh2 = &p_instance->scenario->indexers[Scenario::INDEXER_VOLUMES];
	}

	pair.pair();

	if (fellow_gi_after && !(p_instance->transformed_aabb == fellow_gi_before)) {
		_fellow_gi_log(p_instance, p_instance->transformed_aabb, fellow_gi_event_frame); // decision 0397
	}
	p_instance->prev_transformed_aabb = p_instance->transformed_aabb;
}

void RendererSceneCull::_unpair_instance(Instance *p_instance) {
	if (!p_instance->indexer_id.is_valid()) {
		return; //nothing to do
	}
	if (Fellow::sdfgi_follow_changes() && _fellow_gi_relevant(p_instance)) {
		// Leaves the scene (hidden, its base or scenario changed): its box (decision 0397); put off when it changes too
		// often (instance_set_scenario logs what is put off when the instance leaves its scenario).
		if (_fellow_gi_allowed(p_instance, RSG::rasterizer->get_frame_number())) {
			_fellow_gi_log(p_instance, _fellow_gi_take_pending(p_instance, p_instance->transformed_aabb));
		} else {
			_fellow_gi_defer(p_instance, p_instance->transformed_aabb);
		}
	}

	_fellow_shadow_instance_changed(p_instance); // leaves the scenario: must disappear from shadow caches

	while (p_instance->pairs.first()) {
		InstancePair *pair = p_instance->pairs.first()->self();
		Instance *other_instance = p_instance == pair->a ? pair->b : pair->a;
		_instance_unpair(p_instance, other_instance);
		pair_allocator.free(pair);
	}

	if ((1 << p_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) {
		p_instance->scenario->indexers[Scenario::INDEXER_GEOMETRY].remove(p_instance->indexer_id);
	} else {
		p_instance->scenario->indexers[Scenario::INDEXER_VOLUMES].remove(p_instance->indexer_id);
	}

	p_instance->indexer_id = DynamicBVH::ID();

	//replace this by last
	int32_t swap_with_index = p_instance->scenario->instance_data.size() - 1;
	if (swap_with_index != p_instance->array_index) {
		Instance *swapped_instance = p_instance->scenario->instance_data[swap_with_index].instance;
		swapped_instance->array_index = p_instance->array_index; //swap
		p_instance->scenario->instance_data[p_instance->array_index] = p_instance->scenario->instance_data[swap_with_index];
		p_instance->scenario->instance_aabbs[p_instance->array_index] = p_instance->scenario->instance_aabbs[swap_with_index];

		if (swapped_instance->visibility_index != -1) {
			swapped_instance->scenario->instance_visibility[swapped_instance->visibility_index].array_index = swapped_instance->array_index;
		}

		for (Instance *E : swapped_instance->visibility_dependencies) {
			Instance *dep_instance = E;
			if (dep_instance != p_instance && dep_instance->array_index != -1) {
				dep_instance->scenario->instance_data[dep_instance->array_index].parent_array_index = swapped_instance->array_index;
			}
		}
	}

	// pop last
	p_instance->scenario->instance_data.pop_back();
	p_instance->scenario->instance_aabbs.pop_back();

	//uninitialize
	p_instance->array_index = -1;
	if ((1 << p_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) {
		// Clear these now because the InstanceData containing the dirty flags is gone
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(p_instance->base_data);
		ERR_FAIL_NULL(geom->geometry_instance);

		geom->geometry_instance->clear_light_instances();
		geom->geometry_instance->pair_reflection_probe_instances(nullptr, 0);
		geom->geometry_instance->pair_decal_instances(nullptr, 0);
		geom->geometry_instance->pair_voxel_gi_instances(nullptr, 0);
	}

	for (Instance *E : p_instance->visibility_dependencies) {
		Instance *dep_instance = E;
		if (dep_instance->array_index != -1) {
			dep_instance->scenario->instance_data[dep_instance->array_index].parent_array_index = -1;
			if ((1 << dep_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) {
				dep_instance->scenario->instance_data[dep_instance->array_index].instance_geometry->set_parent_fade_alpha(1.0f);
			}
		}
	}

	_update_instance_visibility_dependencies(p_instance);
}

void RendererSceneCull::_update_instance_aabb(Instance *p_instance) const {
	AABB new_aabb;

	ERR_FAIL_COND(p_instance->base_type != RSE::INSTANCE_NONE && !p_instance->base.is_valid());

	switch (p_instance->base_type) {
		case RSE::INSTANCE_NONE: {
			// do nothing
		} break;
		case RSE::INSTANCE_MESH: {
			if (p_instance->custom_aabb) {
				new_aabb = *p_instance->custom_aabb;
			} else {
				new_aabb = RSG::mesh_storage->mesh_get_aabb(p_instance->base, p_instance->skeleton);
			}

		} break;

		case RSE::INSTANCE_MULTIMESH: {
			if (p_instance->custom_aabb) {
				new_aabb = *p_instance->custom_aabb;
			} else {
				new_aabb = RSG::mesh_storage->multimesh_get_aabb(p_instance->base);
			}

		} break;
		case RSE::INSTANCE_PARTICLES: {
			if (p_instance->custom_aabb) {
				new_aabb = *p_instance->custom_aabb;
			} else {
				new_aabb = RSG::particles_storage->particles_get_aabb(p_instance->base);
			}

		} break;
		case RSE::INSTANCE_PARTICLES_COLLISION: {
			new_aabb = RSG::particles_storage->particles_collision_get_aabb(p_instance->base);

		} break;
		case RSE::INSTANCE_FOG_VOLUME: {
			new_aabb = RSG::fog->fog_volume_get_aabb(p_instance->base);
		} break;
		case RSE::INSTANCE_VISIBLITY_NOTIFIER: {
			new_aabb = RSG::utilities->visibility_notifier_get_aabb(p_instance->base);
		} break;
		case RSE::INSTANCE_LIGHT: {
			new_aabb = RSG::light_storage->light_get_aabb(p_instance->base);

		} break;
		case RSE::INSTANCE_REFLECTION_PROBE: {
			new_aabb = RSG::light_storage->reflection_probe_get_aabb(p_instance->base);

		} break;
		case RSE::INSTANCE_DECAL: {
			new_aabb = RSG::texture_storage->decal_get_aabb(p_instance->base);

		} break;
		case RSE::INSTANCE_VOXEL_GI: {
			new_aabb = RSG::gi->voxel_gi_get_bounds(p_instance->base);

		} break;
		case RSE::INSTANCE_LIGHTMAP: {
			new_aabb = RSG::light_storage->lightmap_get_aabb(p_instance->base);

		} break;
		default: {
		}
	}

	if (p_instance->extra_margin) {
		new_aabb.grow_by(p_instance->extra_margin);
	}

	p_instance->aabb = new_aabb;
}

void RendererSceneCull::_update_instance_lightmap_captures(Instance *p_instance) const {
	bool first_set = p_instance->lightmap_sh.is_empty();
	p_instance->lightmap_sh.resize(9); //using SH
	p_instance->lightmap_target_sh.resize(9); //using SH
	Color *instance_sh = p_instance->lightmap_target_sh.ptrw();
	bool inside = false;
	Color accum_sh[9];
	float accum_blend = 0.0;

	InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(p_instance->base_data);
	// Don't blend if only one lightmap affects the dynamic object.
	// This prevents ambient light from being pure black until the object has fully entered the LightmapGI's AABB.
	const bool use_blending = geom->lightmap_captures.size() >= 2;

	for (Instance *E : geom->lightmap_captures) {
		Instance *lightmap = E;

		bool interior = RSG::light_storage->lightmap_is_interior(lightmap->base);

		if (inside && !interior) {
			continue; //we are inside, ignore exteriors
		}

		Transform3D to_bounds = lightmap->transform.affine_inverse();
		Vector3 center = p_instance->transform.xform(p_instance->aabb.get_center()); //use aabb center

		Vector3 lm_pos = to_bounds.xform(center);

		AABB bounds = RSG::light_storage->lightmap_get_aabb(lightmap->base);

		Color sh[9];
		RSG::light_storage->lightmap_tap_sh_light(lightmap->base, lm_pos, sh);

		//rotate it
		Basis rot = lightmap->transform.basis.orthonormalized();
		for (int i = 0; i < 3; i++) {
			real_t csh[9];
			for (int j = 0; j < 9; j++) {
				csh[j] = sh[j][i];
			}
			rot.rotate_sh(csh);
			for (int j = 0; j < 9; j++) {
				sh[j][i] = csh[j];
			}
		}

		Vector3 inner_pos = ((lm_pos - bounds.position) / bounds.size) * 2.0 - Vector3(1.0, 1.0, 1.0);

		real_t blend = 1.0;
		if (use_blending) {
			blend = MAX(Math::abs(inner_pos.x), MAX(Math::abs(inner_pos.y), Math::abs(inner_pos.z)));
			// Make blend more rounded.
			blend = Math::lerp(inner_pos.length(), blend, blend);
			blend *= blend;
			blend = MAX(0.0, 1.0 - blend);
		}

		if (interior && !inside) {
			//do not blend, just replace
			for (int j = 0; j < 9; j++) {
				accum_sh[j] = sh[j] * blend;
			}
			accum_blend = blend;
			inside = true;
		} else {
			for (int j = 0; j < 9; j++) {
				accum_sh[j] += sh[j] * blend;
			}
			accum_blend += blend;
		}
	}

	if (accum_blend > 0.0) {
		for (int j = 0; j < 9; j++) {
			instance_sh[j] = accum_sh[j] / accum_blend;
			if (first_set) {
				p_instance->lightmap_sh.write[j] = instance_sh[j];
			}
		}
	}

	ERR_FAIL_NULL(geom->geometry_instance);
	geom->geometry_instance->set_lightmap_capture(p_instance->lightmap_sh.ptr());
}

void RendererSceneCull::_light_instance_setup_directional_shadow(int p_shadow_index, Instance *p_instance, const Transform3D p_cam_transform, const Projection &p_cam_projection, bool p_cam_orthogonal, bool p_cam_vaspect) {
	InstanceLightData *light = static_cast<InstanceLightData *>(p_instance->base_data);

	Transform3D light_transform = p_instance->transform;
	light_transform.orthonormalize(); //scale does not count on lights

	real_t max_distance = p_cam_projection.get_z_far();
	real_t shadow_max = RSG::light_storage->light_get_param(p_instance->base, RSE::LIGHT_PARAM_SHADOW_MAX_DISTANCE);
	if (shadow_max > 0 && !p_cam_orthogonal) { //its impractical (and leads to unwanted behaviors) to set max distance in orthogonal camera
		max_distance = MIN(shadow_max, max_distance);
	}
	max_distance = MAX(max_distance, p_cam_projection.get_z_near() + 0.001);
	real_t min_distance = MIN(p_cam_projection.get_z_near(), max_distance);
	if (fellow_depth_fit_now.use && !p_cam_orthogonal) {
		// FellowEngine depth-fitted sun shadows (decision 0388): the cascades span what the view showed a few frames ago
		// — its farthest surface past which the shadow fades only beyond (the fade starts at fade_start of the range),
		// with a margin, and its nearest — in steps of a quarter octave (a range that changes every frame would move the
		// texels: shimmer), only ever narrower than stock's.
		const real_t fade_start = CLAMP(RSG::light_storage->light_get_param(p_instance->base, RSE::LIGHT_PARAM_SHADOW_FADE_START), real_t(0.1), real_t(0.999));
		const real_t step = Math::pow(real_t(2.0), real_t(0.25));
		const real_t far_want = MAX(real_t(fellow_depth_fit_now.farthest) * real_t(1.1), real_t(fellow_depth_fit_now.farthest) / fade_start * real_t(1.02));
		const real_t far_q = Math::pow(step, Math::ceil(Math::log(MAX(far_want, real_t(0.01))) / Math::log(step)));
		if (far_q < max_distance) {
			max_distance = MAX(far_q, min_distance + real_t(0.5));
		}
		const real_t near_want = real_t(fellow_depth_fit_now.nearest) / real_t(1.5);
		if (near_want > min_distance) {
			const real_t near_q = Math::pow(step, Math::floor(Math::log(near_want) / Math::log(step)));
			min_distance = CLAMP(near_q, min_distance, max_distance * real_t(0.25));
		}
	}

	real_t pancake_size = RSG::light_storage->light_get_param(p_instance->base, RSE::LIGHT_PARAM_SHADOW_PANCAKE_SIZE);

	real_t range = max_distance - min_distance;

	int splits = 0;
	switch (RSG::light_storage->light_directional_get_shadow_mode(p_instance->base)) {
		case RSE::LIGHT_DIRECTIONAL_SHADOW_ORTHOGONAL:
			splits = 1;
			break;
		case RSE::LIGHT_DIRECTIONAL_SHADOW_PARALLEL_2_SPLITS:
			splits = 2;
			break;
		case RSE::LIGHT_DIRECTIONAL_SHADOW_PARALLEL_4_SPLITS:
			splits = 4;
			break;
	}

	real_t distances[5];

	distances[0] = min_distance;
	for (int i = 0; i < splits; i++) {
		distances[i + 1] = min_distance + RSG::light_storage->light_get_param(p_instance->base, RSE::LightParam(RSE::LIGHT_PARAM_SHADOW_SPLIT_1_OFFSET + i)) * range;
	};

	distances[splits] = max_distance;

	// For later tight culling, the light culler needs to know the details of the directional light (FellowEngine,
	// decision 0388: and the cascades' distances, when they were fitted to the view's depths).
	if (fellow_depth_fit_now.use && !p_cam_orthogonal) {
		light_culler->fellow_set_directional_distances(distances, splits);
	}
	light_culler->prepare_directional_light(p_instance, p_shadow_index);

	real_t texture_size = RSG::light_storage->get_directional_light_shadow_size(light->instance);

	bool overlap = RSG::light_storage->light_directional_get_blend_splits(p_instance->base);

	cull.shadow_count = p_shadow_index + 1;
	cull.shadows[p_shadow_index].cascade_count = splits;
	cull.shadows[p_shadow_index].light_instance = light->instance;
	cull.shadows[p_shadow_index].caster_mask = RSG::light_storage->light_get_shadow_caster_mask(p_instance->base);

	for (int i = 0; i < splits; i++) {
		RENDER_TIMESTAMP("Cull DirectionalLight3D, Split " + itos(i));

		// setup a camera matrix for that range!
		Projection camera_matrix;

		real_t aspect = p_cam_projection.get_aspect();

		if (p_cam_orthogonal) {
			Vector2 vp_he = p_cam_projection.get_viewport_half_extents();

			camera_matrix.set_orthogonal(vp_he.y * 2.0, aspect, distances[(i == 0 || !overlap) ? i : i - 1], distances[i + 1], false);
		} else {
			real_t fov = p_cam_projection.get_fov(); //this is actually yfov, because set aspect tries to keep it
			camera_matrix.set_perspective(fov, aspect, distances[(i == 0 || !overlap) ? i : i - 1], distances[i + 1], true);
		}

		//obtain the frustum endpoints

		Vector3 endpoints[8]; // frustum plane endpoints
		bool res = camera_matrix.get_endpoints(p_cam_transform, endpoints);
		ERR_CONTINUE(!res);

		// obtain the light frustum ranges (given endpoints)

		Transform3D transform = light_transform; //discard scale and stabilize light

		Vector3 x_vec = transform.basis.get_column(Vector3::AXIS_X).normalized();
		Vector3 y_vec = transform.basis.get_column(Vector3::AXIS_Y).normalized();
		Vector3 z_vec = transform.basis.get_column(Vector3::AXIS_Z).normalized();
		//z_vec points against the camera, like in default opengl

		real_t x_min = 0.f, x_max = 0.f;
		real_t y_min = 0.f, y_max = 0.f;
		real_t z_min = 0.f, z_max = 0.f;

		// FIXME: z_max_cam is defined, computed, but not used below when setting up
		// ortho_camera. Commented out for now to fix warnings but should be investigated.
		real_t x_min_cam = 0.f, x_max_cam = 0.f;
		real_t y_min_cam = 0.f, y_max_cam = 0.f;
		real_t z_min_cam = 0.f;
		//real_t z_max_cam = 0.f;

		//real_t bias_scale = 1.0;
		//real_t aspect_bias_scale = 1.0;

		//used for culling

		for (int j = 0; j < 8; j++) {
			real_t d_x = x_vec.dot(endpoints[j]);
			real_t d_y = y_vec.dot(endpoints[j]);
			real_t d_z = z_vec.dot(endpoints[j]);

			if (j == 0 || d_x < x_min) {
				x_min = d_x;
			}
			if (j == 0 || d_x > x_max) {
				x_max = d_x;
			}

			if (j == 0 || d_y < y_min) {
				y_min = d_y;
			}
			if (j == 0 || d_y > y_max) {
				y_max = d_y;
			}

			if (j == 0 || d_z < z_min) {
				z_min = d_z;
			}
			if (j == 0 || d_z > z_max) {
				z_max = d_z;
			}
		}

		real_t radius = 0;
		real_t soft_shadow_expand = 0;
		Vector3 center;

		{
			//camera viewport stuff

			for (int j = 0; j < 8; j++) {
				center += endpoints[j];
			}
			center /= 8.0;

			//center=x_vec*(x_max-x_min)*0.5 + y_vec*(y_max-y_min)*0.5 + z_vec*(z_max-z_min)*0.5;

			for (int j = 0; j < 8; j++) {
				real_t d = center.distance_to(endpoints[j]);
				if (d > radius) {
					radius = d;
				}
			}

			radius *= texture_size / (texture_size - 2.0); //add a texel by each side

			z_min_cam = z_vec.dot(center) - radius;

			{
				float soft_shadow_angle = RSG::light_storage->light_get_param(p_instance->base, RSE::LIGHT_PARAM_SIZE);

				if (soft_shadow_angle > 0.0) {
					float z_range = (z_vec.dot(center) + radius + pancake_size) - z_min_cam;
					soft_shadow_expand = Math::tan(Math::deg_to_rad(soft_shadow_angle)) * z_range;

					x_max += soft_shadow_expand;
					y_max += soft_shadow_expand;

					x_min -= soft_shadow_expand;
					y_min -= soft_shadow_expand;
				}
			}

			// This trick here is what stabilizes the shadow (make potential jaggies to not move)
			// at the cost of some wasted resolution. Still, the quality increase is very well worth it.
			const real_t unit = (radius + soft_shadow_expand) * 4.0 / texture_size;
			x_max_cam = Math::snapped(x_vec.dot(center) + radius + soft_shadow_expand, unit);
			x_min_cam = Math::snapped(x_vec.dot(center) - radius - soft_shadow_expand, unit);
			y_max_cam = Math::snapped(y_vec.dot(center) + radius + soft_shadow_expand, unit);
			y_min_cam = Math::snapped(y_vec.dot(center) - radius - soft_shadow_expand, unit);

			FellowCascadeWork &fellow_work = fellow_cascade_work[p_shadow_index][i];
			if (fellow_work.cache != nullptr) {
				// FellowEngine directional shadow cache: the stock rect is texture_size texels of size unit / 2 (its
				// width 2 * (radius + expand) is exactly texture_size / 2 units) with the origin on a 2-texel lattice
				// fixed in light space. Record the lattice position: the cache lives on the same lattice, so it maps
				// to the cascade by an integer texel offset and the cascade itself stays exactly the stock one.
				fellow_work.t = unit * 0.5;
				fellow_work.ix = 2 * (int64_t)Math::round(x_min_cam / unit);
				fellow_work.iy = 2 * (int64_t)Math::round(y_min_cam / unit);
				fellow_work.n = (int32_t)texture_size;
				// In rare frames float rounding snaps one edge a unit off, so the rect is 2 texels wider/narrower:
				// such a frame cannot use the cache (texels would not line up) and is rendered the stock way.
				fellow_work.regular = Math::abs((x_max_cam - x_min_cam) - (real_t)texture_size * fellow_work.t) < fellow_work.t * 0.5 && Math::abs((y_max_cam - y_min_cam) - (real_t)texture_size * fellow_work.t) < fellow_work.t * 0.5;
				fellow_work.basis = transform.basis;
				fellow_work.x_vec = x_vec;
				fellow_work.y_vec = y_vec;
				fellow_work.z_vec = z_vec;
				fellow_work.cam_pos = p_cam_transform.origin;
			}
		}

		//now that we know all ranges, we can proceed to make the light frustum planes, for culling octree

		Vector<Plane> light_frustum_planes;
		light_frustum_planes.resize(6);

		//right/left
		light_frustum_planes.write[0] = Plane(x_vec, x_max);
		light_frustum_planes.write[1] = Plane(-x_vec, -x_min);
		//top/bottom
		light_frustum_planes.write[2] = Plane(y_vec, y_max);
		light_frustum_planes.write[3] = Plane(-y_vec, -y_min);
		//near/far
		light_frustum_planes.write[4] = Plane(z_vec, z_max + 1e6);
		light_frustum_planes.write[5] = Plane(-z_vec, -z_min); // z_min is ok, since casters further than far-light plane are not needed

		// a pre pass will need to be needed to determine the actual z-near to be used

		z_max = z_vec.dot(center) + radius + pancake_size;

		if (fellow_cascade_work[p_shadow_index][i].cache != nullptr) {
			fellow_cascade_work[p_shadow_index][i].z_max = z_max;
			fellow_cascade_work[p_shadow_index][i].z_min = z_min_cam;
			fellow_cascade_work[p_shadow_index][i].zfar = z_max - z_min_cam;
		}

		{
			Projection ortho_camera;
			real_t half_x = (x_max_cam - x_min_cam) * 0.5;
			real_t half_y = (y_max_cam - y_min_cam) * 0.5;

			ortho_camera.set_orthogonal(-half_x, half_x, -half_y, half_y, 0, (z_max - z_min_cam));

			Vector2 uv_scale(1.0 / (x_max_cam - x_min_cam), 1.0 / (y_max_cam - y_min_cam));

			Transform3D ortho_transform;
			ortho_transform.basis = transform.basis;
			ortho_transform.origin = x_vec * (x_min_cam + half_x) + y_vec * (y_min_cam + half_y) + z_vec * z_max;

			cull.shadows[p_shadow_index].cascades[i].frustum = Frustum(light_frustum_planes);
			cull.shadows[p_shadow_index].cascades[i].projection = ortho_camera;
			cull.shadows[p_shadow_index].cascades[i].transform = ortho_transform;
			cull.shadows[p_shadow_index].cascades[i].zfar = z_max - z_min_cam;
			cull.shadows[p_shadow_index].cascades[i].split = distances[i + 1];
			cull.shadows[p_shadow_index].cascades[i].shadow_texel_size = radius * 2.0 / texture_size;
			cull.shadows[p_shadow_index].cascades[i].bias_scale = (z_max - z_min_cam);
			cull.shadows[p_shadow_index].cascades[i].range_begin = z_max - z_vec.dot(p_cam_transform.origin);
			cull.shadows[p_shadow_index].cascades[i].uv_scale = uv_scale;
		}
	}
}

/* FellowEngine directional shadow cache (docs/decisions/0004-directional-shadow-cache.md) */

// Cost gate: GPU cost of one shadow draw call (state changes, front end, CPU recording) in primitives, and how long a
// cascade found not to pay off stays stock before it is evaluated again (even if it stays in the evaluated volume).
static constexpr double FELLOW_DRAW_PRIMITIVE_EQUIVALENT = 2000.0;
static constexpr uint64_t FELLOW_UNECONOMIC_FRAMES = 600;

void RendererSceneCull::_fellow_shadow_instance_changed(Instance *p_instance) const {
	if (!((1 << p_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK)) {
		return;
	}
	if (p_instance->cast_shadows == RSE::SHADOW_CASTING_SETTING_OFF) {
		// Not in any shadow map, so in no shadow cache (decision 0158: a terrain's patches the camera sees change as it
		// moves while other patches cast its shadows). Its change frame is left as it is: when it starts casting,
		// instance_geometry_set_cast_shadows_setting() logs it (it is then new to the caches).
		return;
	}
	const uint64_t frame = RSG::rasterizer->get_frame_number();
	const uint64_t prev = p_instance->fellow_change_frame;
	p_instance->fellow_change_frame = frame;
	if (p_instance->scenario != nullptr && p_instance->array_index >= 0) {
		p_instance->scenario->instance_data[p_instance->array_index].fellow_change_frame = uint32_t(frame); // decision 0396
	}
	if (prev == frame || p_instance->scenario == nullptr || p_instance->array_index < 0 || !(Fellow::directional_shadow_cache() || Fellow::positional_shadow_cache() || Fellow::vsm_enabled() || Fellow::vsm_local_enabled())) {
		return;
	}
	if (prev + (uint64_t)Fellow::directional_shadow_cache_static_frames() > frame) {
		return; // It was still dynamic, so no cache can contain it.
	}
	Scenario::FellowShadowInvalidation ev;
	ev.aabb = p_instance->transformed_aabb;
	ev.seq = ++p_instance->scenario->fellow_shadow_event_seq;
	ev.frame = frame;
	ev.prev_change_frame = prev;
	p_instance->scenario->fellow_shadow_invalidations.push_back(ev);
}

void RendererSceneCull::_fellow_shadow_fading(Instance *p_instance, bool p_directional) const {
	// Decision 0260: an instance whose shadow fades (dithered) changes the shadow maps it is in every frame: out of the
	// directional caches (p_directional: a directional light casts shadows), and its positional lights' shadows drawn
	// again (as for a moving instance).
	if (p_directional || Fellow::positional_shadow_cache()) {
		// (Also for the positional caches, decision 0373: a dithered shadow is not static.)
		_fellow_shadow_instance_changed(p_instance);
	}
	if (((1 << p_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) && p_instance->base_data && p_instance->cast_shadows != RSE::SHADOW_CASTING_SETTING_OFF) {
		InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(p_instance->base_data);
		if (geom->can_cast_shadows) {
			for (Instance *light_instance : geom->lights) {
				static_cast<InstanceLightData *>(light_instance->base_data)->make_shadow_dirty();
			}
		}
	}
}

bool RendererSceneCull::_fellow_shadow_cache_events_hit(const Scenario *p_scenario, const FellowDirShadowCache::Cascade &p_cascade, const Vector3 &p_x, const Vector3 &p_y, const Vector3 &p_z, uint64_t p_frame) const {
	const uint64_t static_frames = (uint64_t)Fellow::directional_shadow_cache_static_frames();
	const real_t x0 = (real_t)p_cascade.ix * p_cascade.texel;
	const real_t x1 = (real_t)(p_cascade.ix + p_cascade.size) * p_cascade.texel;
	const real_t y0 = (real_t)p_cascade.iy * p_cascade.texel;
	const real_t y1 = (real_t)(p_cascade.iy + p_cascade.size) * p_cascade.texel;
	for (const Scenario::FellowShadowInvalidation &ev : p_scenario->fellow_shadow_invalidations) {
		if (ev.seq <= p_cascade.last_event_seq || ev.prev_change_frame + static_frames > p_cascade.build_frame) {
			continue; // already checked, or the instance was not in this cache
		}
		const Vector3 c = ev.aabb.get_center();
		const Vector3 e = ev.aabb.size * 0.5;
		const real_t cx = p_x.dot(c), cy = p_y.dot(c), cz = p_z.dot(c);
		const real_t ex = Math::abs(p_x.x) * e.x + Math::abs(p_x.y) * e.y + Math::abs(p_x.z) * e.z;
		const real_t ey = Math::abs(p_y.x) * e.x + Math::abs(p_y.y) * e.y + Math::abs(p_y.z) * e.z;
		const real_t ez = Math::abs(p_z.x) * e.x + Math::abs(p_z.y) * e.y + Math::abs(p_z.z) * e.z;
		if (cx + ex < x0 || cx - ex > x1 || cy + ey < y0 || cy - ey > y1 || cz + ez < p_cascade.z_far_plane) {
			continue; // outside the cache column
		}
		return true;
	}
	return false;
}

void RendererSceneCull::_fellow_shadow_cache_decide(int p_shadow_index, uint64_t p_frame, uint32_t p_visible_layers, Scenario *p_scenario) {
	Cull::Shadow &shadow = cull.shadows[p_shadow_index];
	FellowCascadeWork *work = fellow_cascade_work[p_shadow_index];
	for (uint32_t k = 0; k < shadow.cascade_count; k++) {
		shadow.cascades[k].fellow_mode = FELLOW_CASCADE_STOCK;
		shadow.cascades[k].fellow_build_frame = 0;
		shadow.cascades[k].fellow_promotable.set(0);
		shadow.cascades[k].fellow_dynamic.set(0);
		shadow.cascades[k].fellow_measure_stock = false;
		shadow.cascades[k].fellow_stock_static.set(0);
	}
	FellowDirShadowCache *cache = work[0].cache;
	if (cache == nullptr) {
		return;
	}

	if (fellow_budget_frame != p_frame) {
		fellow_budget_frame = p_frame;
		fellow_rebuild_budget = Fellow::directional_shadow_cache_max_rebuilds();
	}

	if (scene_render->fellow_directional_shadow_cache_take_lost(cache->cache_id)) {
		for (FellowDirShadowCache::Cascade &cs : cache->cascades) {
			cs.valid = false;
		}
	}

	const int32_t guard = Fellow::directional_shadow_cache_guard() & ~1; // even: the cascade origin moves in 2-texel steps
	const uint32_t static_frames = (uint32_t)Fellow::directional_shadow_cache_static_frames();
	const real_t lod_travel = Fellow::directional_shadow_cache_lod_travel();
	const int debug_mode = Fellow::directional_shadow_cache_debug_mode();
	const float min_cost = debug_mode == 0 ? Fellow::directional_shadow_cache_min_cost() : 0.0f; // verification modes: no gate
	cache->last_used_frame = p_frame;

	// A rotating light invalidates every cascade every frame: stay stock until it is still for two frames.
	const Basis basis = work[0].basis;
	if (basis != cache->last_light_basis) {
		cache->last_light_basis = basis;
		cache->light_basis_changed_frame = p_frame;
	}
	const bool light_stable = p_frame >= cache->light_basis_changed_frame + 2;

	FellowCascadeCandidate candidates[RendererSceneRender::MAX_DIRECTIONAL_LIGHT_CASCADES];
	int candidate_count = 0;

	for (uint32_t k = 0; k < shadow.cascade_count; k++) {
		FellowDirShadowCache::Cascade &cs = cache->cascades[k];
		FellowCascadeWork &w = work[k];
		Cull::Shadow::Cascade &c = shadow.cascades[k];

		if (!light_stable || cs.cooldown > 0) {
			if (cs.cooldown > 0) {
				cs.cooldown--;
				cs.miss_ema = 0.0f;
			}
			cs.valid = false;
			c.fellow_mode = FELLOW_CASCADE_STOCK;
			continue;
		}

		// The texel size is recomputed every frame and can differ by float rounding (the soft-shadow expansion depends
		// on the cascade's position): a relative 1e-5 means < 0.03 texel of drift across a 2560-texel cache.
		// A larger change means the cascade is being resized (camera FOV / near-far animation): no cache can be reused
		// until it settles, so render it stock without rebuilding (a rebuild per frame would cost more than stock).
		if (w.n != cs.zoom_n || Math::abs(w.t - cs.zoom_texel) > cs.zoom_texel * (real_t)1e-5) {
			cs.zoom_n = w.n;
			cs.zoom_texel = w.t;
			cs.zoom_frame = p_frame;
		}
		if (p_frame < cs.zoom_frame + 2) {
			cs.valid = false;
			cs.uneconomic_until = 0;
			c.fellow_mode = FELLOW_CASCADE_STOCK;
			Fellow::stats().shadow_cache_cascades_unstable.increment();
			continue;
		}

		const bool same_projection = cs.light_basis == basis && cs.cascade_size == w.n && cs.guard == guard && Math::abs(cs.texel - w.t) <= cs.texel * (real_t)1e-5 && cs.visible_layers == p_visible_layers && cs.caster_mask == shadow.caster_mask && cs.lod_travel == lod_travel;
		const int64_t room = cs.size - w.n;
		const int64_t ox = w.ix - cs.ix;
		const int64_t oy = w.iy - cs.iy;
		const bool inside = same_projection && ox >= 0 && oy >= 0 && ox <= room && oy <= room && w.z_max <= cs.z_near_plane && w.z_min >= cs.z_far_plane;

		// Cost gate (see Fellow::directional_shadow_cache_min_cost()): the cache was found not to pay off in this volume.
		if (cs.uneconomic_until > p_frame) {
			if (inside) {
				c.fellow_mode = FELLOW_CASCADE_STOCK;
				Fellow::stats().shadow_cache_cascades_uneconomic.increment();
				continue;
			}
			cs.uneconomic_until = 0; // left the evaluated volume: evaluate again
		}

		if (!w.regular) {
			c.fellow_mode = FELLOW_CASCADE_FALLBACK; // keep the cache, just do not use it this frame
			continue;
		}

		bool ok = cs.valid && inside;
		float margin = 0.0;
		if (ok) {
			real_t travel = w.cam_pos.distance_to(cs.build_cam_pos);
			if (ok && lod_travel > 0.0 && travel > lod_travel) {
				ok = false;
			}
			if (ok && _fellow_shadow_cache_events_hit(p_scenario, cs, w.x_vec, w.y_vec, w.z_vec, p_frame)) {
				ok = false;
				Fellow::stats().shadow_cache_invalidations.increment();
			}
			if (ok) {
				// Invalidation events are kept for 240 frames: a cache not checked against them since (a cascade kept
				// but not used for that long: irregular cascade) may have missed some; it is built again then.
				const LocalVector<Scenario::FellowShadowInvalidation> &events = p_scenario->fellow_shadow_invalidations;
				const uint64_t first_kept = events.is_empty() ? p_scenario->fellow_shadow_event_seq + 1 : events[0].seq;
				if (first_kept > cs.last_event_seq + 1) {
					ok = false;
					Fellow::stats().shadow_cache_invalidations.increment();
				}
			}
			if (ok) {
				const float g = (float)guard;
				const float mx = (float)MIN(ox, room - ox) / g;
				const float my = (float)MIN(oy, room - oy) / g;
				const float mz = (float)(MIN(cs.z_near_plane - w.z_max, w.z_min - cs.z_far_plane) / (g * w.t));
				const float mt = lod_travel > 0.0 ? (float)(1.0 - travel / lod_travel) : 1.0f;
				margin = MIN(MIN(mx, my), MIN(mz, mt));
			}
		}
		cs.last_event_seq = p_scenario->fellow_shadow_event_seq;

		bool measure_stock = false;
		if (ok && !cs.cost_checked && min_cost > 0.0f) {
			uint64_t primitives = 0;
			uint32_t draws = 0;
			if (!cs.stock_measured) {
				measure_stock = true; // count, in this frame's cull, the cached casters stock would draw
			} else if (scene_render->fellow_directional_shadow_cache_get_static_cost(cache->cache_id, k, cs.build_frame, primitives, draws)) {
				cs.cost_checked = true;
				// What the cache saves per frame: the static casters stock draws (camera-dependent tight culling), estimated
				// from the measured cost of the cache's casters (primitive equivalents) and the fraction of them stock
				// draws. What it costs per frame: the copy, one depth texel per cascade texel.
				const double area = (double)w.n * (double)w.n;
				const double fraction = cs.cache_casters > 0 ? MIN(1.0, (double)cs.stock_casters / (double)cs.cache_casters) : 0.0;
				const double cost = ((double)primitives + FELLOW_DRAW_PRIMITIVE_EQUIVALENT * (double)draws) * fraction;
				if (cost < (double)min_cost * area) {
					cs.valid = false;
					cs.uneconomic_until = p_frame + FELLOW_UNECONOMIC_FRAMES;
					c.fellow_mode = FELLOW_CASCADE_STOCK;
					Fellow::stats().shadow_cache_cascades_uneconomic.increment();
					continue;
				}
			}
		}

		if (!ok) {
			cs.valid = false;
			c.fellow_mode = FELLOW_CASCADE_FALLBACK;
			FellowCascadeCandidate &cand = candidates[candidate_count++];
			cand.shadow = p_shadow_index;
			cand.cascade = k;
			cand.priority = (float)k; // nearest cascade first: it covers the most visible pixels
			cand.forced = true;
			cand.kind = 0;
		} else {
			c.fellow_mode = FELLOW_CASCADE_CACHED;
			c.fellow_build_frame = cs.build_frame;
			c.fellow_measure_stock = measure_stock;
			if (margin < 0.5f) {
				FellowCascadeCandidate &cand = candidates[candidate_count++];
				cand.shadow = p_shadow_index;
				cand.cascade = k;
				cand.priority = 10.0f + margin;
				cand.kind = 1;
			} else if (cs.promotable > 0 && p_frame >= cs.last_promotion_frame + 30) {
				// Casters that became static after the cache was built are still drawn every frame; fold them in.
				FellowCascadeCandidate &cand = candidates[candidate_count++];
				cand.shadow = p_shadow_index;
				cand.cascade = k;
				cand.priority = 100.0f - (float)MIN(cs.promotable, 99u) * 0.01f;
				cand.kind = 2;
			}
		}
	}

	if (debug_mode == 1) {
		// Verification: same cascade lattice, but never serve from the cache.
		for (uint32_t k = 0; k < shadow.cascade_count; k++) {
			if (shadow.cascades[k].fellow_mode != FELLOW_CASCADE_STOCK) {
				shadow.cascades[k].fellow_mode = FELLOW_CASCADE_FALLBACK;
				cache->cascades[k].valid = false;
			}
		}
		return;
	}
	if (debug_mode == 2) {
		// Verification: rebuild every cascade every frame.
		candidate_count = 0;
		for (uint32_t k = 0; k < shadow.cascade_count; k++) {
			if (shadow.cascades[k].fellow_mode == FELLOW_CASCADE_STOCK) {
				continue;
			}
			FellowCascadeCandidate &cand = candidates[candidate_count++];
			cand.shadow = p_shadow_index;
			cand.cascade = k;
			cand.priority = (float)k;
			cand.forced = true;
			cand.kind = 0;
		}
		fellow_rebuild_budget = candidate_count;
	}

	// Rebuild the most urgent cascades within the per-frame budget.
	for (int a = 0; a < candidate_count; a++) {
		for (int b = a + 1; b < candidate_count; b++) {
			if (candidates[b].priority < candidates[a].priority) {
				SWAP(candidates[a], candidates[b]);
			}
		}
	}
	for (int a = 0; a < candidate_count && fellow_rebuild_budget > 0; a++) {
		const int k = candidates[a].cascade;
		FellowDirShadowCache::Cascade &cs = cache->cascades[k];
		FellowCascadeWork &w = work[k];
		Cull::Shadow::Cascade &c = shadow.cascades[k];
		fellow_rebuild_budget--;

		cs.valid = true;
		cs.texel = w.t;
		cs.cascade_size = w.n;
		cs.guard = guard;
		cs.size = w.n + 2 * guard;
		cs.ix = w.ix - guard;
		cs.iy = w.iy - guard;
		cs.z_near_plane = w.z_max + (real_t)guard * w.t;
		cs.z_far_plane = w.z_min - (real_t)guard * w.t;
		cs.light_basis = basis;
		cs.visible_layers = p_visible_layers;
		cs.caster_mask = shadow.caster_mask;
		cs.lod_travel = lod_travel;
		cs.build_cam_pos = w.cam_pos;
		cs.build_frame = p_frame;
		cs.cost_checked = false;
		cs.stock_measured = false;
		cs.uneconomic_until = 0;
		cs.last_event_seq = p_scenario->fellow_shadow_event_seq;
		if (candidates[a].kind == 2) {
			cs.last_promotion_frame = p_frame;
		}

		const real_t x0 = (real_t)cs.ix * cs.texel;
		const real_t x1 = (real_t)(cs.ix + cs.size) * cs.texel;
		const real_t y0 = (real_t)cs.iy * cs.texel;
		const real_t y1 = (real_t)(cs.iy + cs.size) * cs.texel;
		Vector<Plane> planes;
		planes.resize(6);
		planes.write[0] = Plane(w.x_vec, x1);
		planes.write[1] = Plane(-w.x_vec, -x0);
		planes.write[2] = Plane(w.y_vec, y1);
		planes.write[3] = Plane(-w.y_vec, -y0);
		planes.write[4] = Plane(w.z_vec, cs.z_near_plane + 1e6); // every caster towards the light (pancaked)
		planes.write[5] = Plane(-w.z_vec, -cs.z_far_plane);
		c.fellow_cache_frustum = Frustum(planes);
		c.fellow_mode = FELLOW_CASCADE_REBUILD;
		c.fellow_build_frame = p_frame;

		switch (candidates[a].kind) {
			case 0:
				Fellow::stats().shadow_cache_rebuilds_forced.increment();
				break;
			case 1:
				Fellow::stats().shadow_cache_rebuilds_proactive.increment();
				break;
			default:
				Fellow::stats().shadow_cache_rebuilds_promotion.increment();
				break;
		}
	}
	(void)static_frames;
}

void RendererSceneCull::_fellow_shadow_cache_fill_render_data(int p_shadow_index, int p_cascade, RendererSceneRender::RenderShadowData &r_data, uint64_t p_frame) {
	r_data.fellow.reset();
	Cull::Shadow::Cascade &c = cull.shadows[p_shadow_index].cascades[p_cascade];
	FellowCascadeWork &w = fellow_cascade_work[p_shadow_index][p_cascade];
	Fellow::Stats &st = Fellow::stats();

	switch (c.fellow_mode) {
		case FELLOW_CASCADE_STOCK:
			st.shadow_cache_cascades_stock.increment();
			break;
		case FELLOW_CASCADE_FALLBACK:
			st.shadow_cache_cascades_fallback.increment();
			break;
		case FELLOW_CASCADE_CACHED:
			st.shadow_cache_cascades_cached.increment();
			break;
		case FELLOW_CASCADE_REBUILD:
			st.shadow_cache_cascades_rebuilt.increment();
			break;
	}

	if (w.cache == nullptr) {
		return;
	}
	FellowDirShadowCache::Cascade &cs = w.cache->cascades[p_cascade];

	// Thrash guard: if this cascade is rarely served from its cache (e.g. a camera that jumps every frame), the
	// rebuilds cost more than they save; fall back to stock rendering for a while. Frames rendered stock on purpose
	// (cooldown, rotating light) do not count.
	if (c.fellow_mode != FELLOW_CASCADE_STOCK) {
		const bool miss = c.fellow_mode != FELLOW_CASCADE_CACHED;
		cs.miss_ema = cs.miss_ema * (15.0f / 16.0f) + (miss ? 1.0f / 16.0f : 0.0f);
		if (cs.miss_ema > 0.75f) {
			cs.cooldown = 120;
			cs.miss_ema = 0.0f;
		}
	}
	cs.promotable = c.fellow_promotable.get();
	if (c.fellow_measure_stock && c.fellow_mode == FELLOW_CASCADE_CACHED) {
		cs.stock_casters = c.fellow_stock_static.get();
		cs.stock_measured = true;
	}

	if (c.fellow_mode < FELLOW_CASCADE_CACHED) {
		return;
	}
	st.shadow_cache_dynamic_casters.add(c.fellow_dynamic.get());

	r_data.fellow.cache_id = w.cache->cache_id;
	r_data.fellow.rebuild = c.fellow_mode == FELLOW_CASCADE_REBUILD;
	r_data.fellow.build_frame = cs.build_frame;
	r_data.fellow.cache_size = cs.size;

	const real_t zf_c = cs.z_near_plane - cs.z_far_plane;
	if (r_data.fellow.rebuild) {
		const real_t half = (real_t)cs.size * cs.texel * 0.5;
		Projection ortho;
		ortho.set_orthogonal(-half, half, -half, half, 0, zf_c);
		Transform3D xform;
		xform.basis = cs.light_basis;
		xform.origin = w.x_vec * ((real_t)cs.ix * cs.texel + half) + w.y_vec * ((real_t)cs.iy * cs.texel + half) + w.z_vec * cs.z_near_plane;
		r_data.fellow.cache_projection = ortho;
		r_data.fellow.cache_transform = xform;
		r_data.fellow.lod_distance_bias = cs.lod_travel;
		r_data.fellow.lod_texel_threshold = Fellow::directional_shadow_cache_texel_lod();
		r_data.fellow.cache_instances.merge_unordered(scene_cull_result.directional_shadows[p_shadow_index].fellow_cache_instances[p_cascade]);
		st.shadow_cache_rebuild_casters.add(r_data.fellow.cache_instances.size());
		cs.cache_casters = (uint32_t)r_data.fellow.cache_instances.size();
	}

	// Texel offset of the cascade rect inside the cache (both are rendered with the same orientation: row 0 = min y).
	r_data.fellow.copy_offset = Vector2i((int32_t)(w.ix - cs.ix), (int32_t)(w.iy - cs.iy));
	// Stored depth is 1 - d / zfar (reverse Z) with d the distance from the near plane (towards the light).
	// Cache near plane is delta further towards the light than the cascade's: d_atlas = d_cache - delta.
	const real_t delta = cs.z_near_plane - w.z_max;
	r_data.fellow.remap_scale = (float)(zf_c / w.zfar);
	r_data.fellow.remap_bias = (float)(1.0 - (zf_c - delta) / w.zfar);
	(void)p_frame;
}

void RendererSceneCull::_fellow_shadow_cache_gc(uint64_t p_frame, bool p_free_all) {
	if (fellow_dir_shadow_caches.is_empty()) {
		return;
	}
	LocalVector<RID> empty_viewports;
	for (KeyValue<RID, HashMap<RID, FellowDirShadowCache>> &vp : fellow_dir_shadow_caches) {
		LocalVector<RID> stale;
		for (KeyValue<RID, FellowDirShadowCache> &E : vp.value) {
			if (p_free_all || E.value.last_used_frame + 120 < p_frame) {
				stale.push_back(E.key);
			}
		}
		for (const RID &rid : stale) {
			scene_render->fellow_directional_shadow_cache_free(vp.value[rid].cache_id);
			vp.value.erase(rid);
		}
		if (vp.value.is_empty()) {
			empty_viewports.push_back(vp.key);
		}
	}
	for (const RID &rid : empty_viewports) {
		fellow_dir_shadow_caches.erase(rid);
	}
}

/* FellowEngine virtual shadow maps (docs/decisions/0396-virtual-shadow-maps.md) */

// Milestone 258: whether this render's cascades of p_light can be left undrawn — the map has every coarse page resident
// from the last frame for this view, its state has lasted (its pages asked for and drawn), the light has not turned,
// the camera has stayed within 2 degrees and half a metre of where it is over the last four frames (the pages a view
// asks for arrive a few frames late: after a turn or a cut the new pixels' pages are missing, and the coarse levels'
// half-metre texels lose small casters' shadows, where the cascades have them), and the renderer marks this view's
// pages. (The volumetric fog reads the map too.)
bool RendererSceneCull::_fellow_vsm_can_replace_cascades(Instance *p_light, RID p_viewport, const Ref<RenderSceneBuffers> &p_render_buffers, RID p_environment, RID p_reflection_probe, const Transform3D &p_cam_transform) const {
	if (!Fellow::vsm_enabled() || !Fellow::vsm_replace_cascades() || Fellow::vsm_coarse_texel() <= 0.0f || p_reflection_probe.is_valid() || !p_viewport.is_valid() || p_render_buffers.is_null() || !scene_render->fellow_vsm_supported() || !scene_render->fellow_vsm_marks(p_render_buffers)) {
		return false;
	}
	FellowVSMState *const *stp = fellow_vsm_states.getptr(p_viewport);
	if (stp == nullptr) {
		return false;
	}
	const FellowVSMState *st = *stp;
	const InstanceLightData *light = static_cast<const InstanceLightData *>(p_light->base_data);
	const Basis lb = p_light->transform.basis.orthonormalized();
	const Vector3 az = lb.get_column(Vector3::AXIS_Z).normalized();
	const Vector3 ax = lb.get_column(Vector3::AXIS_X).normalized();
	if (!(st->coarse_complete && st->stable_frames >= 8 && st->light_instance == light->instance && st->last_frame + 1 >= RSG::rasterizer->get_frame_number() && st->axis_z.dot(az) >= 0.999999f && st->axis_x.dot(ax) >= 0.999999f)) {
		return false;
	}
	if (st->band_levels > 0) {
		// Milestone 260: with the near band resident a turn finds its pages there; only a cut farther than half its finest
		// level's reach since the last frame waits (its band drawn again this frame, complete the next).
		return st->cam_history[st->last_frame & 3].origin.distance_to(p_cam_transform.origin) <= st->band_reach * real_t(0.5);
	}
	const Vector3 forward = -p_cam_transform.basis.get_column(Vector3::AXIS_Z).normalized();
	const real_t cos_limit = Math::cos(Math::deg_to_rad(real_t(2.0)));
	for (int i = 0; i < 4; i++) {
		const Transform3D &h = st->cam_history[i];
		if ((-h.basis.get_column(Vector3::AXIS_Z).normalized()).dot(forward) < cos_limit || h.origin.distance_to(p_cam_transform.origin) > real_t(0.5)) {
			return false;
		}
	}
	return true;
}

void RendererSceneCull::_fellow_vsm_free(RID p_viewport) {
	FellowVSMState **st = fellow_vsm_states.getptr(p_viewport);
	if (st == nullptr) {
		return;
	}
	for (PagedArray<RenderGeometryInstance *> *list : (*st)->pass_lists) {
		list->reset();
		memdelete(list);
	}
	memdelete(*st);
	fellow_vsm_states.erase(p_viewport);
}

// The copies in the instance's InstanceData of what the virtual shadow map's scan needs from the instance (decision 0396).
void RendererSceneCull::_fellow_vsm_sync_instance_data(Instance *p_instance) {
	if (p_instance->scenario == nullptr || p_instance->array_index < 0) {
		return;
	}
	InstanceData &idata = p_instance->scenario->instance_data[p_instance->array_index];
	idata.fellow_change_frame = uint32_t(p_instance->fellow_change_frame);
	idata.flags &= ~(InstanceData::FLAG_FELLOW_SHADOW_NOCACHE | InstanceData::FLAG_FELLOW_SHADOW_NOCACHE_FAR);
	if (((1 << p_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) && p_instance->base_data) {
		const InstanceGeometryData *geom = static_cast<const InstanceGeometryData *>(p_instance->base_data);
		if (!geom->fellow_shadow_cacheable || p_instance->dynamic_gi) {
			idata.flags |= InstanceData::FLAG_FELLOW_SHADOW_NOCACHE;
		}
		if (!geom->fellow_shadow_cacheable_far || p_instance->dynamic_gi) {
			idata.flags |= InstanceData::FLAG_FELLOW_SHADOW_NOCACHE_FAR;
		}
	}
}

void RendererSceneCull::_fellow_vsm_update(const CullData &p_cull_data, Instance *p_light, RID p_viewport, const Ref<RenderSceneBuffers> &p_render_buffers, const Transform3D &p_cam_transform) {
	Fellow::VSMFrame &f = fellow_vsm_frame;
	f.active = false;
	f.passes.clear();
	f.clear_pages.clear();
	f.copy_pages.clear();
	const uint64_t frame = RSG::rasterizer->get_frame_number();

	// States of viewports no longer drawn.
	{
		LocalVector<RID> gone;
		for (const KeyValue<RID, FellowVSMState *> &E : fellow_vsm_states) {
			if (E.value->last_frame + 120 < frame) {
				gone.push_back(E.key);
			}
		}
		for (const RID &vp : gone) {
			_fellow_vsm_free(vp);
		}
	}
	if (p_light == nullptr || p_render_buffers.is_null() || !scene_render->fellow_vsm_supported()) {
		if (p_viewport.is_valid()) {
			_fellow_vsm_free(p_viewport);
		}
		return;
	}

	Scenario *scenario = p_cull_data.scenario;
	InstanceLightData *light = static_cast<InstanceLightData *>(p_light->base_data);
	const RID base = p_light->base;
	const int levels = Fellow::vsm_levels();
	const float texel0 = Fellow::vsm_texel_size();
	// Milestone 264: a caster whose box across the light (its shadow's extent) is under min_caster_texels of a level's
	// texels is neither drawn on that level nor makes its pages there drawn again when it moves, appears or settles.
	const float min_caster_texels = Fellow::vsm_min_caster_texels();
	auto too_small = [&](real_t p_extent, int p_level) -> bool {
		return min_caster_texels > 0.0f && float(p_extent) < min_caster_texels * texel0 * float(1 << p_level);
	};
	const int pool_pages = Fellow::vsm_pool_size() / Fellow::VSM_PAGE;
	constexpr int W = Fellow::VSM_WINDOW;
	constexpr int P = Fellow::VSM_PAGE;

	// Light space: x, y across the light, z towards it (a directional light shines along its -Z).
	const Basis lb = p_light->transform.basis.orthonormalized();
	const Vector3 az = lb.get_column(Vector3::AXIS_Z).normalized();
	const Vector3 ax = lb.get_column(Vector3::AXIS_X).normalized();
	const Vector3 ay = az.cross(ax).normalized();

	FellowVSMState **stp = fellow_vsm_states.getptr(p_viewport);
	FellowVSMState *st = stp ? *stp : nullptr;
	if (st == nullptr) {
		st = memnew(FellowVSMState);
		fellow_vsm_states.insert(p_viewport, st);
	}
	// A new state (nothing resident) when the light turned, the settings or the scenario changed, or invalidation events
	// were forgotten before this state saw them.
	const bool pool_lost = Fellow::vsm_pool_lost_take(p_render_buffers->get_instance_id());
	const bool reset = pool_lost || st->state_id == 0 || st->light_instance != light->instance || st->scenario != scenario || st->levels != levels || st->texel0 != texel0 || st->pool_pages != pool_pages || st->axis_z.dot(az) < 0.999999f || st->axis_x.dot(ax) < 0.999999f || st->last_event_seq < scenario->fellow_shadow_events_dropped_seq;
	if (reset) {
		st->state_id = fellow_vsm_next_state_id++;
		st->light_instance = light->instance;
		st->scenario = scenario;
		st->levels = levels;
		st->texel0 = texel0;
		st->pool_pages = pool_pages;
		st->axis_x = ax;
		st->axis_y = ay;
		st->axis_z = az;
		st->last_event_seq = scenario->fellow_shadow_event_seq;
		for (int l = 0; l < Fellow::VSM_MAX_LEVELS; l++) {
			st->pages[l].clear();
			st->requested[l].clear();
		}
		st->free_phys.clear();
		const uint32_t total = uint32_t(pool_pages) * uint32_t(pool_pages);
		st->free_phys.resize(total);
		for (uint32_t i = 0; i < total; i++) {
			st->free_phys[i] = total - 1 - i; // (popped from the back: page 0 first)
		}
		st->dynamic_prev.clear();
		st->stable_frames = 0;
		st->coarse_complete = false;
	}
	st->last_frame = frame;
	st->stable_frames++;
	st->cam_history[frame & 3] = p_cam_transform;

	f.active = true;
	f.frame = frame;
	f.state_id = st->state_id;
	f.light_instance = light->instance;
	f.levels = levels;
	f.texel0 = texel0;
	f.lod_bias = Fellow::vsm_lod_bias();
	f.max_distance = RSG::light_storage->light_get_param(base, RSE::LIGHT_PARAM_SHADOW_MAX_DISTANCE);
	f.pool_pages = pool_pages;
	f.axis_x = ax;
	f.axis_y = ay;
	f.axis_z = az;
	const Vector3 &co = p_cam_transform.origin;
	f.cam_origin = co;
	const double cu = double(ax.x) * double(co.x) + double(ax.y) * double(co.y) + double(ax.z) * double(co.z);
	const double cv = double(ay.x) * double(co.x) + double(ay.y) * double(co.y) + double(ay.z) * double(co.z);
	const double ch = double(az.x) * double(co.x) + double(az.y) * double(co.y) + double(az.z) * double(co.z);
	const double reach = MAX(double(f.max_distance), 50.0) * 2.0;
	// The passes' top in steps of 16 m (their cameras stay put while the view moves a little).
	f.h_top = Math::ceil((ch + reach) / 16.0) * 16.0;
	f.h_bottom = ch - reach;
	f.h_top_fixed = int32_t(Math::round(f.h_top * double(Fellow::VSM_DEPTH_SCALE)));
	f.cam_h_fixed = int32_t(Math::round(ch * double(Fellow::VSM_DEPTH_SCALE)));
	f.cam_h_frac = float(ch * double(Fellow::VSM_DEPTH_SCALE) - double(f.cam_h_fixed));
	double page_size[Fellow::VSM_MAX_LEVELS];
	for (int l = 0; l < levels; l++) {
		page_size[l] = double(texel0) * double(1 << l) * double(P);
		f.window[l][0] = int32_t(Math::floor(cu / page_size[l])) - W / 2;
		f.window[l][1] = int32_t(Math::floor(cv / page_size[l])) - W / 2;
		const double t = double(texel0) * double(1 << l);
		f.origin[l][0] = float(cu / t - double(f.window[l][0]) * double(P));
		f.origin[l][1] = float(cv / t - double(f.window[l][1]) * double(P));
		f.window_origin[l][0] = double(f.window[l][0]) * page_size[l];
		f.window_origin[l][1] = double(f.window[l][1]) * page_size[l];
	}

	// Pages out of their level's window can no longer be looked up: freed.
	for (int l = 0; l < levels; l++) {
		LocalVector<Vector2i> out;
		for (const KeyValue<Vector2i, FellowVSMPage> &E : st->pages[l]) {
			const int rx = E.key.x - f.window[l][0];
			const int ry = E.key.y - f.window[l][1];
			if (rx < 0 || ry < 0 || rx >= W || ry >= W) {
				out.push_back(E.key);
			}
		}
		for (const Vector2i &k : out) {
			st->free_phys.push_back(st->pages[l][k].phys);
			st->pages[l].erase(k);
		}
	}

	// The latest requests read back (a few frames old, in their own windows).
	{
		Fellow::VSMRequests r;
		if (Fellow::vsm_requests_take(p_render_buffers->get_instance_id(), r) && r.state_id == st->state_id) {
			st->footprint = r.footprint;
			uint64_t count = 0;
			for (int l = 0; l < levels && l < r.levels; l++) {
				st->requested[l].clear();
				const uint8_t *bits = r.bits.ptr() + (size_t(l) * W * W) / 8;
				for (int i = 0; i < W * W; i++) {
					if (bits[i >> 3] & (1 << (i & 7))) {
						st->requested[l].insert(Vector2i(r.window[l][0] + (i % W), r.window[l][1] + (i / W)), 1);
						count++;
					}
				}
			}
			Fellow::vsm_stats().requested.set(count);
		}
	}

	// Milestone 258: the coarse levels' pages within the shadow's max distance of the camera (a disc across the light),
	// whatever the view asked for — once the state has lasted two frames (a light turning every frame starts it over
	// each frame: its coarse pages would be drawn each frame for nothing).
	const float coarse_texel = (st->stable_frames >= 2 && scene_render->fellow_vsm_marks(p_render_buffers)) ? Fellow::vsm_coarse_texel() : 0.0f;
	int coarse_from = levels;
	if (coarse_texel > 0.0f) {
		coarse_from = levels - 1;
		while (coarse_from > 0 && double(texel0) * double(1 << (coarse_from - 1)) >= double(coarse_texel)) {
			coarse_from--;
		}
	}
	const double coarse_reach = double(MAX(f.max_distance, 1.0f));
	auto coarse_rect = [&](int p_level, int32_t r_rect[4]) {
		const double s = page_size[p_level];
		r_rect[0] = MAX(int32_t(Math::floor((cu - coarse_reach) / s)), f.window[p_level][0]);
		r_rect[1] = MAX(int32_t(Math::floor((cv - coarse_reach) / s)), f.window[p_level][1]);
		r_rect[2] = MIN(int32_t(Math::floor((cu + coarse_reach) / s)), f.window[p_level][0] + W - 1);
		r_rect[3] = MIN(int32_t(Math::floor((cv + coarse_reach) / s)), f.window[p_level][1] + W - 1);
	};
	// (the requests' bits: 1 a pixel's, 2 the near band's, 4 the coarse levels', 8 predicted (milestone 270))
	auto request = [&](int p_level, const Vector2i &p_page, uint8_t p_bit) {
		uint8_t *v = st->requested[p_level].getptr(p_page);
		if (v != nullptr) {
			*v |= p_bit;
		} else {
			st->requested[p_level].insert(p_page, p_bit);
		}
	};
	uint32_t coarse_count = 0;
	for (int l = coarse_from; l < levels; l++) {
		int32_t rc[4];
		coarse_rect(l, rc);
		for (int32_t y = rc[1]; y <= rc[3]; y++) {
			for (int32_t x = rc[0]; x <= rc[2]; x++) {
				request(l, Vector2i(x, y), 4);
				coarse_count++;
			}
		}
	}
	f.coarse_from = coarse_from;

	// Milestone 260: the near band under the coarse levels, a square around the camera per level, as far as a pixel may
	// take its shadow from the level while its own pages are missing (its texel at most near_band_ratio times the
	// pixel's: level l reaches 2 x its texel / (the ratio x a pixel's size per metre of depth)).
	const float band_ratio = Fellow::vsm_near_band_ratio();
	int band_from = coarse_from;
	if (coarse_from < levels && band_ratio > 0.0f && st->footprint > 0.0f && !Math::is_zero_approx(st->footprint)) {
		band_from = MAX(0, coarse_from - Fellow::vsm_near_band_levels());
	}
	auto band_rect = [&](int p_level, int32_t r_rect[4]) {
		const double s = page_size[p_level];
		const double band_reach_l = MIN(coarse_reach, 2.0 * double(texel0) * double(1 << p_level) / (double(band_ratio) * double(st->footprint)));
		r_rect[0] = MAX(int32_t(Math::floor((cu - band_reach_l) / s)), f.window[p_level][0]);
		r_rect[1] = MAX(int32_t(Math::floor((cv - band_reach_l) / s)), f.window[p_level][1]);
		r_rect[2] = MIN(int32_t(Math::floor((cu + band_reach_l) / s)), f.window[p_level][0] + W - 1);
		r_rect[3] = MIN(int32_t(Math::floor((cv + band_reach_l) / s)), f.window[p_level][1] + W - 1);
	};
	uint32_t band_count = 0;
	for (int l = band_from; l < coarse_from; l++) {
		int32_t rc[4];
		band_rect(l, rc);
		for (int32_t y = rc[1]; y <= rc[3]; y++) {
			for (int32_t x = rc[0]; x <= rc[2]; x++) {
				request(l, Vector2i(x, y), 2);
				band_count++;
			}
		}
	}
	Fellow::vsm_stats().band.set(band_count);

	// Milestone 270: the dynamic casters the camera has seen for fewer frames than the requests take to come back (people
	// walking into the view, a view turned back to), and every one it sees in those frames after a cut (the camera
	// moved over a metre or turned over 10 degrees in a frame) — last frame's casters, their boxes then: the pages under
	// them on the levels the pixels around them ask for (their boxes' depths' levels, as the pixels' marks; the soft
	// shadows' search level, as far as its radius reaches), asked for now. A page no pixel asked for in the requests
	// read back is made with them in this frame rather than a few frames later; a page holding the static casters alone
	// would show none of their shadows until then. Those the camera has seen longer are left to the pixels' requests
	// (which ask for fewer: the pixels that see the shadows). A level where a caster's box covers more than 4 x 4 pages is
	// left to the pixels too (a large caster near the camera: only the pages under its nearest part would be asked for),
	// and at most 128 pages a frame are asked for that no pixel had (a level's first frames, every caster new).
	constexpr uint32_t PREDICT_SIDE = 4;
	constexpr uint32_t PREDICT_BUDGET = 128;
	constexpr uint64_t PREDICT_FRAMES = 4;
	uint32_t predicted_casters = 0;
	uint32_t predicted_pages = 0;
	if (Fellow::vsm_predict_dynamic() && st->footprint > 0.0f && p_cull_data.camera_matrix != nullptr && !p_cull_data.camera_matrix->is_orthogonal() && !st->candidates.is_empty()) {
		HashMap<RenderGeometryInstance *, uint32_t> dyn;
		dyn.reserve(st->dynamic_prev.size() * 4 / 3 + 16); // (milestone 276: last frame's dynamic casters, no rehashing)
		for (uint32_t i = 0; i < st->candidates.size(); i++) {
			if (st->candidates[i].dynamic) {
				dyn.insert(st->candidates[i].geometry, i);
			}
		}
		const Vector3 fwd = -p_cam_transform.basis.get_column(Vector3::AXIS_Z).normalized();
		if (!st->seen_camera_set || st->seen_camera.origin.distance_to(co) > 1.0 || (-st->seen_camera.basis.get_column(Vector3::AXIS_Z).normalized()).dot(fwd) < Math::cos(Math::deg_to_rad(real_t(10.0)))) {
			st->cut_frame = frame;
		}
		st->seen_camera = p_cam_transform;
		st->seen_camera_set = true;
		const bool after_cut = frame - st->cut_frame < PREDICT_FRAMES;
		HashMap<RenderGeometryInstance *, uint64_t> seen_now;
		seen_now.reserve(st->seen_since.size() * 4 / 3 + 16);
		if (!dyn.is_empty()) {
			const Vector3 fwd_abs = fwd.abs();
			const float angular = RSG::light_storage->light_get_param(base, RSE::LIGHT_PARAM_SIZE);
			const float blur = RSG::light_storage->light_get_param(base, RSE::LIGHT_PARAM_SHADOW_BLUR);
			const float soft_radius = (angular > 0.0f && blur > 0.0f) ? Fellow::vsm_soft_distance() * Math::tan(Math::deg_to_rad(angular)) * blur : 0.0f;
			const int level_search = soft_radius > 0.0f ? CLAMP(int(Math::ceil(Math::log2(soft_radius / (16.0f * texel0)))), 0, levels - 1) : -1;
			auto level_at = [&](real_t p_z) -> int {
				const float size = float(MAX(p_z, real_t(0.01))) * st->footprint;
				return CLAMP(int(Math::ceil(Math::log2(size / texel0) + f.lod_bias)), 0, levels - 1);
			};
			auto predict = [&](int p_level, real_t p_u0, real_t p_v0, real_t p_u1, real_t p_v1) {
				const double s = page_size[p_level];
				const int32_t x0 = MAX(int32_t(Math::floor(p_u0 / s)), f.window[p_level][0]);
				const int32_t y0 = MAX(int32_t(Math::floor(p_v0 / s)), f.window[p_level][1]);
				const int32_t x1 = MIN(int32_t(Math::floor(p_u1 / s)), f.window[p_level][0] + W - 1);
				const int32_t y1 = MIN(int32_t(Math::floor(p_v1 / s)), f.window[p_level][1] + W - 1);
				if (x1 - x0 >= int32_t(PREDICT_SIDE) || y1 - y0 >= int32_t(PREDICT_SIDE)) {
					return;
				}
				for (int32_t y = y0; y <= y1; y++) {
					for (int32_t x = x0; x <= x1; x++) {
						const Vector2i k(x, y);
						uint8_t *v = st->requested[p_level].getptr(k);
						if (v == nullptr) {
							st->requested[p_level].insert(k, 8);
							predicted_pages++;
						} else {
							if (!(*v & (1 | 8))) {
								predicted_pages++;
							}
							*v |= 8;
						}
					}
				}
			};
			const PagedArray<RenderGeometryInstance *> &seen = scene_cull_result.geometry_instances;
			for (uint64_t i = 0; i < seen.size(); i++) {
				const uint32_t *ci = dyn.getptr(seen[i]);
				if (ci == nullptr) {
					continue;
				}
				const FellowVSMCandidate &c = st->candidates[*ci];
				dyn.erase(seen[i]); // (one geometry, several surfaces drawn)
				const uint64_t *since_p = st->seen_since.getptr(c.geometry);
				const uint64_t since = since_p ? *since_p : frame;
				seen_now.insert(c.geometry, since);
				if ((!after_cut && frame - since >= PREDICT_FRAMES) || predicted_pages >= PREDICT_BUDGET) {
					continue;
				}
				const real_t z = fwd.dot(c.center - co);
				const real_t dz = fwd_abs.dot(c.extents);
				if (z + dz < 0.0 || z - dz > real_t(f.max_distance)) {
					continue;
				}
				predicted_casters++;
				const int l0 = level_at(z - dz);
				const int l1 = MIN(level_at(MIN(z + dz, real_t(f.max_distance))), coarse_from - 1);
				const real_t extent = MAX(c.u1 - c.u0, c.v1 - c.v0);
				for (int l = l0; l <= l1; l++) {
					if (too_small(extent, l)) {
						break;
					}
					const real_t m = real_t(4.5 * double(texel0) * double(1 << l)); // (a pixel's marks reach 4.5 texels)
					predict(l, c.u0 - m, c.v0 - m, c.u1 + m, c.v1 + m);
				}
				if (level_search > l1 && level_search < coarse_from && !too_small(extent, level_search)) {
					const real_t m = real_t(soft_radius) + real_t(2.0 * double(texel0) * double(1 << level_search));
					predict(level_search, c.u0 - m, c.v0 - m, c.u1 + m, c.v1 + m);
				}
			}
		}
		st->seen_since = std::move(seen_now); // (milestone 276: not copied)
	}
	Fellow::vsm_stats().predicted_casters.set(predicted_casters);
	Fellow::vsm_stats().predicted_pages.set(predicted_pages);
	f.cascades_drawn = !fellow_vsm_skip_cascades;
	Fellow::vsm_stats().coarse.set(coarse_count);

	// Dirty pages by level, in window coordinates: bit 0 the static layer is drawn again (new pages, static casters that
	// changed), bit 1 the page is made again from its static layer and the dynamic casters over it.
	LocalVector<uint8_t> dirty;
	dirty.resize(size_t(levels) * W * W);
	memset(dirty.ptr(), 0, dirty.size());
	constexpr uint8_t DIRTY_STATIC = 1;
	constexpr uint8_t DIRTY_DYNAMIC = 2;
	auto mark_rect = [&](int p_level, real_t p_u0, real_t p_v0, real_t p_u1, real_t p_v1, uint8_t p_bits) {
		const double s = page_size[p_level];
		const int x0 = MAX(int(Math::floor(p_u0 / s)) - f.window[p_level][0], 0);
		const int y0 = MAX(int(Math::floor(p_v0 / s)) - f.window[p_level][1], 0);
		const int x1 = MIN(int(Math::floor(p_u1 / s)) - f.window[p_level][0], W - 1);
		const int y1 = MIN(int(Math::floor(p_v1 / s)) - f.window[p_level][1], W - 1);
		uint8_t *d = dirty.ptr() + size_t(p_level) * W * W;
		for (int y = y0; y <= y1; y++) {
			for (int x = x0; x <= x1; x++) {
				d[y * W + x] |= p_bits;
			}
		}
	};

	// Allocation: the requested pages not resident, coarse levels first (a finer page missing falls back to them).
	{
		const int max_new = Fellow::vsm_max_new_pages();
		int allocated = 0;
		// Eviction candidates: resident pages not asked for lately, the oldest first.
		LocalVector<Pair<uint64_t, Pair<int, Vector2i>>> stale;
		bool stale_built = false;
		uint32_t stale_next = 0;
		for (int l = levels - 1; l >= 0 && allocated < max_new; l--) {
			for (const KeyValue<Vector2i, uint8_t> &E : st->requested[l]) {
				const int rx = E.key.x - f.window[l][0];
				const int ry = E.key.y - f.window[l][1];
				if (rx < 0 || ry < 0 || rx >= W || ry >= W) {
					continue;
				}
				FellowVSMPage *pg = st->pages[l].getptr(E.key);
				if (pg != nullptr) {
					pg->used_frame = frame;
					continue;
				}
				if (allocated >= max_new) {
					continue;
				}
				uint32_t phys = UINT32_MAX;
				if (!st->free_phys.is_empty()) {
					phys = st->free_phys[st->free_phys.size() - 1];
					st->free_phys.resize(st->free_phys.size() - 1);
				} else {
					if (!stale_built) {
						stale_built = true;
						for (int sl = 0; sl < levels; sl++) {
							for (const KeyValue<Vector2i, FellowVSMPage> &S : st->pages[sl]) {
								if (S.value.used_frame + 8 < frame && !st->requested[sl].has(S.key)) {
									stale.push_back({ S.value.used_frame, { sl, S.key } });
								}
							}
						}
						stale.sort_custom<PairSort<uint64_t, Pair<int, Vector2i>>>();
					}
					while (stale_next < stale.size()) {
						const Pair<int, Vector2i> &victim = stale[stale_next++].second;
						FellowVSMPage *vp = st->pages[victim.first].getptr(victim.second);
						if (vp != nullptr) {
							phys = vp->phys;
							st->pages[victim.first].erase(victim.second);
							break;
						}
					}
				}
				if (phys == UINT32_MAX) {
					break; // the pool is full of pages in use
				}
				FellowVSMPage np;
				np.phys = phys;
				np.used_frame = frame;
				st->pages[l].insert(E.key, np);
				dirty[size_t(l) * W * W + size_t(ry) * W + rx] |= DIRTY_STATIC;
				allocated++;
			}
		}
		Fellow::vsm_stats().drawn_new.set(allocated);
	}

	// (milestone 258) Every coarse page resident: the map can stand in for the cascades from the next frame (milestone 260:
	// and every page of the near band).
	bool coarse_complete = coarse_count > 0;
	for (int l = band_from; l < levels && coarse_complete; l++) {
		int32_t rc[4];
		if (l < coarse_from) {
			band_rect(l, rc);
		} else {
			coarse_rect(l, rc);
		}
		for (int32_t y = rc[1]; y <= rc[3] && coarse_complete; y++) {
			for (int32_t x = rc[0]; x <= rc[2]; x++) {
				if (!st->pages[l].has(Vector2i(x, y))) {
					coarse_complete = false;
					break;
				}
			}
		}
	}
	st->coarse_complete = coarse_complete;
	st->band_levels = coarse_from - band_from;
	st->band_reach = band_from < coarse_from ? real_t(2.0 * double(texel0) * double(1 << band_from) / (double(band_ratio) * double(st->footprint))) : real_t(0);

	// Invalidation events (static casters that changed or left): their old boxes' pages, every level.
	const uint64_t static_frames = (uint64_t)Fellow::directional_shadow_cache_static_frames();
	uint32_t static_events = 0;
	for (const Scenario::FellowShadowInvalidation &ev : scenario->fellow_shadow_invalidations) {
		if (ev.seq <= st->last_event_seq) {
			continue;
		}
		static_events++;
		const Vector3 c = ev.aabb.get_center();
		const Vector3 e = ev.aabb.size * 0.5;
		const real_t u = ax.dot(c), v = ay.dot(c);
		const real_t eu = Math::abs(ax.x) * e.x + Math::abs(ax.y) * e.y + Math::abs(ax.z) * e.z;
		const real_t ev_ = Math::abs(ay.x) * e.x + Math::abs(ay.y) * e.y + Math::abs(ay.z) * e.z;
		for (int l = 0; l < levels; l++) {
			if (too_small(2 * MAX(eu, ev_), l)) {
				break; // (coarser levels' texels are larger still)
			}
			mark_rect(l, u - eu, v - ev_, u + eu, v + ev_, DIRTY_STATIC);
		}
	}
	st->last_event_seq = scenario->fellow_shadow_event_seq;
	Fellow::vsm_stats().static_events.set(static_events);

	// The casters near enough to the window: their light-space boxes, dynamic or not.
	const uint32_t caster_mask = RSG::light_storage->light_get_shadow_caster_mask(base);
	const int coarse = levels - 1;
	const real_t win_u0 = real_t(double(f.window[coarse][0]) * page_size[coarse]);
	const real_t win_v0 = real_t(double(f.window[coarse][1]) * page_size[coarse]);
	const real_t win_u1 = real_t(double(f.window[coarse][0] + W) * page_size[coarse]);
	const real_t win_v1 = real_t(double(f.window[coarse][1] + W) * page_size[coarse]);
	st->candidates.clear();
	HashMap<RenderGeometryInstance *, Rect2> dynamic_now;
	dynamic_now.reserve(st->dynamic_prev.size() * 4 / 3 + 16); // (milestone 276: no rehashing)
	// (only InstanceData and the boxes are read for each instance: the instance itself for those with a visibility
	// dependency, decision 0396's copies otherwise)
	const uint32_t frame32 = uint32_t(frame);
	const uint32_t static_frames32 = uint32_t(MIN(static_frames, uint64_t(UINT32_MAX)));
	const real_t ax_abs[3] = { Math::abs(ax.x), Math::abs(ax.y), Math::abs(ax.z) };
	const real_t ay_abs[3] = { Math::abs(ay.x), Math::abs(ay.y), Math::abs(ay.z) };
	const real_t az_abs[3] = { Math::abs(az.x), Math::abs(az.y), Math::abs(az.z) };
	st->candidates.reserve(scenario->instance_data.size());
	const uint64_t scan_t0 = OS::get_singleton()->get_ticks_usec(); // (milestone 263: the scan's own time)
	for (uint32_t i = 0; i < scenario->instance_data.size(); i++) {
		const InstanceData &idata = scenario->instance_data[i];
		const uint32_t base_type = idata.flags & InstanceData::FLAG_BASE_TYPE_MASK;
		if (!((1 << base_type) & RSE::INSTANCE_GEOMETRY_MASK) || !(idata.flags & InstanceData::FLAG_CAST_SHADOWS) || !(caster_mask & idata.layer_mask) || idata.instance_geometry == nullptr) {
			continue;
		}
		const uint32_t hlod = idata.flags & (InstanceData::FLAG_FELLOW_HLOD_PROXY | InstanceData::FLAG_FELLOW_HLOD_MEMBER);
		if (hlod == 0) {
			const uint32_t visibility_flags = idata.flags & (InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN_CLOSE_RANGE | InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN | InstanceData::FLAG_VISIBILITY_DEPENDENCY_FADE_CHILDREN);
			if (visibility_flags == InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN_CLOSE_RANGE || visibility_flags == InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN) {
				continue;
			}
			if (visibility_flags == InstanceData::FLAG_VISIBILITY_DEPENDENCY_NEEDS_CHECK) {
				const bool range_ok = (idata.visibility_index == -1) || _visibility_range_check<false>(scenario->instance_visibility[idata.visibility_index], p_cull_data.cam_transform.origin, p_cull_data.visibility_viewport_mask) == 0;
				if (!range_ok || !_visibility_parent_check(p_cull_data, idata)) {
					continue;
				}
			}
		}
		const real_t *b = scenario->instance_aabbs[i].bounds;
		const real_t cx = (b[0] + b[3]) * 0.5, cy = (b[1] + b[4]) * 0.5, cz = (b[2] + b[5]) * 0.5;
		const real_t ex = (b[3] - b[0]) * 0.5, ey = (b[4] - b[1]) * 0.5, ez = (b[5] - b[2]) * 0.5;
		const real_t u = ax.x * cx + ax.y * cy + ax.z * cz;
		const real_t v = ay.x * cx + ay.y * cy + ay.z * cz;
		const real_t eu = ax_abs[0] * ex + ax_abs[1] * ey + ax_abs[2] * ez;
		const real_t ev_ = ay_abs[0] * ex + ay_abs[1] * ey + ay_abs[2] * ez;
		if (u + eu < win_u0 || u - eu > win_u1 || v + ev_ < win_v0 || v - ev_ > win_v1) {
			continue;
		}
		const real_t h = az.x * cx + az.y * cy + az.z * cz;
		const real_t eh = az_abs[0] * ex + az_abs[1] * ey + az_abs[2] * ez;
		if (double(h + eh) < f.h_bottom) {
			continue;
		}
		FellowVSMCandidate cd;
		cd.geometry = idata.instance_geometry;
		cd.instance = idata.instance;
		cd.u0 = u - eu;
		cd.v0 = v - ev_;
		cd.u1 = u + eu;
		cd.v1 = v + ev_;
		const bool cacheable = (hlod != 0 || (idata.visibility_index == -1 && idata.parent_array_index == -1));
		const bool unchanged = frame32 - idata.fellow_change_frame >= static_frames32;
		cd.dynamic = !(cacheable && unchanged && !(idata.flags & InstanceData::FLAG_FELLOW_SHADOW_NOCACHE));
		cd.wind_far = cd.dynamic && cacheable && unchanged && !(idata.flags & InstanceData::FLAG_FELLOW_SHADOW_NOCACHE_FAR);
		if (cd.dynamic) {
			cd.center = Vector3(cx, cy, cz);
			cd.extents = Vector3(ex, ey, ez);
		}
		cd.ranged = idata.visibility_index != -1;
		cd.hlod = hlod;
		st->candidates.push_back(cd);
	}
	Fellow::vsm_stats().scan_usec.set(OS::get_singleton()->get_ticks_usec() - scan_t0);
	Fellow::vsm_stats().instances.set(scenario->instance_data.size());
	Fellow::vsm_stats().candidates.set(st->candidates.size());

	// A level's nearest distance (from the requests' footprint): where an HLOD hands over and instance ranges end.
	float level_begin[Fellow::VSM_MAX_LEVELS];
	for (int l = 0; l < levels; l++) {
		level_begin[l] = st->footprint > 0.0f ? float(double(texel0) * Math::pow(2.0, double(l) - double(f.lod_bias) - 1.0) / double(st->footprint)) : 0.0f;
	}
	auto in_level = [&](const FellowVSMCandidate &p_c, int p_level) -> bool {
		if (p_c.ranged && p_level > 0) {
			const float range_end = p_c.instance->fellow_range_end > 0.0f ? p_c.instance->fellow_range_end + p_c.instance->fellow_range_end_margin : 0.0f;
			if (range_end > 0.0f && level_begin[p_level] >= range_end) {
				return false;
			}
		}
		if (p_c.hlod) {
			const bool far_level = level_begin[p_level] >= p_c.instance->fellow_hlod_distance;
			if (far_level != ((p_c.hlod & InstanceData::FLAG_FELLOW_HLOD_PROXY) != 0)) {
				return false;
			}
			if (far_level && p_c.instance->fellow_hlod_end > 0.0f && level_begin[p_level] >= p_c.instance->fellow_hlod_end) {
				return false;
			}
		}
		return true;
	};

	// Dynamic casters: their pages made again from the static layer, now and where they were (moved, animated, gone).
	// One that is no longer dynamic (static again, or gone): its static layers drawn again (it is in them from now on).
	const float wind_static_texel = 0.05f; // decision 0125's spirit: the wind's sway is lost in texels this coarse
	auto dynamic_at = [&](const FellowVSMCandidate &p_c, int p_level) -> bool {
		return p_c.dynamic && !(p_c.wind_far && texel0 * float(1 << p_level) >= wind_static_texel);
	};
	uint32_t movers = 0;
	for (const FellowVSMCandidate &cd : st->candidates) {
		if (!cd.dynamic) {
			continue;
		}
		movers++;
		const Rect2 now(cd.u0, cd.v0, cd.u1 - cd.u0, cd.v1 - cd.v0);
		const Rect2 *prev = st->dynamic_prev.getptr(cd.geometry);
		const real_t extent = MAX(cd.u1 - cd.u0, cd.v1 - cd.v0);
		const real_t prev_extent = prev != nullptr ? MAX(prev->size.x, prev->size.y) : real_t(0);
		for (int l = 0; l < levels; l++) {
			if (!dynamic_at(cd, l) || l >= coarse_from) {
				continue; // (milestone 258: no dynamic casters on the coarse levels)
			}
			if (!too_small(extent, l)) {
				mark_rect(l, cd.u0, cd.v0, cd.u1, cd.v1, DIRTY_DYNAMIC);
			}
			if (prev != nullptr && !too_small(prev_extent, l)) {
				mark_rect(l, prev->position.x, prev->position.y, prev->position.x + prev->size.x, prev->position.y + prev->size.y, DIRTY_DYNAMIC);
			}
		}
		dynamic_now.insert(cd.geometry, now);
	}
	uint32_t movers_gone = 0;
	for (const KeyValue<RenderGeometryInstance *, Rect2> &E : st->dynamic_prev) {
		if (!dynamic_now.has(E.key)) {
			movers_gone++;
			const real_t extent = MAX(E.value.size.x, E.value.size.y);
			for (int l = 0; l < levels; l++) {
				if (too_small(extent, l)) {
					break;
				}
				mark_rect(l, E.value.position.x, E.value.position.y, E.value.position.x + E.value.size.x, E.value.position.y + E.value.size.y, DIRTY_STATIC);
			}
		}
	}
	st->dynamic_prev = std::move(dynamic_now); // (milestone 276: not copied)
	Fellow::vsm_stats().movers.set(movers);
	Fellow::vsm_stats().movers_gone.set(movers_gone);

	// The table, the pages drawn, the passes: per level the static passes over the regions with static layers drawn
	// again (the static casters), then (after the renderer copies each such page's static layer into the page read)
	// the dynamic passes over the regions with pages made again (the dynamic casters).
	f.table.resize(size_t(levels) * W * W);
	memset(f.table.ptr(), 0, f.table.size() * sizeof(uint32_t));
	uint32_t resident = 0;
	uint32_t pass_count = 0;
	constexpr int R = Fellow::VSM_REGION;
	constexpr int RN = W / R; // regions a side
	LocalVector<int> sat;
	sat.resize(size_t(W + 1) * (W + 1));
	LocalVector<uint8_t> d1;
	d1.resize(size_t(W) * W);
	LocalVector<Fellow::VSMFrame::Pass> dynamic_passes;
	uint32_t drawn_dyn[3] = { 0, 0, 0 }; // (milestone 263: pages made again for their dynamic casters alone, levels 0-2, 3-5, 6+)
	uint32_t drawn_st[3] = { 0, 0, 0 }; // (static layers drawn, the same levels)
	const bool unasked_static = Fellow::vsm_unasked_static();
	const bool complete_static = Fellow::vsm_complete_static_pages();
	for (int l = 0; l < levels; l++) {
		uint8_t *d = dirty.ptr() + size_t(l) * W * W;
		uint8_t any = 0;
		for (KeyValue<Vector2i, FellowVSMPage> &E : st->pages[l]) {
			const int rx = E.key.x - f.window[l][0];
			const int ry = E.key.y - f.window[l][1];
			uint32_t entry = E.value.phys + 1;
			resident++;
			uint8_t bits = d[ry * W + rx];
			const bool dynamic_over = (bits & DIRTY_DYNAMIC) != 0; // (milestone 270: a dynamic caster over it, now or the frame before)
			// Milestone 260: a page of the near band no pixel asks for holds the static casters alone (as the coarse levels'):
			// made again from its static layer once, when it held dynamic casters. Milestone 263: so does a page of a finer
			// level no pixel asks for any more (kept from earlier frames) — a pixel looks up its own level and coarser ones.
			bool static_only = l >= coarse_from;
			if (l < coarse_from && (l >= band_from || unasked_static)) {
				const uint8_t *rq = st->requested[l].getptr(E.key);
				static_only = rq == nullptr || !(*rq & (1 | 8)); // (milestone 270: or predicted)
			}
			if (bits & DIRTY_STATIC) {
				bits |= DIRTY_DYNAMIC; // (made again from its new static layer)
				entry |= Fellow::VSM_ENTRY_STATIC_DRAWN;
				f.clear_pages.push_back(E.value.phys);
				drawn_st[MIN(l / 3, 2)]++;
			}
			if (static_only && (bits & DIRTY_DYNAMIC) && !(bits & DIRTY_STATIC) && !E.value.dyn) {
				bits &= ~DIRTY_DYNAMIC; // (nothing to take away)
			}
			if (bits & DIRTY_DYNAMIC) {
				if (!static_only) {
					entry |= Fellow::VSM_ENTRY_DRAWN;
				}
				if (!(bits & DIRTY_STATIC)) {
					drawn_dyn[MIN(l / 3, 2)]++;
				}
				f.copy_pages.push_back(E.value.phys);
				E.value.dyn = !static_only;
			}
			// Milestone 270: a page holding the static casters alone with no dynamic caster over it is whole (the soft
			// shadows take it as any other).
			if (static_only && (dynamic_over || !complete_static)) {
				entry |= Fellow::VSM_ENTRY_STATIC_ONLY;
			}
			any |= bits;
			f.table[size_t(l) * W * W + size_t(ry) * W + rx] = entry;
		}
		if (!any) {
			continue;
		}
		const double s = page_size[l];
		for (int kind = 0; kind < 2; kind++) {
			// (dirty marks on pages not resident are dropped)
			const uint32_t want = kind == 0 ? Fellow::VSM_ENTRY_STATIC_DRAWN : Fellow::VSM_ENTRY_DRAWN;
			bool some = false;
			for (int i = 0; i < W * W; i++) {
				d1[i] = (f.table[size_t(l) * W * W + i] & want) ? 1 : 0;
				some = some || d1[i];
			}
			if (!some) {
				continue;
			}
			// Summed-area table of the pages drawn: a caster is drawn where its box covers one.
			memset(sat.ptr(), 0, sat.size() * sizeof(int));
			for (int y = 0; y < W; y++) {
				for (int x = 0; x < W; x++) {
					sat[size_t(y + 1) * (W + 1) + x + 1] = int(d1[y * W + x]) + sat[size_t(y) * (W + 1) + x + 1] + sat[size_t(y + 1) * (W + 1) + x] - sat[size_t(y) * (W + 1) + x];
				}
			}
			auto drawn_in = [&](int p_x0, int p_y0, int p_x1, int p_y1) -> int {
				return sat[size_t(p_y1 + 1) * (W + 1) + p_x1 + 1] - sat[size_t(p_y0) * (W + 1) + p_x1 + 1] - sat[size_t(p_y1 + 1) * (W + 1) + p_x0] + sat[size_t(p_y0) * (W + 1) + p_x0];
			};
			// A pass per region of R x R pages with pages drawn, over their bounding rectangle.
			LocalVector<Fellow::VSMFrame::Pass> &out = kind == 0 ? f.passes : dynamic_passes;
			int region_pass[RN * RN];
			for (int r = 0; r < RN * RN; r++) {
				region_pass[r] = -1;
				const int gx = (r % RN) * R;
				const int gy = (r / RN) * R;
				int32_t mn[2] = { INT32_MAX, INT32_MAX };
				int32_t mx[2] = { INT32_MIN, INT32_MIN };
				for (int y = gy; y < gy + R; y++) {
					for (int x = gx; x < gx + R; x++) {
						if (d1[y * W + x]) {
							mn[0] = MIN(mn[0], x);
							mn[1] = MIN(mn[1], y);
							mx[0] = MAX(mx[0], x);
							mx[1] = MAX(mx[1], y);
						}
					}
				}
				if (mn[0] == INT32_MAX) {
					continue;
				}
				if (st->pass_lists.size() <= pass_count) {
					PagedArray<RenderGeometryInstance *> *list = memnew(PagedArray<RenderGeometryInstance *>);
					list->set_page_pool(&geometry_instance_cull_page_pool);
					st->pass_lists.push_back(list);
				}
				PagedArray<RenderGeometryInstance *> *list = st->pass_lists[pass_count];
				list->clear();
				region_pass[r] = int(out.size());
				Fellow::VSMFrame::Pass pass;
				pass.level = l;
				pass.dynamic = kind == 1;
				pass.page_min[0] = mn[0];
				pass.page_min[1] = mn[1];
				pass.page_max[0] = mx[0];
				pass.page_max[1] = mx[1];
				pass.instances = list;
				out.push_back(pass);
				pass_count++;
			}
			for (const FellowVSMCandidate &cd : st->candidates) {
				if (dynamic_at(cd, l) != (kind == 1) || (kind == 1 && l >= coarse_from)) {
					continue; // (milestone 258: the coarse levels hold the static casters alone)
				}
				const int x0 = MAX(int(Math::floor(cd.u0 / s)) - f.window[l][0], 0);
				const int y0 = MAX(int(Math::floor(cd.v0 / s)) - f.window[l][1], 0);
				const int x1 = MIN(int(Math::floor(cd.u1 / s)) - f.window[l][0], W - 1);
				const int y1 = MIN(int(Math::floor(cd.v1 / s)) - f.window[l][1], W - 1);
				if (x0 > x1 || y0 > y1 || drawn_in(x0, y0, x1, y1) == 0 || !in_level(cd, l) || too_small(MAX(cd.u1 - cd.u0, cd.v1 - cd.v0), l)) {
					continue;
				}
				for (int ry = y0 / R; ry <= y1 / R; ry++) {
					for (int rx = x0 / R; rx <= x1 / R; rx++) {
						const int pi = region_pass[ry * RN + rx];
						if (pi < 0) {
							continue;
						}
						const Fellow::VSMFrame::Pass &pass = out[pi];
						const int ix0 = MAX(x0, pass.page_min[0]);
						const int iy0 = MAX(y0, pass.page_min[1]);
						const int ix1 = MIN(x1, pass.page_max[0]);
						const int iy1 = MIN(y1, pass.page_max[1]);
						if (ix0 <= ix1 && iy0 <= iy1 && drawn_in(ix0, iy0, ix1, iy1) > 0) {
							pass.instances->push_back(cd.geometry);
						}
					}
				}
			}
		}
	}
	// The static passes first, then the dynamic ones; passes left without casters dropped (their pages are cleared or
	// copied all the same).
	for (const Fellow::VSMFrame::Pass &pass : dynamic_passes) {
		f.passes.push_back(pass);
	}
	f.first_dynamic_pass = 0;
	for (uint32_t i = 0; i < f.passes.size();) {
		if (f.passes[i].instances->size() == 0) {
			f.passes.remove_at(i);
		} else {
			i++;
		}
	}
	while (f.first_dynamic_pass < f.passes.size() && !f.passes[f.first_dynamic_pass].dynamic) {
		f.first_dynamic_pass++;
	}
	f.resident = resident;
	f.drawn = f.copy_pages.size();
	Fellow::vsm_stats().resident.set(resident);
	Fellow::vsm_stats().drawn.set(f.drawn);
	Fellow::vsm_stats().passes.set(f.passes.size());
	Fellow::vsm_stats().drawn_static.set(f.clear_pages.size());
	Fellow::vsm_stats().drawn_static_fine.set(drawn_st[0]);
	Fellow::vsm_stats().drawn_static_mid.set(drawn_st[1]);
	Fellow::vsm_stats().drawn_static_coarse.set(drawn_st[2]);
	Fellow::vsm_stats().drawn_dyn_fine.set(drawn_dyn[0]);
	Fellow::vsm_stats().drawn_dyn_mid.set(drawn_dyn[1]);
	Fellow::vsm_stats().drawn_dyn_coarse.set(drawn_dyn[2]);
	uint64_t static_draws = 0, dynamic_draws = 0, dynamic_draws_fine = 0, static_draws_coarse = 0;
	for (const Fellow::VSMFrame::Pass &pass : f.passes) {
		(pass.dynamic ? dynamic_draws : static_draws) += pass.instances->size();
		if (pass.dynamic && pass.level < 3) {
			dynamic_draws_fine += pass.instances->size();
		} else if (!pass.dynamic && pass.level >= 6) {
			static_draws_coarse += pass.instances->size();
		}
	}
	Fellow::vsm_stats().static_draws.set(static_draws);
	Fellow::vsm_stats().dynamic_draws.set(dynamic_draws);
	Fellow::vsm_stats().dynamic_draws_fine.set(dynamic_draws_fine);
	Fellow::vsm_stats().static_draws_coarse.set(static_draws_coarse);
}

// FellowEngine: spot lights' virtual shadow maps (docs/decisions/0459-local-virtual-shadow-maps.md).

void RendererSceneCull::_fellow_vsm_local_free(RID p_viewport) {
	FellowVSMLocalState **st = fellow_vsm_local_states.getptr(p_viewport);
	if (st == nullptr) {
		return;
	}
	for (PagedArray<RenderGeometryInstance *> *list : (*st)->pass_lists) {
		list->reset();
		memdelete(list);
	}
	memdelete(*st);
	fellow_vsm_local_states.erase(p_viewport);
}

// Milestone 314 (decision 0466): a map's resident pages as a bit per page in a row of its mip (64 >> mip pages a row; the
// mips' rows one after another: 127 in all), so marking a rectangle visits its resident pages alone.
static constexpr int FELLOW_VSM_LOCAL_ROWS = 127;
static inline int _fellow_vsm_local_row_offset(int p_mip) {
	return 128 - (128 >> p_mip); // 0, 64, 96, 112, 120, 124, 126
}
static inline void _fellow_vsm_local_entry_xy(int p_e, int &r_mip, int &r_x, int &r_y) {
	r_mip = 0;
	while (r_mip + 1 < Fellow::VSM_LOCAL_MIPS && p_e >= Fellow::vsm_local_mip_offset(r_mip + 1)) {
		r_mip++;
	}
	const int side = 64 >> r_mip;
	const int local = p_e - Fellow::vsm_local_mip_offset(r_mip);
	r_x = local % side;
	r_y = local / side;
}
static inline int _fellow_lowest_bit(uint64_t p_bits) { // (the index of the lowest set bit, p_bits not 0)
	static const int table[64] = { 0, 1, 48, 2, 57, 49, 28, 3, 61, 58, 50, 42, 38, 29, 17, 4, 62, 55, 59, 36, 53, 51, 43, 22,
		45, 39, 33, 30, 24, 18, 12, 5, 63, 47, 56, 27, 60, 41, 37, 16, 54, 35, 52, 21, 44, 32, 23, 11, 46, 26, 40, 15, 34, 20,
		31, 10, 25, 14, 19, 9, 13, 8, 7, 6 };
	return table[((p_bits & (~p_bits + 1)) * 0x03f79d71b4cb0a89ULL) >> 58];
}

void RendererSceneCull::_fellow_vsm_local_update(const CullData &p_cull_data, const PagedArray<Instance *> &p_lights, RID p_viewport, const Ref<RenderSceneBuffers> &p_render_buffers, const Transform3D &p_cam_transform) {
	Fellow::VSMLocalFrame &f = fellow_vsm_local_frame;
	f.active = false;
	f.passes.clear();
	f.clear_pages.clear();
	f.copy_pages.clear();
	f.map_count = 0;
	const uint64_t frame = RSG::rasterizer->get_frame_number();
	{
		LocalVector<RID> gone;
		for (const KeyValue<RID, FellowVSMLocalState *> &E : fellow_vsm_local_states) {
			if (E.value->last_frame + 120 < frame) {
				gone.push_back(E.key);
			}
		}
		for (const RID &vp : gone) {
			_fellow_vsm_local_free(vp);
		}
	}
	if (p_render_buffers.is_null() || !scene_render->fellow_vsm_supported() || !scene_render->fellow_vsm_marks(p_render_buffers)) {
		if (p_viewport.is_valid()) {
			_fellow_vsm_local_free(p_viewport);
		}
		return;
	}
	constexpr int MAPS = Fellow::VSM_LOCAL_MAX_MAPS;
	constexpr int ENTRIES = Fellow::VSM_LOCAL_MAP_ENTRIES;
	constexpr int MIPS = Fellow::VSM_LOCAL_MIPS;
	Scenario *scenario = p_cull_data.scenario;

	// The frame's spot and omni lights with shadows (decision 0460: omni lights a map for each face of their cube), the
	// nearest to the camera first.
	struct Spot {
		Instance *light = nullptr;
		real_t distance = 0;
		int maps = 1;
	};
	LocalVector<Spot> spots;
	for (uint32_t i = 0; i < p_lights.size(); i++) {
		Instance *ins = p_lights[i];
		if (ins == nullptr || !RSG::light_storage->light_has_shadow(ins->base)) {
			continue;
		}
		const RSE::LightType type = RSG::light_storage->light_get_type(ins->base);
		if (type != RSE::LIGHT_SPOT && type != RSE::LIGHT_OMNI) {
			continue;
		}
		Spot sp;
		sp.light = ins;
		sp.distance = p_cam_transform.origin.distance_squared_to(ins->transform.origin);
		sp.maps = type == RSE::LIGHT_OMNI ? 6 : 1;
		spots.push_back(sp);
	}
	struct SpotSort {
		bool operator()(const Spot &a, const Spot &b) const { return a.distance < b.distance; }
	};
	spots.sort_custom<SpotSort>();
	if (spots.is_empty()) {
		if (p_viewport.is_valid()) {
			_fellow_vsm_local_free(p_viewport);
		}
		return;
	}

	// A map's pages forgotten (p_alloc: made ready for a new camera's).
	auto reset_map = [&](FellowVSMLocalMapState &m, bool p_alloc) {
		m.phys.clear();
		m.asked.clear();
		m.drawn.clear();
		m.dirty.clear();
		m.static_ok.clear();
		m.remake_stamp.clear();
		m.table.clear();
		m.rows.clear();
		if (p_alloc) {
			m.rows.resize_initialized(FELLOW_VSM_LOCAL_ROWS);
			m.phys.resize_initialized(ENTRIES);
			m.asked.resize_initialized(ENTRIES);
			m.drawn.resize_initialized(ENTRIES);
			m.dirty.resize_initialized(ENTRIES);
			m.static_ok.resize_initialized(ENTRIES);
			m.remake_stamp.resize_initialized(ENTRIES);
			m.table.resize_initialized(ENTRIES);
		} else {
			m.light_instance = RID();
			m.map_id = 0;
			m.face = -1;
		}
		m.remake.clear();
		m.touched.clear();
		m.dynamic_prev.clear();
		m.missing = 0;
		m.dirty_count = 0;
		m.resident = 0;
		m.table_changed = true;
	};

	const int pool_pages = Fellow::vsm_local_pool_size() / Fellow::VSM_PAGE;
	FellowVSMLocalState **stp = fellow_vsm_local_states.getptr(p_viewport);
	FellowVSMLocalState *st = stp ? *stp : nullptr;
	if (st == nullptr) {
		st = memnew(FellowVSMLocalState);
		fellow_vsm_local_states.insert(p_viewport, st);
	}
	const bool pool_lost = Fellow::vsm_local_pool_lost_take(p_render_buffers->get_instance_id());
	if (pool_lost || st->state_id == 0 || st->scenario != scenario || st->pool_pages != pool_pages || st->last_event_seq < scenario->fellow_shadow_events_dropped_seq) {
		st->state_id = fellow_vsm_local_next_id++;
		st->scenario = scenario;
		st->pool_pages = pool_pages;
		st->last_event_seq = scenario->fellow_shadow_event_seq;
		st->requests_frame = 0;
		const uint32_t total = uint32_t(pool_pages) * uint32_t(pool_pages);
		st->free_phys.resize(total);
		for (uint32_t i = 0; i < total; i++) {
			st->free_phys[i] = total - 1 - i;
		}
		for (int s = 0; s < MAPS; s++) {
			reset_map(st->maps[s], false);
		}
	}
	st->last_frame = frame;

	auto free_map = [&](FellowVSMLocalMapState &m) {
		for (uint32_t i = 0; i < m.phys.size(); i++) {
			if (m.phys[i]) {
				st->free_phys.push_back(m.phys[i] - 1);
			}
		}
		reset_map(m, false);
	};

	// Milestone 312 (decision 0463): a light that moved two frames in a row (a fire's light following its flames) keeps
	// the shadow atlas until it has been still for 4 frames — its maps would start over every frame, their pages never
	// drawn (the requests read back are for maps already gone).
	{
		uint32_t kept = 0;
		for (uint32_t i = 0; i < spots.size(); i++) {
			Instance *ins = spots[i].light;
			const RID li = static_cast<InstanceLightData *>(ins->base_data)->instance;
			FellowVSMLocalMotion *mo = st->motion.getptr(li);
			if (mo == nullptr) {
				FellowVSMLocalMotion first;
				first.xf = ins->transform;
				mo = &st->motion.insert(li, first)->value;
			} else if (!mo->xf.is_equal_approx(ins->transform)) {
				mo->streak = mo->moved + 1 == frame ? mo->streak + 1 : 1;
				mo->moved = frame;
				mo->xf = ins->transform;
			}
			mo->seen = frame;
			if (mo->streak >= 2 && mo->moved + 4 > frame) {
				continue; // (moving)
			}
			spots[kept++] = spots[i];
		}
		spots.resize(kept);
		if (st->motion.size() > spots.size() + 64) {
			LocalVector<RID> gone;
			for (const KeyValue<RID, FellowVSMLocalMotion> &E : st->motion) {
				if (E.value.seen + 120 < frame) {
					gone.push_back(E.key);
				}
			}
			for (const RID &li : gone) {
				st->motion.erase(li);
			}
		}
		if (spots.is_empty()) {
			for (int s = 0; s < MAPS; s++) {
				if (st->maps[s].map_id != 0) {
					free_map(st->maps[s]);
				}
			}
			Fellow::VSMLocalStats &stats = Fellow::vsm_local_stats();
			for (SafeNumeric<uint64_t> *n : { &stats.maps, &stats.resident, &stats.drawn, &stats.passes, &stats.draws, &stats.drawn_static, &stats.remade, &stats.static_draws, &stats.dynamic_draws, &stats.movers }) {
				n->set(0);
			}
			return; // (the state kept: the lights' moves)
		}
	}

	// Slots: a light keeps its slots (an omni light six in a row) while it is among the frame's; the others take free
	// ones, nearest first, while there are.
	LocalVector<int> slot_of;
	slot_of.resize(spots.size());
	bool slot_used[MAPS] = {};
	for (uint32_t i = 0; i < spots.size(); i++) {
		slot_of[i] = -1;
		const RID li = static_cast<InstanceLightData *>(spots[i].light->base_data)->instance;
		const int want_face = spots[i].maps == 6 ? 0 : -1;
		for (int s = 0; s + spots[i].maps <= MAPS; s++) {
			if (st->maps[s].map_id != 0 && st->maps[s].light_instance == li && st->maps[s].face == want_face) {
				slot_of[i] = s;
				for (int k = 0; k < spots[i].maps; k++) {
					slot_used[s + k] = true;
				}
				break;
			}
		}
	}
	for (int s = 0; s < MAPS; s++) {
		if (!slot_used[s] && st->maps[s].map_id != 0) {
			free_map(st->maps[s]); // (its light is not among the frame's)
		}
	}
	for (uint32_t i = 0; i < spots.size(); i++) {
		if (slot_of[i] >= 0) {
			continue;
		}
		for (int s = 0; s + spots[i].maps <= MAPS; s++) {
			bool free_run = true;
			for (int k = 0; k < spots[i].maps && free_run; k++) {
				free_run = !slot_used[s + k];
			}
			if (free_run) {
				slot_of[i] = s;
				for (int k = 0; k < spots[i].maps; k++) {
					slot_used[s + k] = true;
				}
				break;
			}
		}
	}

	// Each light's cameras (an omni light's six, decision 0460: its cube's faces, face 5 its own space); a map whose
	// camera changed starts over.
	static const Vector3 face_dir[6] = { Vector3(1, 0, 0), Vector3(-1, 0, 0), Vector3(0, 1, 0), Vector3(0, -1, 0), Vector3(0, 0, 1), Vector3(0, 0, -1) };
	static const Vector3 face_up[6] = { Vector3(0, 1, 0), Vector3(0, 1, 0), Vector3(0, 0, 1), Vector3(0, 0, -1), Vector3(0, 1, 0), Vector3(0, 1, 0) };
	for (uint32_t i = 0; i < spots.size(); i++) {
		if (slot_of[i] < 0) {
			continue; // (no slots left)
		}
		Instance *ins = spots[i].light;
		Transform3D lxf = ins->transform;
		lxf.orthonormalize();
		const bool omni = spots[i].maps == 6;
		const float angle = omni ? 45.0f : CLAMP(float(RSG::light_storage->light_get_param(ins->base, RSE::LIGHT_PARAM_SPOT_ANGLE)), 1.0f, 85.0f);
		const float tan_half = omni ? 1.0f : Math::tan(Math::deg_to_rad(angle));
		const float range = MAX(0.01f, float(RSG::light_storage->light_get_param(ins->base, RSE::LIGHT_PARAM_RANGE)));
		const RID li = static_cast<InstanceLightData *>(ins->base_data)->instance;
		// Decision 0461: a light with a size and a shadow blur casts soft shadows (as the atlas's PCSS takes them).
		const float lsize = float(RSG::light_storage->light_get_param(ins->base, RSE::LIGHT_PARAM_SIZE));
		const float blur = float(RSG::light_storage->light_get_param(ins->base, RSE::LIGHT_PARAM_SHADOW_BLUR));
		const float soft_size = (lsize > 0.0f && blur > 0.0f) ? lsize * blur : 0.0f;
		for (int k = 0; k < spots[i].maps; k++) {
		FellowVSMLocalMapState &m = st->maps[slot_of[i] + k];
		const int face = omni ? k : -1;
		Transform3D xf = lxf;
		if (omni && face != 5) {
			xf.basis = lxf.basis * Basis::looking_at(face_dir[face], face_up[face]);
		}
		if (m.map_id == 0 || m.light_instance != li || m.face != face || !m.transform.is_equal_approx(xf) || m.tan_half != tan_half || m.range != range) {
			free_map(m);
			reset_map(m, true);
			m.light_instance = li;
			m.map_id = fellow_vsm_local_next_id++;
			m.face = face;
			m.transform = xf;
			m.tan_half = tan_half;
			m.range = range;
		}
		m.last_frame = frame;
		m.light_size = soft_size;
		}
	}

	// The latest requests read back (a few frames old).
	{
		Fellow::VSMLocalRequests r;
		if (Fellow::vsm_local_requests_take(p_render_buffers->get_instance_id(), r) && r.state_id == st->state_id) {
			st->requests_frame = r.frame;
			uint64_t count = 0;
			for (int s = 0; s < MAPS; s++) {
				FellowVSMLocalMapState &m = st->maps[s];
				if (m.map_id == 0 || r.map_ids[s] != m.map_id) {
					continue;
				}
				const uint32_t *words = reinterpret_cast<const uint32_t *>(r.bits.ptr() + size_t(s) * Fellow::VSM_LOCAL_MAP_WORDS * 4);
				m.missing = 0;
				for (int w = 0; w < Fellow::VSM_LOCAL_MAP_WORDS; w++) {
					const uint32_t word = words[w];
					if (word == 0) {
						continue; // (most words: no page asked for)
					}
					for (int b = 0; b < 32; b++) {
						const int e = w * 32 + b;
						if ((word & (1u << b)) && e < ENTRIES) {
							m.asked[e] = r.frame;
							count++;
							m.missing += m.phys[e] ? 0 : 1;
						}
					}
				}
			}
			Fellow::vsm_local_stats().requested.set(count);
		}
	}

	// Pages asked for and not resident: allocated, the coarse mips first; the pool full, the pages asked for longest
	// ago (and not by the latest requests) evicted.
	{
		struct Victim {
			uint64_t asked;
			uint16_t map;
			uint16_t entry;
			bool operator<(const Victim &p_other) const { return asked < p_other.asked; }
		};
		LocalVector<Victim> victims;
		bool victims_made = false;
		uint32_t next_victim = 0;
		int budget = Fellow::vsm_max_new_pages();
		for (int mip = MIPS - 1; mip >= 0 && budget > 0; mip--) {
			const int from = Fellow::vsm_local_mip_offset(mip);
			const int count = (64 >> mip) * (64 >> mip);
			for (int s = 0; s < MAPS && budget > 0; s++) {
				FellowVSMLocalMapState &m = st->maps[s];
				if (m.map_id == 0 || m.last_frame != frame || st->requests_frame == 0 || m.missing == 0) {
					continue;
				}
				for (int e = from; e < from + count && budget > 0; e++) {
					if (m.phys[e] || m.asked[e] != st->requests_frame) {
						continue;
					}
					if (st->free_phys.is_empty()) {
						if (!victims_made) {
							victims_made = true;
							for (int vs = 0; vs < MAPS; vs++) {
								const FellowVSMLocalMapState &vm = st->maps[vs];
								for (uint32_t ve = 0; ve < vm.phys.size(); ve++) {
									if (vm.phys[ve] && vm.asked[ve] < st->requests_frame) {
										Victim v;
										v.asked = vm.asked[ve];
										v.map = uint16_t(vs);
										v.entry = uint16_t(ve);
										victims.push_back(v);
									}
								}
							}
							victims.sort();
						}
						if (next_victim >= victims.size()) {
							budget = 0;
							break;
						}
						const Victim &v = victims[next_victim++];
						FellowVSMLocalMapState &vm = st->maps[v.map];
						st->free_phys.push_back(vm.phys[v.entry] - 1);
						vm.phys[v.entry] = 0;
						{
							int pm, px, py;
							_fellow_vsm_local_entry_xy(v.entry, pm, px, py);
							vm.rows[_fellow_vsm_local_row_offset(pm) + py] &= ~(uint64_t(1) << px);
						}
						if (vm.drawn[v.entry]) {
							vm.table_changed = true;
						}
						vm.drawn[v.entry] = 0;
						if (vm.dirty[v.entry]) {
							vm.dirty_count--;
						}
						vm.dirty[v.entry] = 0;
						vm.static_ok[v.entry] = 0;
						vm.resident--;
						if (vm.asked[v.entry] == st->requests_frame) {
							vm.missing++;
						}
					}
					m.phys[e] = st->free_phys[st->free_phys.size() - 1] + 1;
					{
						int pm, px, py;
						_fellow_vsm_local_entry_xy(e, pm, px, py);
						m.rows[_fellow_vsm_local_row_offset(pm) + py] |= uint64_t(1) << px;
					}
					st->free_phys.resize(st->free_phys.size() - 1);
					m.drawn[e] = 0;
					m.static_ok[e] = 0;
					m.dirty[e] = 1;
					m.dirty_count++;
					m.resident++;
					m.missing -= m.missing > 0 ? 1 : 0;
					budget--;
				}
			}
		}
	}

	// A map's texture-space rectangle of a world box (false: it casts nothing into the map).
	auto project = [&](const FellowVSMLocalMapState &p_m, const Transform3D &p_inv, const Vector3 &p_center, const Vector3 &p_extents, Rect2 &r_rect) -> bool {
		const Vector3 c = p_inv.xform(p_center);
		const Basis &b = p_inv.basis;
		const Vector3 e(Math::abs(b.rows[0][0]) * p_extents.x + Math::abs(b.rows[0][1]) * p_extents.y + Math::abs(b.rows[0][2]) * p_extents.z,
				Math::abs(b.rows[1][0]) * p_extents.x + Math::abs(b.rows[1][1]) * p_extents.y + Math::abs(b.rows[1][2]) * p_extents.z,
				Math::abs(b.rows[2][0]) * p_extents.x + Math::abs(b.rows[2][1]) * p_extents.y + Math::abs(b.rows[2][2]) * p_extents.z);
		const real_t d_near = -(c.z + e.z);
		const real_t d_far = -(c.z - e.z);
		const real_t z_near = MIN(real_t(0.025), real_t(p_m.range));
		if (d_far < z_near) {
			return false; // (behind the light)
		}
		const real_t qx = MAX(real_t(0), Math::abs(c.x) - e.x), qy = MAX(real_t(0), Math::abs(c.y) - e.y), qz = MAX(real_t(0), Math::abs(c.z) - e.z);
		if (qx * qx + qy * qy + qz * qz > real_t(p_m.range) * real_t(p_m.range)) {
			return false; // (beyond the light's range)
		}
		if (d_near < z_near) {
			r_rect = Rect2(0, 0, 1, 1);
			return true;
		}
		const real_t k = real_t(0.5) / real_t(p_m.tan_half);
		const real_t x0 = MIN((c.x - e.x) / d_near, (c.x - e.x) / d_far), x1 = MAX((c.x + e.x) / d_near, (c.x + e.x) / d_far);
		const real_t y0 = MIN((c.y - e.y) / d_near, (c.y - e.y) / d_far), y1 = MAX((c.y + e.y) / d_near, (c.y + e.y) / d_far);
		const real_t u0 = real_t(0.5) + x0 * k, u1 = real_t(0.5) + x1 * k, v0 = real_t(0.5) + y0 * k, v1 = real_t(0.5) + y1 * k;
		if (u1 < 0 || v1 < 0 || u0 > 1 || v0 > 1) {
			return false;
		}
		r_rect = Rect2(MAX(u0, real_t(0)), MAX(v0, real_t(0)), MIN(u1, real_t(1)) - MAX(u0, real_t(0)), MIN(v1, real_t(1)) - MAX(v0, real_t(0)));
		return true;
	};
	// The resident pages under a rectangle, on every mip: their static layers to draw again (p_static), else their pages
	// read to make again this frame (milestone 312, decision 0463).
	const uint32_t stamp = uint32_t(frame * 2 + 1); // (never 0, a page never marked; another every frame)
	auto mark_rect = [&](FellowVSMLocalMapState &p_m, const Rect2 &p_rect, bool p_static) {
		for (int mip = 0; mip < MIPS; mip++) {
			const int side = 64 >> mip;
			const int x0 = CLAMP(int(Math::floor(p_rect.position.x * side)), 0, side - 1);
			const int y0 = CLAMP(int(Math::floor(p_rect.position.y * side)), 0, side - 1);
			const int x1 = CLAMP(int(Math::floor((p_rect.position.x + p_rect.size.x) * side)), 0, side - 1);
			const int y1 = CLAMP(int(Math::floor((p_rect.position.y + p_rect.size.y) * side)), 0, side - 1);
			const int off = Fellow::vsm_local_mip_offset(mip);
			const int ro = _fellow_vsm_local_row_offset(mip);
			const uint64_t span = (x1 - x0 + 1 >= 64 ? ~uint64_t(0) : ((uint64_t(1) << (x1 - x0 + 1)) - 1)) << x0;
			for (int y = y0; y <= y1; y++) {
				uint64_t bits = p_m.rows[ro + y] & span; // (milestone 314: the resident pages alone)
				while (bits) {
					const int x = _fellow_lowest_bit(bits);
					bits &= bits - 1;
					const int e = off + y * side + x;
					if (p_static) {
						if (!p_m.dirty[e]) {
							p_m.dirty[e] = 1;
							p_m.dirty_count++;
						}
					} else if (p_m.remake_stamp[e] != stamp) {
						p_m.remake_stamp[e] = stamp;
						p_m.remake.push_back(uint16_t(e));
					}
				}
			}
		}
	};

	Transform3D inv[MAPS];
	int active[MAPS];
	int active_count = 0;
	for (int s = 0; s < MAPS; s++) {
		if (st->maps[s].map_id != 0 && st->maps[s].last_frame == frame) {
			inv[s] = st->maps[s].transform.affine_inverse();
			active[active_count++] = s;
			st->maps[s].remake.clear();
		}
	}

	// Static casters changed or gone since last frame: their boxes' static layers drawn again.
	for (const Scenario::FellowShadowInvalidation &ev : scenario->fellow_shadow_invalidations) {
		if (ev.seq <= st->last_event_seq) {
			continue;
		}
		for (int a = 0; a < active_count; a++) {
			FellowVSMLocalMapState &m = st->maps[active[a]];
			Rect2 r;
			if (project(m, inv[active[a]], ev.aabb.get_center(), ev.aabb.size * 0.5, r)) {
				mark_rect(m, r, true);
			}
		}
	}
	st->last_event_seq = scenario->fellow_shadow_event_seq;

	// The dynamic casters: their pages made again from the static layers, now and where they were (moved, animated). One
	// no longer dynamic (static again, or gone): the static layers where it was drawn again (it is in them from now on).
	// Then the static casters of the maps with static layers to draw (milestone 311, decision 0462: a caster's box
	// projected into the maps only where it counts).
	thread_local LocalVector<FellowVSMLocalCandidate> candidates[MAPS]; // the static casters of the maps drawing static layers
	thread_local LocalVector<FellowVSMLocalCandidate> movers[MAPS]; // the dynamic casters in each map
	thread_local HashSet<RenderGeometryInstance *> movers_all;
	movers_all.clear();
	for (int a = 0; a < active_count; a++) {
		candidates[active[a]].clear();
		movers[active[a]].clear();
	}
	const uint32_t frame32 = uint32_t(frame);
	const uint32_t static_frames32 = uint32_t(MAX(0, Fellow::directional_shadow_cache_static_frames()));
	auto is_dynamic = [&](const InstanceData &p_idata) -> bool {
		return (frame32 - p_idata.fellow_change_frame < static_frames32) || (p_idata.flags & InstanceData::FLAG_FELLOW_SHADOW_NOCACHE);
	};
	auto caster = [&](uint32_t p_i) -> bool {
		const InstanceData &idata = scenario->instance_data[p_i];
		const uint32_t base_type = idata.flags & InstanceData::FLAG_BASE_TYPE_MASK;
		if (!((1 << base_type) & RSE::INSTANCE_GEOMETRY_MASK) || !(idata.flags & InstanceData::FLAG_CAST_SHADOWS) || idata.instance_geometry == nullptr || (idata.flags & InstanceData::FLAG_FELLOW_HLOD_PROXY) || !(p_cull_data.visible_layers & idata.layer_mask)) {
			return false;
		}
		const uint32_t visibility_flags = idata.flags & (InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN_CLOSE_RANGE | InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN | InstanceData::FLAG_VISIBILITY_DEPENDENCY_FADE_CHILDREN);
		if (visibility_flags == InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN_CLOSE_RANGE || visibility_flags == InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN) {
			return false;
		}
		if (visibility_flags == InstanceData::FLAG_VISIBILITY_DEPENDENCY_NEEDS_CHECK) {
			const bool range_ok = (idata.visibility_index == -1) || _visibility_range_check<false>(scenario->instance_visibility[idata.visibility_index], p_cull_data.cam_transform.origin, p_cull_data.visibility_viewport_mask) == 0;
			if (!range_ok || !_visibility_parent_check(p_cull_data, idata)) {
				return false;
			}
		}
		return true;
	};
	auto box = [&](uint32_t p_i, Vector3 &r_center, Vector3 &r_extents) {
		const real_t *bb = scenario->instance_aabbs[p_i].bounds;
		r_center = Vector3((bb[0] + bb[3]) * 0.5, (bb[1] + bb[4]) * 0.5, (bb[2] + bb[5]) * 0.5);
		r_extents = Vector3((bb[3] - bb[0]) * 0.5, (bb[4] - bb[1]) * 0.5, (bb[5] - bb[2]) * 0.5);
	};
	// (milestone 314, decision 0466: a caster's box tested once against each light's sphere before its maps — an omni
	// light's six — are projected into)
	Vector3 light_origin[MAPS];
	real_t light_range2[MAPS];
	int light_of[MAPS];
	int light_count = 0;
	for (int a = 0; a < active_count; a++) {
		const FellowVSMLocalMapState &m = st->maps[active[a]];
		if (a > 0 && st->maps[active[a - 1]].light_instance == m.light_instance) {
			light_of[a] = light_of[a - 1];
			continue;
		}
		light_origin[light_count] = m.transform.origin;
		light_range2[light_count] = real_t(m.range) * real_t(m.range);
		light_of[a] = light_count++;
	}
	auto in_lights = [&](const Vector3 &p_center, const Vector3 &p_extents, bool *r_in) -> bool {
		bool any = false;
		for (int l = 0; l < light_count; l++) {
			const Vector3 d = (p_center - light_origin[l]).abs() - p_extents;
			const real_t qx = MAX(real_t(0), d.x), qy = MAX(real_t(0), d.y), qz = MAX(real_t(0), d.z);
			r_in[l] = qx * qx + qy * qy + qz * qz <= light_range2[l];
			any = any || r_in[l];
		}
		return any;
	};
	for (uint32_t i = 0; i < scenario->instance_data.size(); i++) {
		const InstanceData &idata = scenario->instance_data[i];
		if (!is_dynamic(idata)) {
			continue;
		}
		Vector3 center, extents;
		box(i, center, extents);
		bool in[MAPS];
		if (!in_lights(center, extents, in) || !caster(i)) {
			continue;
		}
		bool in_any_map = false;
		for (int a = 0; a < active_count; a++) {
			const int s = active[a];
			Rect2 r;
			if (in[light_of[a]] && project(st->maps[s], inv[s], center, extents, r)) {
				FellowVSMLocalCandidate cd;
				cd.geometry = idata.instance_geometry;
				cd.u0 = r.position.x;
				cd.v0 = r.position.y;
				cd.u1 = r.position.x + r.size.x;
				cd.v1 = r.position.y + r.size.y;
				movers[s].push_back(cd);
				mark_rect(st->maps[s], r, false);
				in_any_map = true;
			}
		}
		if (in_any_map) {
			movers_all.insert(idata.instance_geometry); // (one out of every map now: where it was, the static layers drawn again)
		}
	}
	bool drawing[MAPS] = {};
	bool any_drawing = false;
	uint32_t mover_count = 0;
	for (int a = 0; a < active_count; a++) {
		FellowVSMLocalMapState &m = st->maps[active[a]];
		for (const FellowVSMLocalCandidate &cd : m.dynamic_prev) {
			// (still dynamic and in a map, out of this one now: its pages here made again)
			mark_rect(m, Rect2(cd.u0, cd.v0, cd.u1 - cd.u0, cd.v1 - cd.v0), !movers_all.has(cd.geometry));
		}
		m.dynamic_prev = movers[active[a]];
		mover_count += movers[active[a]].size();
		drawing[active[a]] = m.dirty_count > 0;
		any_drawing = any_drawing || drawing[active[a]];
	}
	if (any_drawing) {
		for (uint32_t i = 0; i < scenario->instance_data.size(); i++) {
			if (is_dynamic(scenario->instance_data[i])) {
				continue;
			}
			Vector3 center, extents;
			box(i, center, extents);
			bool in[MAPS];
			if (!in_lights(center, extents, in) || !caster(i)) {
				continue;
			}
			for (int a = 0; a < active_count; a++) {
				const int s = active[a];
				Rect2 r;
				if (!drawing[s] || !in[light_of[a]] || !project(st->maps[s], inv[s], center, extents, r)) {
					continue;
				}
				FellowVSMLocalCandidate cd;
				cd.geometry = scenario->instance_data[i].instance_geometry;
				cd.u0 = r.position.x;
				cd.v0 = r.position.y;
				cd.u1 = r.position.x + r.size.x;
				cd.v1 = r.position.y + r.size.y;
				candidates[s].push_back(cd);
			}
		}
	}

	// The frame: each map's table; the static passes over the regions with static layers to draw (the static casters),
	// then — after the renderer copies the static layers of the pages made again into the pages read — the dynamic
	// passes over the regions with pages made again (the dynamic casters). At most STATIC_PASS_CAP static passes (the rest
	// wait), PASS_CAP in all.
	constexpr uint32_t STATIC_PASS_CAP = 160;
	constexpr uint32_t PASS_CAP = 240;
	constexpr int R = Fellow::VSM_REGION;
	const int dynamic_region = Fellow::vsm_local_dynamic_region(); // milestone 312
	thread_local LocalVector<Fellow::VSMLocalFrame::Pass> dynamic_passes;
	dynamic_passes.clear();
	uint32_t lists_used = 0;
	auto take_list = [&]() -> PagedArray<RenderGeometryInstance *> * {
		if (st->pass_lists.size() <= lists_used) {
			PagedArray<RenderGeometryInstance *> *list = memnew(PagedArray<RenderGeometryInstance *>);
			list->set_page_pool(&geometry_instance_cull_page_pool);
			st->pass_lists.push_back(list);
		}
		PagedArray<RenderGeometryInstance *> *list = st->pass_lists[lists_used++];
		list->clear();
		return list;
	};
	auto entry_page = [&](int p_e, int &r_mip, int &r_x, int &r_y) {
		_fellow_vsm_local_entry_xy(p_e, r_mip, r_x, r_y);
	};
	uint32_t static_passes = 0;
	uint32_t resident = 0;
	uint32_t drawn_static = 0;
	uint32_t remade = 0;
	uint64_t static_draws = 0;
	uint64_t dynamic_draws = 0;
	f.map_count = 0;
	for (int s = 0; s < MAPS; s++) {
		Fellow::VSMLocalMap &fm = f.maps[s];
		fm.light_instance = RID();
		fm.map_id = 0;
		fm.face = -1;
		fm.table = nullptr;
	}
	for (int a = 0; a < active_count; a++) {
		const int s = active[a];
		FellowVSMLocalMapState &m = st->maps[s];
		Fellow::VSMLocalMap &fm = f.maps[s];
		fm.light_instance = m.light_instance;
		fm.map_id = m.map_id;
		fm.transform = m.transform;
		fm.tan_half = m.tan_half;
		fm.range = m.range;
		fm.face = m.face;
		fm.light_size = m.light_size;
		fm.z_near = MIN(0.025f, m.range);
		f.map_count = MAX(f.map_count, s + 1);
		resident += m.resident;

		// The table without a frame's bits: made again whole where it changed (a new map, a page evicted), else only the
		// entries last frame's bits touched.
		// (milestone 314, decision 0466: the entries that change from the frame before, from and to)
		uint32_t changed_from = uint32_t(ENTRIES);
		uint32_t changed_to = 0;
		if (m.table_changed) {
			for (int e = 0; e < ENTRIES; e++) {
				m.table[e] = (m.phys[e] && m.drawn[e]) ? m.phys[e] : 0; // (a page never made yet is not looked up)
			}
			m.table_changed = false;
			changed_from = 0;
			changed_to = uint32_t(ENTRIES);
		} else {
			for (const uint16_t e : m.touched) {
				m.table[e] = (m.phys[e] && m.drawn[e]) ? m.phys[e] : 0;
				changed_from = MIN(changed_from, uint32_t(e));
				changed_to = MAX(changed_to, uint32_t(e) + 1);
			}
		}
		m.touched.clear();

		// The static passes.
		for (int mip = 0; mip < MIPS && m.dirty_count > 0; mip++) {
			const int side = 64 >> mip;
			const int off = Fellow::vsm_local_mip_offset(mip);
			const int regions = MAX(1, side / R);
			const int rs = MIN(side, R);
			for (int ry = 0; ry < regions; ry++) {
				for (int rx = 0; rx < regions; rx++) {
					int32_t mn[2] = { INT32_MAX, INT32_MAX };
					int32_t mx[2] = { INT32_MIN, INT32_MIN };
					for (int y = ry * rs; y < (ry + 1) * rs; y++) {
						for (int x = rx * rs; x < (rx + 1) * rs; x++) {
							const int e = off + y * side + x;
							if (m.phys[e] && m.dirty[e] == 1) {
								mn[0] = MIN(mn[0], x);
								mn[1] = MIN(mn[1], y);
								mx[0] = MAX(mx[0], x);
								mx[1] = MAX(mx[1], y);
							}
						}
					}
					if (mn[0] == INT32_MAX || static_passes >= STATIC_PASS_CAP) {
						continue; // (nothing to draw, or no pass left this frame: drawn later)
					}
					for (int y = mn[1]; y <= mx[1]; y++) {
						for (int x = mn[0]; x <= mx[0]; x++) {
							const int e = off + y * side + x;
							if (m.phys[e] && m.dirty[e] == 1) {
								m.dirty[e] = 2; // (its static layer drawn this frame)
								m.dirty_count--;
								f.clear_pages.push_back(m.phys[e] - 1);
								f.copy_pages.push_back(m.phys[e] - 1);
								m.table[e] = m.phys[e] | Fellow::VSM_ENTRY_STATIC_DRAWN;
								m.touched.push_back(uint16_t(e));
								drawn_static++;
							}
						}
					}
					PagedArray<RenderGeometryInstance *> *list = take_list();
					const real_t pu0 = real_t(mn[0]) / side, pv0 = real_t(mn[1]) / side;
					const real_t pu1 = real_t(mx[0] + 1) / side, pv1 = real_t(mx[1] + 1) / side;
					for (const FellowVSMLocalCandidate &cd : candidates[s]) {
						if (cd.u1 >= pu0 && cd.u0 <= pu1 && cd.v1 >= pv0 && cd.v0 <= pv1) {
							list->push_back(cd.geometry);
						}
					}
					Fellow::VSMLocalFrame::Pass pass;
					pass.map = s;
					pass.mip = mip;
					pass.dynamic = false;
					pass.page_min[0] = mn[0];
					pass.page_min[1] = mn[1];
					pass.page_max[0] = mx[0];
					pass.page_max[1] = mx[1];
					pass.instances = list;
					static_draws += list->size();
					f.passes.push_back(pass);
					static_passes++;
				}
			}
		}

		// The dynamic passes: the pages to make again whose static layer is drawn (or drawn now), a pass per region of
		// local_dynamic_region pages a side (the bounding rectangle of its pages: the casters' fragments outside it clipped).
		if (!m.remake.is_empty()) {
			const int RD = dynamic_region;
			const int max_regions = (64 / RD) * (64 / RD);
			thread_local LocalVector<int32_t> bounds_store;
			bounds_store.resize(size_t(MIPS) * max_regions * 4);
			for (int i = 0; i < MIPS * max_regions; i++) {
				bounds_store[i * 4] = INT32_MAX;
			}
			auto bounds_at = [&](int p_mip, int p_region) -> int32_t * {
				return bounds_store.ptr() + (size_t(p_mip) * max_regions + p_region) * 4;
			};
			auto region_of = [&](int p_mip, int p_x, int p_y) -> int {
				const int side = 64 >> p_mip;
				const int regions = MAX(1, side / RD);
				const int rs = MIN(side, RD);
				return (p_y / rs) * regions + (p_x / rs);
			};
			for (const uint16_t e : m.remake) {
				if (!m.phys[e] || !(m.static_ok[e] || m.dirty[e] == 2)) {
					continue; // (its static layer not drawn yet: made when it is)
				}
				int mip, x, y;
				entry_page(e, mip, x, y);
				int32_t *b = bounds_at(mip, region_of(mip, x, y));
				if (b[0] == INT32_MAX) {
					b[0] = x;
					b[1] = y;
					b[2] = x;
					b[3] = y;
				} else {
					b[0] = MIN(b[0], x);
					b[1] = MIN(b[1], y);
					b[2] = MAX(b[2], x);
					b[3] = MAX(b[3], y);
				}
			}
			for (int mip = 0; mip < MIPS; mip++) {
				const int side = 64 >> mip;
				const int mip_regions = MAX(1, side / RD) * MAX(1, side / RD);
				for (int r = 0; r < mip_regions; r++) {
					int32_t *b = bounds_at(mip, r);
					if (b[0] == INT32_MAX) {
						continue;
					}
					if (static_passes + dynamic_passes.size() >= PASS_CAP) {
						b[0] = INT32_MAX; // (no pass left: its pages not made again this frame)
						continue;
					}
					PagedArray<RenderGeometryInstance *> *list = take_list();
					const real_t pu0 = real_t(b[0]) / side, pv0 = real_t(b[1]) / side;
					const real_t pu1 = real_t(b[2] + 1) / side, pv1 = real_t(b[3] + 1) / side;
					for (const FellowVSMLocalCandidate &cd : movers[s]) {
						if (cd.u1 >= pu0 && cd.u0 <= pu1 && cd.v1 >= pv0 && cd.v0 <= pv1) {
							list->push_back(cd.geometry);
						}
					}
					Fellow::VSMLocalFrame::Pass pass;
					pass.map = s;
					pass.mip = mip;
					pass.dynamic = true;
					pass.page_min[0] = b[0];
					pass.page_min[1] = b[1];
					pass.page_max[0] = b[2];
					pass.page_max[1] = b[3];
					pass.instances = list;
					dynamic_draws += list->size();
					dynamic_passes.push_back(pass);
				}
			}
			for (const uint16_t e : m.remake) {
				if (!m.phys[e] || !(m.static_ok[e] || m.dirty[e] == 2)) {
					continue;
				}
				int mip, x, y;
				entry_page(e, mip, x, y);
				if (bounds_at(mip, region_of(mip, x, y))[0] == INT32_MAX) {
					continue;
				}
				if (m.table[e] & Fellow::VSM_ENTRY_STATIC_DRAWN) {
					m.table[e] |= Fellow::VSM_ENTRY_DRAWN; // (copied already)
				} else {
					m.table[e] = m.phys[e] | Fellow::VSM_ENTRY_DRAWN;
					m.touched.push_back(e);
					f.copy_pages.push_back(m.phys[e] - 1);
				}
				remade++;
			}
			m.remake.clear();
		}

		// The pages made this frame are looked up from now on; a static layer drawn is kept.
		for (const uint16_t e : m.touched) {
			m.drawn[e] = 1;
			if (m.dirty[e] == 2) {
				m.dirty[e] = 0;
				m.static_ok[e] = 1;
			}
			changed_from = MIN(changed_from, uint32_t(e));
			changed_to = MAX(changed_to, uint32_t(e) + 1);
		}
		m.table_version++;
		fm.table = m.table.ptr();
		fm.table_version = m.table_version;
		fm.table_from = changed_to > changed_from ? changed_from : 0;
		fm.table_to = changed_to > changed_from ? changed_to : 0;
	}
	for (const Fellow::VSMLocalFrame::Pass &pass : dynamic_passes) {
		f.passes.push_back(pass);
	}
	f.active = active_count > 0;
	f.frame = frame;
	f.state_id = st->state_id;
	f.pool_pages = pool_pages;
	f.lod_bias = Fellow::vsm_lod_bias();
	f.resident = resident;
	f.drawn = f.copy_pages.size();
	Fellow::VSMLocalStats &stats = Fellow::vsm_local_stats();
	stats.maps.set(active_count);
	stats.resident.set(resident);
	stats.drawn.set(f.drawn);
	stats.passes.set(f.passes.size());
	stats.draws.set(static_draws + dynamic_draws);
	stats.drawn_static.set(drawn_static);
	stats.remade.set(remade);
	stats.static_draws.set(static_draws);
	stats.dynamic_draws.set(dynamic_draws);
	stats.movers.set(mover_count);
}

/* FellowEngine: SDFGI follows the scene (docs/decisions/0397-sdfgi-follows-changes.md) */

bool RendererSceneCull::_fellow_gi_relevant(const Instance *p_instance) {
	// Voxelized by SDFGI (static GI mode), not skinned or with blend shapes (they move every frame: stock's way), not
	// particles (their boxes follow the weather, their light is not SDFGI's), not under a metre (a bird, a cup, a barrel:
	// too small to change SDFGI's light noticeably, and often moving; a box not placed yet is judged when it is).
	if (p_instance->scenario == nullptr || !((1 << p_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) || p_instance->base_type == RSE::INSTANCE_PARTICLES || !p_instance->baked_light || p_instance->mesh_instance.is_valid()) {
		return false;
	}
	return !p_instance->transformed_aabb.has_volume() || p_instance->transformed_aabb.get_longest_axis_size() >= 1.0f;
}

// An instance whose changes were logged three times within 600 frames changes too often to follow (a prop carried, a
// script's animation): not logged for the next 1800 frames.
bool RendererSceneCull::_fellow_gi_allowed(Instance *p_instance, uint64_t p_frame) {
	if (p_frame < p_instance->fellow_gi_quiet_until) {
		return false;
	}
	if (p_instance->fellow_gi_logged_frame == 0 || p_instance->fellow_gi_logged_frame + 600 <= p_frame) {
		p_instance->fellow_gi_logged_frame = p_frame; // (a new window of 600 frames)
		p_instance->fellow_gi_logged_count = 0;
	}
	if (p_instance->fellow_gi_logged_count >= 3) {
		// A fourth change within 600 frames: quiet for 1800 (its changes put off, logged as one when it ends).
		p_instance->fellow_gi_quiet_until = p_frame + 1800;
		return false;
	}
	p_instance->fellow_gi_logged_count++;
	return true;
}

// A change put off (the instance moving, or quiet): the box it had joins the ones to log when it is logged.
void RendererSceneCull::_fellow_gi_defer(Instance *p_instance, const AABB &p_aabb) {
	if (p_instance->scenario == nullptr) {
		return;
	}
	if (p_aabb.has_volume()) {
		p_instance->fellow_gi_pending_box = p_instance->fellow_gi_pending ? p_instance->fellow_gi_pending_box.merge(p_aabb) : p_aabb;
		p_instance->fellow_gi_pending = true;
	}
	p_instance->scenario->fellow_gi_unsettled.insert(p_instance);
}

AABB RendererSceneCull::_fellow_gi_take_pending(Instance *p_instance, const AABB &p_aabb) {
	if (!p_instance->fellow_gi_pending) {
		return p_aabb;
	}
	p_instance->fellow_gi_pending = false;
	return p_aabb.has_volume() ? p_instance->fellow_gi_pending_box.merge(p_aabb) : p_instance->fellow_gi_pending_box;
}

// A material's parameter values changed in place (MaterialStorage tells its users once the values have stayed put):
// the instance's box, as it is, for SDFGI; nothing else about the instance changed.
void RendererSceneCull::_fellow_gi_material_changed(Instance *p_instance) {
	if (!Fellow::sdfgi_follow_changes() || !p_instance->scenario || p_instance->array_index < 0 || !_fellow_gi_relevant(p_instance)) {
		return;
	}
	if (_fellow_gi_allowed(p_instance, RSG::rasterizer->get_frame_number())) {
		_fellow_gi_log(p_instance, _fellow_gi_take_pending(p_instance, p_instance->transformed_aabb));
	} else {
		_fellow_gi_defer(p_instance, p_instance->transformed_aabb);
	}
}

void RendererSceneCull::_fellow_gi_log(Instance *p_instance, const AABB &p_aabb, uint64_t p_frame) {
	Scenario *scenario = p_instance->scenario;
	// (an instance under a metre: too small to change SDFGI's light noticeably; judged by its own box, not by the boxes
	// it had while moving)
	const AABB &own = p_instance->transformed_aabb.has_volume() ? p_instance->transformed_aabb : p_aabb;
	if (scenario == nullptr || !p_aabb.has_volume() || own.get_longest_axis_size() < 1.0f) {
		return;
	}
	Scenario::FellowGIChange ev;
	ev.aabb = p_aabb;
	ev.seq = ++scenario->fellow_gi_change_seq;
	// The first frame drawn with the change (a cascade voxelized in it or later holds it already).
	const uint64_t frame = RSG::rasterizer->get_frame_number();
	ev.frame = p_frame != 0 ? p_frame : frame;
	scenario->fellow_gi_changes.push_back(ev);
	Fellow::sdfgi_follow_stats().changes.increment();
	print_verbose(vformat("SDFGI follows the scene: a change logged at frame %d (instance id %d, first drawn in frame %d, box %s).", (int64_t)frame, (int64_t)p_instance->object_id, (int64_t)ev.frame, String(p_aabb)));
}

// The changes since this view's SDFGI was last given them (all of them when some were forgotten since); the instances
// that stopped moving logged first; changes no view has to see any more forgotten.
void RendererSceneCull::_fellow_gi_changes_for_view(Scenario *p_scenario, RID p_viewport, const Ref<RenderSceneBuffers> &p_render_buffers) {
	const uint64_t frame = RSG::rasterizer->get_frame_number();
	if (!Fellow::sdfgi_follow_changes()) {
		fellow_gi_seen.clear();
		p_scenario->fellow_gi_changes.clear();
		p_scenario->fellow_gi_unsettled.clear();
		p_scenario->fellow_gi_dropped_seq = p_scenario->fellow_gi_change_seq;
		return;
	}
	if (!p_scenario->fellow_gi_unsettled.is_empty()) {
		LocalVector<Instance *> settled;
		for (Instance *inst : p_scenario->fellow_gi_unsettled) {
			if (inst->fellow_gi_change_frame + 30 <= frame && frame >= inst->fellow_gi_quiet_until) {
				settled.push_back(inst);
			}
		}
		for (Instance *inst : settled) {
			if (_fellow_gi_allowed(inst, frame)) {
				p_scenario->fellow_gi_unsettled.erase(inst);
				// (its box now, if it is still in the scene, with the boxes it had meanwhile)
				_fellow_gi_log(inst, _fellow_gi_take_pending(inst, inst->indexer_id.is_valid() ? inst->transformed_aabb : AABB()));
			}
		}
	}
	FellowGISeen *seen = fellow_gi_seen.getptr(p_viewport);
	if (seen == nullptr || seen->scenario != p_scenario) {
		// A view new to the scenario: its SDFGI is voxelized from the scene as it is now.
		FellowGISeen s;
		s.scenario = p_scenario;
		s.seq = p_scenario->fellow_gi_change_seq;
		s.frame = frame;
		fellow_gi_seen[p_viewport] = s;
		seen = fellow_gi_seen.getptr(p_viewport);
	} else {
		const bool all = seen->seq < p_scenario->fellow_gi_dropped_seq;
		thread_local LocalVector<AABB> boxes;
		thread_local LocalVector<uint64_t> frames;
		boxes.clear();
		frames.clear();
		for (const Scenario::FellowGIChange &ev : p_scenario->fellow_gi_changes) {
			if (ev.seq > seen->seq) {
				boxes.push_back(ev.aabb);
				frames.push_back(ev.frame);
			}
		}
		if (all || !boxes.is_empty()) {
			scene_render->fellow_sdfgi_changed(p_render_buffers, boxes.ptr(), frames.ptr(), boxes.size(), all);
		}
		seen->seq = p_scenario->fellow_gi_change_seq;
		seen->frame = frame;
	}
	// Views not drawn for 120 frames forgotten; changes every view drawn since has had forgotten (at most 600 frames).
	uint64_t oldest = p_scenario->fellow_gi_change_seq;
	LocalVector<RID> gone;
	for (const KeyValue<RID, FellowGISeen> &E : fellow_gi_seen) {
		if (E.value.frame + 120 < frame) {
			gone.push_back(E.key);
		} else if (E.value.scenario == p_scenario) {
			oldest = MIN(oldest, E.value.seq);
		}
	}
	for (const RID &vp : gone) {
		fellow_gi_seen.erase(vp);
	}
	uint32_t keep_from = 0;
	while (keep_from < p_scenario->fellow_gi_changes.size()) {
		const Scenario::FellowGIChange &ev = p_scenario->fellow_gi_changes[keep_from];
		if (ev.seq > oldest) {
			if (ev.frame + 600 >= frame) {
				break;
			}
			p_scenario->fellow_gi_dropped_seq = MAX(p_scenario->fellow_gi_dropped_seq, ev.seq); // a view has not seen it
		}
		keep_from++;
	}
	if (keep_from > 0) {
		const uint32_t n = p_scenario->fellow_gi_changes.size() - keep_from;
		for (uint32_t i = 0; i < n; i++) {
			p_scenario->fellow_gi_changes[i] = p_scenario->fellow_gi_changes[keep_from + i];
		}
		p_scenario->fellow_gi_changes.resize(n);
	}
}

void RendererSceneCull::_fellow_shadow_events_gc(Scenario *p_scenario, uint64_t p_frame) {
	// Forget invalidation events older than 240 frames. A cache that had not checked them yet (a positional light not
	// drawn since) sees it from fellow_shadow_events_dropped_seq and re-makes its faces.
	LocalVector<Scenario::FellowShadowInvalidation> &events = p_scenario->fellow_shadow_invalidations;
	if (events.is_empty() || events[0].frame + 240 >= p_frame) {
		return;
	}
	LocalVector<Scenario::FellowShadowInvalidation> kept;
	for (const Scenario::FellowShadowInvalidation &ev : events) {
		if (ev.frame + 240 >= p_frame) {
			kept.push_back(ev);
		} else {
			p_scenario->fellow_shadow_events_dropped_seq = MAX(p_scenario->fellow_shadow_events_dropped_seq, ev.seq);
		}
	}
	events = kept;
}

/* FellowEngine positional shadow cache (docs/decisions/0373-positional-shadow-cache.md) */

RendererSceneCull::FellowPosShadowCache *RendererSceneCull::_fellow_pos_shadow_cache_prepare(Instance *p_instance, FellowPosShadowMode p_mode, const Transform3D &p_light_transform, RID p_shadow_atlas, Scenario *p_scenario, uint32_t p_visible_layers, const Vector3 &p_cam_pos) {
	if (!fellow_pos_cache_frame_on) {
		return nullptr;
	}
	InstanceLightData *light = static_cast<InstanceLightData *>(p_instance->base_data);
	const uint64_t frame = RSG::rasterizer->get_frame_number();
	const uint64_t static_frames = (uint64_t)Fellow::directional_shadow_cache_static_frames();
	HashMap<RID, FellowPosShadowCache> &caches = fellow_pos_shadow_caches[p_shadow_atlas];
	FellowPosShadowCache *c = caches.getptr(light->instance);
	if (c == nullptr) {
		FellowPosShadowCache nc;
		nc.cache_id = fellow_dir_shadow_cache_next_id++; // one id space with the directional caches (one FellowShadowCache)
		c = &caches.insert(light->instance, nc)->value;
	}
	c->last_used_frame = frame;

	const RID base = p_instance->base;
	const real_t range = RSG::light_storage->light_get_param(base, RSE::LIGHT_PARAM_RANGE);
	const real_t angle = p_mode == FELLOW_POS_SPOT ? RSG::light_storage->light_get_param(base, RSE::LIGHT_PARAM_SPOT_ANGLE) : 0.0;
	const bool reverse_cull_face = RSG::light_storage->light_get_reverse_cull_face_mode(base);
	const uint32_t caster_mask = RSG::light_storage->light_get_shadow_caster_mask(base);

	// The light itself: a light that moves (or whose range, angle, ... change) is drawn the stock way until it has been
	// unchanged for static_frames frames, as a caster.
	if (c->scenario != p_scenario->self || c->mode != p_mode || c->range != range || c->spot_angle != angle || c->reverse_cull_face != reverse_cull_face || c->caster_mask != caster_mask || c->visible_layers != p_visible_layers || c->light_transform != p_light_transform) {
		if (c->valid) {
			Fellow::positional_shadow_cache_stats().invalidations.increment();
		}
		c->valid = false;
		c->light_changed_frame = frame;
		c->scenario = p_scenario->self;
		c->mode = p_mode;
		c->range = range;
		c->spot_angle = angle;
		c->reverse_cull_face = reverse_cull_face;
		c->caster_mask = caster_mask;
		c->visible_layers = p_visible_layers;
		c->light_transform = p_light_transform;
	}
	if (c->light_changed_frame + static_frames > frame) {
		c->rebuilding = false;
		return nullptr;
	}

	bool rebuild = false;
	if (!c->valid) {
		rebuild = true;
	} else if (p_scenario->fellow_shadow_events_dropped_seq > c->last_event_seq) {
		Fellow::positional_shadow_cache_stats().invalidations.increment();
		rebuild = true; // events it had not checked were forgotten
	} else {
		// A caster that was in the faces changed or left (its box where it was cached) within the light's range.
		const AABB light_box(p_light_transform.origin - Vector3(range, range, range), Vector3(range, range, range) * 2.0);
		const LocalVector<Scenario::FellowShadowInvalidation> &events = p_scenario->fellow_shadow_invalidations;
		for (int i = int(events.size()) - 1; i >= 0 && events[i].seq > c->last_event_seq; i--) {
			const Scenario::FellowShadowInvalidation &ev = events[i];
			if (ev.prev_change_frame + static_frames <= c->build_frame && ev.aabb.intersects(light_box)) {
				Fellow::positional_shadow_cache_stats().invalidations.increment();
				rebuild = true;
				break;
			}
		}
		if (!rebuild && c->promote && frame >= c->build_frame + static_frames) {
			Fellow::positional_shadow_cache_stats().promotions.increment();
			rebuild = true;
		}
		const float travel = Fellow::positional_shadow_cache_camera_travel();
		if (!rebuild && travel > 0.0f && p_cam_pos.distance_to(c->build_cam_pos) > travel) {
			Fellow::positional_shadow_cache_stats().camera_rebuilds.increment();
			rebuild = true;
		}
		if (Fellow::positional_shadow_cache_debug_mode() == 1) {
			rebuild = true;
		}
	}
	c->last_event_seq = p_scenario->fellow_shadow_event_seq;
	c->rebuilding = rebuild;
	if (rebuild) {
		c->valid = true;
		c->promote = false;
		c->build_frame = frame;
		c->build_cam_pos = p_cam_pos;
	}
	return c;
}

bool RendererSceneCull::_fellow_pos_shadow_in_cache(const Instance *p_instance, const FellowPosShadowCache *p_cache, uint64_t p_frame, uint32_t &r_promotable) const {
	// As the directional cache's split (a caster whose shadow depends on nothing but its transform, mesh and material
	// state, unchanged for static_frames frames); positional shadows have no visibility ranges.
	const InstanceGeometryData *geom = static_cast<const InstanceGeometryData *>(p_instance->base_data);
	if (!geom->fellow_shadow_cacheable || p_instance->dynamic_gi) {
		return false;
	}
	const uint64_t static_frames = (uint64_t)Fellow::directional_shadow_cache_static_frames();
	if (p_instance->fellow_change_frame + static_frames <= p_cache->build_frame) {
		return true;
	}
	if (p_instance->fellow_change_frame + static_frames <= p_frame) {
		r_promotable++;
	}
	return false;
}

void RendererSceneCull::_fellow_pos_shadow_collect_static(const PagedArray<Instance *> &p_all, const Instance *p_light, uint32_t p_visible_layers, const FellowPosShadowCache *p_cache, RendererSceneRender::RenderShadowData &r_data) const {
	const uint32_t caster_mask = RSG::light_storage->light_get_shadow_caster_mask(p_light->base);
	uint32_t promotable = 0;
	for (int j = 0; j < (int)p_all.size(); j++) {
		Instance *instance = p_all[j];
		// The stock caster filter (_light_instance_update_shadow).
		if (!instance->visible || instance->fellow_hlod_role == RenderingServer::FELLOW_HLOD_PROXY || !((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) || !static_cast<InstanceGeometryData *>(instance->base_data)->can_cast_shadows || !(p_visible_layers & instance->layer_mask & caster_mask)) {
			continue;
		}
		if (_fellow_pos_shadow_in_cache(instance, p_cache, 0, promotable)) {
			r_data.fellow.cache_instances.push_back(static_cast<InstanceGeometryData *>(instance->base_data)->geometry_instance);
		}
	}
}

void RendererSceneCull::_fellow_pos_shadow_cache_fill(FellowPosShadowCache *p_cache, bool p_rebuild, uint32_t p_promotable, RendererSceneRender::RenderShadowData &r_data) {
	r_data.fellow.cache_id = p_cache->cache_id;
	r_data.fellow.rebuild = p_rebuild;
	r_data.fellow.build_frame = p_cache->build_frame;
	if (p_promotable > 0) {
		p_cache->promote = true;
	}
	Fellow::PositionalShadowCacheStats &st = Fellow::positional_shadow_cache_stats();
	st.faces_cached.increment();
	if (p_rebuild) {
		st.faces_rebuilt.increment();
	}
	st.static_casters.add(r_data.fellow.cache_instances.size());
	st.dynamic_casters.add(r_data.instances.size());
}

void RendererSceneCull::_fellow_pos_shadow_cache_gc(uint64_t p_frame, bool p_free_all) {
	// A light not drawn for 600 frames gives its faces' memory back (its next draw re-makes them: stock's cost).
	if (fellow_pos_shadow_caches.is_empty()) {
		return;
	}
	LocalVector<RID> empty_atlases;
	for (KeyValue<RID, HashMap<RID, FellowPosShadowCache>> &at : fellow_pos_shadow_caches) {
		LocalVector<RID> stale;
		for (KeyValue<RID, FellowPosShadowCache> &E : at.value) {
			if (p_free_all || E.value.last_used_frame + 600 < p_frame) {
				stale.push_back(E.key);
			}
		}
		for (const RID &rid : stale) {
			scene_render->fellow_directional_shadow_cache_free(at.value[rid].cache_id);
			at.value.erase(rid);
		}
		if (at.value.is_empty()) {
			empty_atlases.push_back(at.key);
		}
	}
	for (const RID &rid : empty_atlases) {
		fellow_pos_shadow_caches.erase(rid);
	}
}

bool RendererSceneCull::_light_instance_update_shadow(Instance *p_instance, const Transform3D p_cam_transform, const Projection &p_cam_projection, bool p_cam_orthogonal, bool p_cam_vaspect, RID p_shadow_atlas, Scenario *p_scenario, float p_screen_mesh_lod_threshold, uint32_t p_visible_layers) {
	InstanceLightData *light = static_cast<InstanceLightData *>(p_instance->base_data);

	Transform3D light_transform = p_instance->transform;
	light_transform.orthonormalize(); //scale does not count on lights

	bool animated_material_found = false;

	switch (RSG::light_storage->light_get_type(p_instance->base)) {
		case RSE::LIGHT_DIRECTIONAL: {
		} break;
		case RSE::LIGHT_OMNI: {
			RSE::LightOmniShadowMode shadow_mode = RSG::light_storage->light_omni_get_shadow_mode(p_instance->base);

			if (shadow_mode == RSE::LIGHT_OMNI_SHADOW_DUAL_PARABOLOID || !RSG::light_storage->light_instances_can_render_shadow_cube()) {
				if (max_shadows_used + 2 > MAX_UPDATE_SHADOWS) {
					return true;
				}
				FellowPosShadowCache *fellow_cache = _fellow_pos_shadow_cache_prepare(p_instance, FELLOW_POS_DUAL_PARABOLOID, light_transform, p_shadow_atlas, p_scenario, p_visible_layers, p_cam_transform.origin);
				const uint64_t fellow_frame = RSG::rasterizer->get_frame_number();
				for (int i = 0; i < 2; i++) {
					//using this one ensures that raster deferred will have it
					RENDER_TIMESTAMP("Cull OmniLight3D Shadow Paraboloid, Half " + itos(i));

					real_t radius = RSG::light_storage->light_get_param(p_instance->base, RSE::LIGHT_PARAM_RANGE);

					real_t z = i == 0 ? -1 : 1;
					Vector<Plane> planes;
					planes.resize(6);
					planes.write[0] = light_transform.xform(Plane(Vector3(0, 0, z), radius));
					planes.write[1] = light_transform.xform(Plane(Vector3(1, 0, z).normalized(), radius));
					planes.write[2] = light_transform.xform(Plane(Vector3(-1, 0, z).normalized(), radius));
					planes.write[3] = light_transform.xform(Plane(Vector3(0, 1, z).normalized(), radius));
					planes.write[4] = light_transform.xform(Plane(Vector3(0, -1, z).normalized(), radius));
					planes.write[5] = light_transform.xform(Plane(Vector3(0, 0, -z), 0));

					instance_shadow_cull_result.clear();

					Vector<Vector3> points = Geometry3D::compute_convex_mesh_points(&planes[0], planes.size());

					struct CullConvex {
						PagedArray<Instance *> *result;
						_FORCE_INLINE_ bool operator()(void *p_data) {
							Instance *p_instance = (Instance *)p_data;
							result->push_back(p_instance);
							return false;
						}
					};

					CullConvex cull_convex;
					cull_convex.result = &instance_shadow_cull_result;

					p_scenario->indexers[Scenario::INDEXER_GEOMETRY].convex_query(planes.ptr(), planes.size(), points.ptr(), points.size(), cull_convex);

					RendererSceneRender::RenderShadowData &shadow_data = render_shadow_data[max_shadows_used++];

					if (fellow_cache) {
						// FellowEngine positional shadow cache (decision 0373): the cached casters, before the tight culling.
						_fellow_pos_shadow_collect_static(instance_shadow_cull_result, p_instance, p_visible_layers, fellow_cache, shadow_data);
					}
					uint32_t fellow_promotable = 0;

					if (!light->is_shadow_update_full()) {
						light_culler->cull_regular_light(instance_shadow_cull_result);
					}

					for (int j = 0; j < (int)instance_shadow_cull_result.size(); j++) {
						Instance *instance = instance_shadow_cull_result[j];
						if (!instance->visible || instance->fellow_hlod_role == RenderingServer::FELLOW_HLOD_PROXY || !((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) || !static_cast<InstanceGeometryData *>(instance->base_data)->can_cast_shadows || !(p_visible_layers & instance->layer_mask & RSG::light_storage->light_get_shadow_caster_mask(p_instance->base))) {
							continue;
						} else {
							if (static_cast<InstanceGeometryData *>(instance->base_data)->material_is_animated) {
								animated_material_found = true;
							}

							if (instance->mesh_instance.is_valid()) {
								RSG::mesh_storage->mesh_instance_check_for_update(instance->mesh_instance);
							}
						}

						if (fellow_cache && _fellow_pos_shadow_in_cache(instance, fellow_cache, fellow_frame, fellow_promotable)) {
							continue; // drawn into the faces' cache
						}
						shadow_data.instances.push_back(static_cast<InstanceGeometryData *>(instance->base_data)->geometry_instance);
					}

					RSG::mesh_storage->update_mesh_instances();

					RSG::light_storage->light_instance_set_shadow_transform(light->instance, Projection(), light_transform, radius, 0, i, 0);
					shadow_data.light = light->instance;
					shadow_data.pass = i;
					if (fellow_cache) {
						_fellow_pos_shadow_cache_fill(fellow_cache, fellow_cache->rebuilding, fellow_promotable, shadow_data);
					}
				}
			} else { //shadow cube

				if (max_shadows_used + 6 > MAX_UPDATE_SHADOWS) {
					return true;
				}
				FellowPosShadowCache *fellow_cache = _fellow_pos_shadow_cache_prepare(p_instance, FELLOW_POS_CUBE, light_transform, p_shadow_atlas, p_scenario, p_visible_layers, p_cam_transform.origin);
				const uint64_t fellow_frame = RSG::rasterizer->get_frame_number();

				real_t radius = RSG::light_storage->light_get_param(p_instance->base, RSE::LIGHT_PARAM_RANGE);
				real_t z_near = MIN(0.025f, radius);
				Projection cm;
				cm.set_perspective(90, 1, z_near, radius);

				for (int i = 0; i < 6; i++) {
					RENDER_TIMESTAMP("Cull OmniLight3D Shadow Cube, Side " + itos(i));
					//using this one ensures that raster deferred will have it

					static const Vector3 view_normals[6] = {
						Vector3(+1, 0, 0),
						Vector3(-1, 0, 0),
						Vector3(0, -1, 0),
						Vector3(0, +1, 0),
						Vector3(0, 0, +1),
						Vector3(0, 0, -1)
					};
					static const Vector3 view_up[6] = {
						Vector3(0, -1, 0),
						Vector3(0, -1, 0),
						Vector3(0, 0, -1),
						Vector3(0, 0, +1),
						Vector3(0, -1, 0),
						Vector3(0, -1, 0)
					};

					Transform3D xform = light_transform * Transform3D().looking_at(view_normals[i], view_up[i]);

					Vector<Plane> planes = cm.get_projection_planes(xform);

					instance_shadow_cull_result.clear();

					Vector<Vector3> points = Geometry3D::compute_convex_mesh_points(&planes[0], planes.size());

					struct CullConvex {
						PagedArray<Instance *> *result;
						_FORCE_INLINE_ bool operator()(void *p_data) {
							Instance *p_instance = (Instance *)p_data;
							result->push_back(p_instance);
							return false;
						}
					};

					CullConvex cull_convex;
					cull_convex.result = &instance_shadow_cull_result;

					p_scenario->indexers[Scenario::INDEXER_GEOMETRY].convex_query(planes.ptr(), planes.size(), points.ptr(), points.size(), cull_convex);

					RendererSceneRender::RenderShadowData &shadow_data = render_shadow_data[max_shadows_used++];

					if (fellow_cache) {
						// FellowEngine positional shadow cache (decision 0373): the cached casters, before the tight culling.
						_fellow_pos_shadow_collect_static(instance_shadow_cull_result, p_instance, p_visible_layers, fellow_cache, shadow_data);
					}
					uint32_t fellow_promotable = 0;

					if (!light->is_shadow_update_full()) {
						light_culler->cull_regular_light(instance_shadow_cull_result);
					}

					for (int j = 0; j < (int)instance_shadow_cull_result.size(); j++) {
						Instance *instance = instance_shadow_cull_result[j];
						if (!instance->visible || instance->fellow_hlod_role == RenderingServer::FELLOW_HLOD_PROXY || !((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) || !static_cast<InstanceGeometryData *>(instance->base_data)->can_cast_shadows || !(p_visible_layers & instance->layer_mask & RSG::light_storage->light_get_shadow_caster_mask(p_instance->base))) {
							continue;
						} else {
							if (static_cast<InstanceGeometryData *>(instance->base_data)->material_is_animated) {
								animated_material_found = true;
							}
							if (instance->mesh_instance.is_valid()) {
								RSG::mesh_storage->mesh_instance_check_for_update(instance->mesh_instance);
							}
						}

						if (fellow_cache && _fellow_pos_shadow_in_cache(instance, fellow_cache, fellow_frame, fellow_promotable)) {
							continue; // drawn into the faces' cache
						}
						shadow_data.instances.push_back(static_cast<InstanceGeometryData *>(instance->base_data)->geometry_instance);
					}

					RSG::mesh_storage->update_mesh_instances();
					RSG::light_storage->light_instance_set_shadow_transform(light->instance, cm, xform, radius, 0, i, 0);

					shadow_data.light = light->instance;
					shadow_data.pass = i;
					if (fellow_cache) {
						_fellow_pos_shadow_cache_fill(fellow_cache, fellow_cache->rebuilding, fellow_promotable, shadow_data);
					}
				}

				//restore the regular DP matrix
				//RSG::light_storage->light_instance_set_shadow_transform(light->instance, Projection(), light_transform, radius, 0, 0, 0);
			}

		} break;
		case RSE::LIGHT_SPOT: {
			RENDER_TIMESTAMP("Cull SpotLight3D Shadow");

			if (max_shadows_used + 1 > MAX_UPDATE_SHADOWS) {
				return true;
			}
			FellowPosShadowCache *fellow_cache = _fellow_pos_shadow_cache_prepare(p_instance, FELLOW_POS_SPOT, light_transform, p_shadow_atlas, p_scenario, p_visible_layers, p_cam_transform.origin);
			const uint64_t fellow_frame = RSG::rasterizer->get_frame_number();

			real_t radius = RSG::light_storage->light_get_param(p_instance->base, RSE::LIGHT_PARAM_RANGE);
			real_t angle = RSG::light_storage->light_get_param(p_instance->base, RSE::LIGHT_PARAM_SPOT_ANGLE);
			real_t z_near = MIN(0.025f, radius);

			Projection cm;
			cm.set_perspective(angle * 2.0, 1.0, z_near, radius);

			Vector<Plane> planes = cm.get_projection_planes(light_transform);

			instance_shadow_cull_result.clear();

			Vector<Vector3> points = Geometry3D::compute_convex_mesh_points(&planes[0], planes.size());

			struct CullConvex {
				PagedArray<Instance *> *result;
				_FORCE_INLINE_ bool operator()(void *p_data) {
					Instance *p_instance = (Instance *)p_data;
					result->push_back(p_instance);
					return false;
				}
			};

			CullConvex cull_convex;
			cull_convex.result = &instance_shadow_cull_result;

			p_scenario->indexers[Scenario::INDEXER_GEOMETRY].convex_query(planes.ptr(), planes.size(), points.ptr(), points.size(), cull_convex);

			RendererSceneRender::RenderShadowData &shadow_data = render_shadow_data[max_shadows_used++];

			if (fellow_cache) {
				// FellowEngine positional shadow cache (decision 0373): the cached casters, before the tight culling.
				_fellow_pos_shadow_collect_static(instance_shadow_cull_result, p_instance, p_visible_layers, fellow_cache, shadow_data);
			}
			uint32_t fellow_promotable = 0;

			if (!light->is_shadow_update_full()) {
				light_culler->cull_regular_light(instance_shadow_cull_result);
			}

			for (int j = 0; j < (int)instance_shadow_cull_result.size(); j++) {
				Instance *instance = instance_shadow_cull_result[j];
				if (!instance->visible || instance->fellow_hlod_role == RenderingServer::FELLOW_HLOD_PROXY || !((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) || !static_cast<InstanceGeometryData *>(instance->base_data)->can_cast_shadows || !(p_visible_layers & instance->layer_mask & RSG::light_storage->light_get_shadow_caster_mask(p_instance->base))) {
					continue;
				} else {
					if (static_cast<InstanceGeometryData *>(instance->base_data)->material_is_animated) {
						animated_material_found = true;
					}

					if (instance->mesh_instance.is_valid()) {
						RSG::mesh_storage->mesh_instance_check_for_update(instance->mesh_instance);
					}
				}
				if (fellow_cache && _fellow_pos_shadow_in_cache(instance, fellow_cache, fellow_frame, fellow_promotable)) {
					continue; // drawn into the faces' cache
				}
				shadow_data.instances.push_back(static_cast<InstanceGeometryData *>(instance->base_data)->geometry_instance);
			}

			RSG::mesh_storage->update_mesh_instances();

			RSG::light_storage->light_instance_set_shadow_transform(light->instance, cm, light_transform, radius, 0, 0, 0);
			shadow_data.light = light->instance;
			shadow_data.pass = 0;
			if (fellow_cache) {
				_fellow_pos_shadow_cache_fill(fellow_cache, fellow_cache->rebuilding, fellow_promotable, shadow_data);
			}

		} break;
		case RSE::LIGHT_AREA: {
			if (max_shadows_used + 1 > MAX_UPDATE_SHADOWS) {
				return true;
			}
			RENDER_TIMESTAMP("Cull AreaLight3D Shadow Paraboloid");

			real_t radius = RSG::light_storage->light_get_param(p_instance->base, RSE::LIGHT_PARAM_RANGE);
			Vector2 half_size = RSG::light_storage->light_area_get_size(p_instance->base) / 2.0;

			real_t z = -1;
			Vector<Plane> planes;
			planes.resize(6);
			planes.write[0] = light_transform.xform(Plane(Vector3(0, 0, z), radius));
			planes.write[1] = light_transform.xform(Plane(Vector3(1, 0, 0).normalized(), radius + half_size.x));
			planes.write[2] = light_transform.xform(Plane(Vector3(-1, 0, 0).normalized(), radius + half_size.x));
			planes.write[3] = light_transform.xform(Plane(Vector3(0, 1, 0).normalized(), radius + half_size.y));
			planes.write[4] = light_transform.xform(Plane(Vector3(0, -1, 0).normalized(), radius + half_size.y));
			planes.write[5] = light_transform.xform(Plane(Vector3(0, 0, -z), 0));

			instance_shadow_cull_result.clear();

			Vector<Vector3> points = Geometry3D::compute_convex_mesh_points(&planes[0], planes.size());

			struct CullConvex {
				PagedArray<Instance *> *result;
				_FORCE_INLINE_ bool operator()(void *p_data) {
					Instance *p_instance = (Instance *)p_data;
					result->push_back(p_instance);
					return false;
				}
			};

			CullConvex cull_convex;
			cull_convex.result = &instance_shadow_cull_result;

			p_scenario->indexers[Scenario::INDEXER_GEOMETRY].convex_query(planes.ptr(), planes.size(), points.ptr(), points.size(), cull_convex);

			RendererSceneRender::RenderShadowData &shadow_data = render_shadow_data[max_shadows_used++];

			if (!light->is_shadow_update_full()) {
				light_culler->cull_regular_light(instance_shadow_cull_result);
			}

			for (int j = 0; j < (int)instance_shadow_cull_result.size(); j++) {
				Instance *instance = instance_shadow_cull_result[j];
				if (!instance->visible || instance->fellow_hlod_role == RenderingServer::FELLOW_HLOD_PROXY || !((1 << instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) || !static_cast<InstanceGeometryData *>(instance->base_data)->can_cast_shadows || !(p_visible_layers & instance->layer_mask & RSG::light_storage->light_get_shadow_caster_mask(p_instance->base))) {
					continue;
				} else {
					if (static_cast<InstanceGeometryData *>(instance->base_data)->material_is_animated) {
						animated_material_found = true;
					}

					if (instance->mesh_instance.is_valid()) {
						RSG::mesh_storage->mesh_instance_check_for_update(instance->mesh_instance);
					}
				}

				shadow_data.instances.push_back(static_cast<InstanceGeometryData *>(instance->base_data)->geometry_instance);
			}

			RSG::mesh_storage->update_mesh_instances();

			RSG::light_storage->light_instance_set_shadow_transform(light->instance, Projection(), light_transform, radius, 0, 0, 0);
			shadow_data.light = light->instance;
			shadow_data.pass = 0;
		}
	}

	return animated_material_found;
}

void RendererSceneCull::render_camera(const Ref<RenderSceneBuffers> &p_render_buffers, RID p_camera, RID p_scenario, RID p_viewport, Size2 p_viewport_size, uint32_t p_jitter_phase_count, float p_screen_mesh_lod_threshold, RID p_shadow_atlas, Ref<XRInterface> &p_xr_interface, float p_window_output_max_value, RenderingServerTypes::RenderInfo *r_render_info) {
#ifndef _3D_DISABLED

	Camera *camera = camera_owner.get_or_null(p_camera);
	ERR_FAIL_NULL(camera);

	Vector2 jitter;
	float taa_frame_count = 0.0f;
	if (p_jitter_phase_count > 0) {
		uint32_t current_jitter_count = camera_jitter_array.size();
		if (p_jitter_phase_count != current_jitter_count) {
			// Resize the jitter array and fill it with the pre-computed Halton sequence.
			camera_jitter_array.resize(p_jitter_phase_count);

			for (uint32_t i = current_jitter_count; i < p_jitter_phase_count; i++) {
				camera_jitter_array[i].x = get_halton_value(i, 2);
				camera_jitter_array[i].y = get_halton_value(i, 3);
			}
		}

		jitter = camera_jitter_array[RSG::rasterizer->get_frame_number() % p_jitter_phase_count] / p_viewport_size;
		taa_frame_count = float(RSG::rasterizer->get_frame_number() % p_jitter_phase_count);
	}

	RendererSceneRender::CameraData camera_data;

	// Setup Camera(s)
	if (p_xr_interface.is_null()) {
		// Normal camera
		Transform3D transform = camera->transform;
		Projection projection;
		bool vaspect = camera->vaspect;
		bool is_orthogonal = false;

		switch (camera->type) {
			case Camera::ORTHOGONAL: {
				projection.set_orthogonal(
						camera->size,
						p_viewport_size.width / (float)p_viewport_size.height,
						camera->znear,
						camera->zfar,
						camera->vaspect);
				is_orthogonal = true;
			} break;
			case Camera::PERSPECTIVE: {
				projection.set_perspective(
						camera->fov,
						p_viewport_size.width / (float)p_viewport_size.height,
						camera->znear,
						camera->zfar,
						camera->vaspect);

			} break;
			case Camera::FRUSTUM: {
				projection.set_frustum(
						camera->size,
						p_viewport_size.width / (float)p_viewport_size.height,
						camera->offset,
						camera->znear,
						camera->zfar,
						camera->vaspect);
			} break;
		}

		camera_data.set_camera(transform, projection, is_orthogonal, vaspect, jitter, taa_frame_count, camera->visible_layers);
#ifndef XR_DISABLED
	} else {
		XRServer *xr_server = XRServer::get_singleton();

		// Setup our camera for our XR interface.
		// We can support multiple views here each with their own camera
		Transform3D transforms[RendererSceneRender::MAX_RENDER_VIEWS];
		Projection projections[RendererSceneRender::MAX_RENDER_VIEWS];

		uint32_t view_count = p_xr_interface->get_view_count();
		ERR_FAIL_COND_MSG(view_count == 0 || view_count > RendererSceneRender::MAX_RENDER_VIEWS, "Requested view count is not supported");

		float aspect = p_viewport_size.width / (float)p_viewport_size.height;

		Transform3D world_origin = xr_server->get_world_origin();

		// We ignore our camera position, it will have been positioned with a slightly old tracking position.
		// Instead we take our origin point and have our XR interface add fresh tracking data! Whoohoo!
		for (uint32_t v = 0; v < view_count; v++) {
			transforms[v] = p_xr_interface->get_transform_for_view(v, world_origin);
			projections[v] = p_xr_interface->get_projection_for_view(v, aspect, camera->znear, camera->zfar);
		}

		// If requested, we move the views to be rendered as if the HMD is at the XROrigin.
		if (unlikely(xr_server->is_camera_locked_to_origin())) {
			Transform3D camera_reset = p_xr_interface->get_camera_transform().affine_inverse() * xr_server->get_reference_frame().affine_inverse();
			for (uint32_t v = 0; v < view_count; v++) {
				transforms[v] *= camera_reset;
			}
		}

		if (view_count == 1) {
			camera_data.set_camera(transforms[0], projections[0], false, camera->vaspect, jitter, p_jitter_phase_count, camera->visible_layers);
		} else if (view_count == 2) {
			camera_data.set_multiview_camera(view_count, transforms, projections, false, camera->vaspect, camera->visible_layers);
		} else {
			// this won't be called (see fail check above) but keeping this comment to indicate we may support more then 2 views in the future...
		}
#endif // XR_DISABLED
	}

	RID environment = _render_get_environment(p_camera, p_scenario);
	RID compositor = _render_get_compositor(p_camera, p_scenario);

	if (FellowTextureStreaming::get_singleton()->has_textures()) {
		// Texture streaming (milestone 45): the camera's position, view direction and pixels per world unit at 1 m of
		// view depth (half the render height times the projection's vertical scale).
		FellowTextureStreaming::Camera sc;
		sc.scenario = p_scenario;
		sc.position = camera_data.main_transform.origin;
		sc.forward = -camera_data.main_transform.basis.get_column(2).normalized();
		sc.pixels_per_unit = 0.5f * float(p_viewport_size.height) * float(camera_data.main_projection.columns[1][1]);
		sc.orthogonal = camera_data.is_orthogonal;
		sc.z_near = camera->znear;
		sc.mip_bias = p_render_buffers.is_valid() ? p_render_buffers->fellow_get_texture_mipmap_bias() : 0.0f;
		FellowTextureStreaming::get_singleton()->add_camera(sc);
	}

	RENDER_TIMESTAMP("Update Occlusion Buffer")
	// For now just cull on the first camera
	RendererSceneOcclusionCull::get_singleton()->buffer_update(p_viewport, camera_data.main_transform, camera_data.main_projection, camera_data.is_orthogonal);

	_render_scene(&camera_data, p_render_buffers, environment, camera->attributes, compositor, camera->visible_layers, p_scenario, p_viewport, p_shadow_atlas, RID(), -1, p_screen_mesh_lod_threshold, p_window_output_max_value, true, r_render_info);
#endif
}

void RendererSceneCull::_visibility_cull_threaded(uint32_t p_thread, VisibilityCullData *cull_data) {
	uint32_t total_threads = WorkerThreadPool::get_singleton()->get_thread_count();
	uint32_t bin_from = p_thread * cull_data->cull_count / total_threads;
	uint32_t bin_to = (p_thread + 1 == total_threads) ? cull_data->cull_count : ((p_thread + 1) * cull_data->cull_count / total_threads);

	_visibility_cull(*cull_data, cull_data->cull_offset + bin_from, cull_data->cull_offset + bin_to);
}

void RendererSceneCull::_visibility_cull(const VisibilityCullData &cull_data, uint64_t p_from, uint64_t p_to) {
	Scenario *scenario = cull_data.scenario;
	for (unsigned int i = p_from; i < p_to; i++) {
		InstanceVisibilityData &vd = scenario->instance_visibility[i];
		InstanceData &idata = scenario->instance_data[vd.array_index];

		if (idata.parent_array_index >= 0) {
			uint32_t parent_flags = scenario->instance_data[idata.parent_array_index].flags;

			if ((parent_flags & InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN) || !(parent_flags & (InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN_CLOSE_RANGE | InstanceData::FLAG_VISIBILITY_DEPENDENCY_FADE_CHILDREN))) {
				idata.flags |= InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN;
				idata.flags &= ~InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN_CLOSE_RANGE;
				idata.flags &= ~InstanceData::FLAG_VISIBILITY_DEPENDENCY_FADE_CHILDREN;
				continue;
			}
		}

		int range_check = _visibility_range_check<true>(vd, cull_data.camera_position, cull_data.viewport_mask);

		if (range_check == -1) {
			idata.flags |= InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN;
			idata.flags &= ~InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN_CLOSE_RANGE;
			idata.flags &= ~InstanceData::FLAG_VISIBILITY_DEPENDENCY_FADE_CHILDREN;
		} else if (range_check == 1) {
			idata.flags &= ~InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN;
			idata.flags |= InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN_CLOSE_RANGE;
			idata.flags &= ~InstanceData::FLAG_VISIBILITY_DEPENDENCY_FADE_CHILDREN;
		} else {
			idata.flags &= ~InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN;
			idata.flags &= ~InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN_CLOSE_RANGE;
			if (range_check == 2) {
				idata.flags |= InstanceData::FLAG_VISIBILITY_DEPENDENCY_FADE_CHILDREN;
			} else {
				idata.flags &= ~InstanceData::FLAG_VISIBILITY_DEPENDENCY_FADE_CHILDREN;
			}
		}
	}
}

template <bool p_fade_check>
int RendererSceneCull::_visibility_range_check(InstanceVisibilityData &r_vis_data, const Vector3 &p_camera_pos, uint64_t p_viewport_mask) {
	float dist = p_camera_pos.distance_to(r_vis_data.position);
	const RSE::VisibilityRangeFadeMode &fade_mode = r_vis_data.fade_mode;

	float begin_offset = -r_vis_data.range_begin_margin;
	float end_offset = r_vis_data.range_end_margin;

	if (fade_mode == RSE::VISIBILITY_RANGE_FADE_DISABLED && !(p_viewport_mask & r_vis_data.viewport_state)) {
		begin_offset = -begin_offset;
		end_offset = -end_offset;
	}

	if (r_vis_data.range_end > 0.0f && dist > r_vis_data.range_end + end_offset) {
		r_vis_data.viewport_state &= ~p_viewport_mask;
		return -1;
	} else if (r_vis_data.range_begin > 0.0f && dist < r_vis_data.range_begin + begin_offset) {
		r_vis_data.viewport_state &= ~p_viewport_mask;
		return 1;
	} else {
		r_vis_data.viewport_state |= p_viewport_mask;
		if (p_fade_check) {
			if (fade_mode != RSE::VISIBILITY_RANGE_FADE_DISABLED) {
				r_vis_data.children_fade_alpha = 1.0f;
				if (r_vis_data.range_end > 0.0f && dist > r_vis_data.range_end - end_offset) {
					if (fade_mode == RSE::VISIBILITY_RANGE_FADE_DEPENDENCIES) {
						r_vis_data.children_fade_alpha = MIN(1.0f, (dist - (r_vis_data.range_end - end_offset)) / (2.0f * r_vis_data.range_end_margin));
					}
					return 2;
				} else if (r_vis_data.range_begin > 0.0f && dist < r_vis_data.range_begin - begin_offset) {
					if (fade_mode == RSE::VISIBILITY_RANGE_FADE_DEPENDENCIES) {
						r_vis_data.children_fade_alpha = MIN(1.0f, 1.0 - (dist - (r_vis_data.range_begin + begin_offset)) / (2.0f * r_vis_data.range_begin_margin));
					}
					return 2;
				}
			}
		}
		return 0;
	}
}

bool RendererSceneCull::_visibility_parent_check(const CullData &p_cull_data, const InstanceData &p_instance_data) {
	if (p_instance_data.parent_array_index == -1) {
		return true;
	}
	const uint32_t &parent_flags = p_cull_data.scenario->instance_data[p_instance_data.parent_array_index].flags;
	return ((parent_flags & InstanceData::FLAG_VISIBILITY_DEPENDENCY_NEEDS_CHECK) == InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN_CLOSE_RANGE) || (parent_flags & InstanceData::FLAG_VISIBILITY_DEPENDENCY_FADE_CHILDREN);
}

void RendererSceneCull::_fellow_scene_cull_merge(void *p_self, uint32_t p_kind) {
	RendererSceneCull *self = static_cast<RendererSceneCull *>(p_self);
	if (self->fellow_cull_range_count > 0) {
		self->scene_cull_result.fellow_merge_kind(p_kind, self->fellow_cull_ranges.ptr(), self->fellow_cull_range_count);
	} else {
		self->scene_cull_result.fellow_merge_kind(p_kind, self->scene_cull_result_threads.ptr(), self->scene_cull_result_threads.size());
	}
}

void RendererSceneCull::_fellow_scene_cull_range(void *p_self, uint32_t p_range) {
	RendererSceneCull *self = static_cast<RendererSceneCull *>(p_self);
	if (self->fellow_cull_range_count > 0) {
		// Stock's bounds with more ranges: consecutive, in order, covering every instance once.
		CullData *cull_data = self->fellow_cull_data;
		const uint64_t cull_total = cull_data->scenario->instance_data.size();
		const uint64_t ranges = self->fellow_cull_range_count;
		const uint64_t cull_from = p_range * cull_total / ranges;
		const uint64_t cull_to = (p_range + 1 == ranges) ? cull_total : ((p_range + 1) * cull_total / ranges);
		self->_scene_cull(*cull_data, self->fellow_cull_ranges[p_range], cull_from, cull_to);
		return;
	}
	self->_scene_cull_threaded(p_range, self->fellow_cull_data);
}

void RendererSceneCull::_scene_cull_threaded(uint32_t p_thread, CullData *cull_data) {
	uint32_t cull_total = cull_data->scenario->instance_data.size();
	uint32_t total_threads = WorkerThreadPool::get_singleton()->get_thread_count();
	uint32_t cull_from = p_thread * cull_total / total_threads;
	uint32_t cull_to = (p_thread + 1 == total_threads) ? cull_total : ((p_thread + 1) * cull_total / total_threads);

	_scene_cull(*cull_data, scene_cull_result_threads[p_thread], cull_from, cull_to);
}

void RendererSceneCull::_scene_cull(CullData &cull_data, InstanceCullResult &cull_result, uint64_t p_from, uint64_t p_to) {
	uint64_t frame_number = RSG::rasterizer->get_frame_number();
	float lightmap_probe_update_speed = RSG::light_storage->lightmap_get_probe_capture_update_speed() * RSG::rasterizer->get_frame_delta_time();

	uint32_t sdfgi_last_light_index = 0xFFFFFFFF;
	uint32_t sdfgi_last_light_cascade = 0xFFFFFFFF;

	RID instance_pair_buffer[MAX_INSTANCE_PAIRS];

	// Minimize allocations when picking the most relevant lights per mesh.
	// We need to track the score and current index of the best N lights.
	thread_local LocalVector<Pair<float, uint32_t>> omni_score_idx, spot_score_idx, area_score_idx;
	omni_score_idx.clear();
	spot_score_idx.clear();
	area_score_idx.clear();
	uint32_t max_lights_per_mesh = scene_render->get_max_lights_per_mesh();
	uint32_t max_lights_total = scene_render->get_max_lights_total();

	Transform3D inv_cam_transform = cull_data.cam_transform.inverse();
	float z_near = cull_data.camera_matrix->get_z_near();
	const uint64_t fellow_static_frames = (uint64_t)Fellow::directional_shadow_cache_static_frames();
	const int fellow_wind_from = Fellow::shadow_wind_cached_from_cascade(); // decision 0125
	bool is_orthogonal = cull_data.camera_matrix->is_orthogonal();

	// FellowEngine contribution culling (decision 0121): a mesh or MultiMesh node whose bounding sphere (half its box's
	// diagonal) covers too little of the camera's view is not drawn by it; nodes that ignore occlusion culling are kept.
	const bool fellow_contribution = cull_data.fellow_contribution_a > 0.0 || cull_data.fellow_contribution_b > 0.0;
	const Vector3 fellow_cam_origin = cull_data.cam_transform.origin;
	uint64_t fellow_contribution_count = 0;
	uint64_t fellow_caster_count = 0;
	uint64_t fellow_range_skips = 0; // milestone 147: instances × cascades beyond their instance range
	const bool fellow_range_cascades = Fellow::shadows_enabled() && GLOBAL_GET_CACHED(bool, "rendering/fellow/shadows/instance_range_cascades");
	auto fellow_contribution_culled = [&](const InstanceData &p_idata, const InstanceBounds &p_bounds) -> bool {
		const uint32_t base_type = p_idata.flags & InstanceData::FLAG_BASE_TYPE_MASK;
		if ((base_type != RSE::INSTANCE_MESH && base_type != RSE::INSTANCE_MULTIMESH) || (p_idata.flags & (InstanceData::FLAG_IGNORE_OCCLUSION_CULLING | InstanceData::FLAG_IGNORE_ALL_CULLING))) {
			return false;
		}
		const real_t *b = p_bounds.bounds;
		const Vector3 size(b[3] - b[0], b[4] - b[1], b[5] - b[2]);
		const Vector3 center((b[0] + b[3]) * 0.5, (b[1] + b[4]) * 0.5, (b[2] + b[5]) * 0.5);
		const real_t z = cull_data.fellow_contribution_forward.dot(center - fellow_cam_origin);
		if (size.length_squared() * 0.25 < cull_data.fellow_contribution_a * z * z + cull_data.fellow_contribution_b) {
			fellow_contribution_count++;
			return true;
		}
		return false;
	};
	// Directional shadow casters (decision 0121): not drawn into a cascade when their box's diagonal spans fewer than
	// fellow_caster_texels of its texels.
	const real_t fellow_caster_texels = cull_data.fellow_caster_texels;

	for (uint64_t i = p_from; i < p_to; i++) {
		bool mesh_visible = false;

		InstanceData &idata = cull_data.scenario->instance_data[i];
		uint32_t visibility_flags = idata.flags & (InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN_CLOSE_RANGE | InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN | InstanceData::FLAG_VISIBILITY_DEPENDENCY_FADE_CHILDREN);
		int32_t visibility_check = -1;

#define HIDDEN_BY_VISIBILITY_CHECKS (visibility_flags == InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN_CLOSE_RANGE || visibility_flags == InstanceData::FLAG_VISIBILITY_DEPENDENCY_HIDDEN)
#define LAYER_CHECK (cull_data.visible_layers & idata.layer_mask)
#define IN_FRUSTUM(f) (cull_data.scenario->instance_aabbs[i].in_frustum(f))
#define VIS_RANGE_CHECK ((idata.visibility_index == -1) || _visibility_range_check<false>(cull_data.scenario->instance_visibility[idata.visibility_index], cull_data.cam_transform.origin, cull_data.visibility_viewport_mask) == 0)
#define VIS_PARENT_CHECK (_visibility_parent_check(cull_data, idata))
#define VIS_CHECK (visibility_check < 0 ? (visibility_check = (visibility_flags != InstanceData::FLAG_VISIBILITY_DEPENDENCY_NEEDS_CHECK || (VIS_RANGE_CHECK && VIS_PARENT_CHECK))) : visibility_check)
#define OCCLUSION_CULLED (cull_data.occlusion_buffer != nullptr && (cull_data.scenario->instance_data[i].flags & InstanceData::FLAG_IGNORE_OCCLUSION_CULLING) == 0 && cull_data.occlusion_buffer->is_occluded(cull_data.scenario->instance_aabbs[i].bounds, cull_data.cam_transform.origin, inv_cam_transform, *cull_data.camera_matrix, z_near, is_orthogonal, cull_data.scenario->instance_data[i].occlusion_timeout))
#define FELLOW_CONTRIBUTION_CULLED (fellow_contribution && fellow_contribution_culled(idata, cull_data.scenario->instance_aabbs[i]))

		// FellowEngine automatic HLOD (decision 0122): a proxy or member hidden from the camera by its range may still cast
		// shadows (its cascades are decided below).
		if (!HIDDEN_BY_VISIBILITY_CHECKS || (idata.flags & (InstanceData::FLAG_FELLOW_HLOD_PROXY | InstanceData::FLAG_FELLOW_HLOD_MEMBER))) {
			if (!HIDDEN_BY_VISIBILITY_CHECKS && ((LAYER_CHECK && IN_FRUSTUM(cull_data.cull->frustum) && VIS_CHECK && !FELLOW_CONTRIBUTION_CULLED && !OCCLUSION_CULLED) || (cull_data.scenario->instance_data[i].flags & InstanceData::FLAG_IGNORE_ALL_CULLING))) {
				uint32_t base_type = idata.flags & InstanceData::FLAG_BASE_TYPE_MASK;
				if (base_type == RSE::INSTANCE_LIGHT) {
					cull_result.lights.push_back(idata.instance);
					cull_result.light_instances.push_back(RID::from_uint64(idata.instance_data_rid));
					if (cull_data.shadow_atlas.is_valid() && RSG::light_storage->light_has_shadow(idata.base_rid)) {
						RSG::light_storage->light_instance_mark_visible(RID::from_uint64(idata.instance_data_rid)); //mark it visible for shadow allocation later
					}

				} else if (base_type == RSE::INSTANCE_REFLECTION_PROBE) {
					if (cull_data.render_reflection_probe != idata.instance) {
						//avoid entering The Matrix

						if ((idata.flags & InstanceData::FLAG_REFLECTION_PROBE_DIRTY) || RSG::light_storage->reflection_probe_instance_needs_redraw(RID::from_uint64(idata.instance_data_rid))) {
							InstanceReflectionProbeData *reflection_probe = static_cast<InstanceReflectionProbeData *>(idata.instance->base_data);
							cull_data.cull->lock.lock();
							if (!reflection_probe->update_list.in_list()) {
								reflection_probe->render_step = 0;
								reflection_probe_render_list.add_last(&reflection_probe->update_list);
							}
							cull_data.cull->lock.unlock();

							idata.flags &= ~InstanceData::FLAG_REFLECTION_PROBE_DIRTY;
						}

						if (RSG::light_storage->reflection_probe_instance_has_reflection(RID::from_uint64(idata.instance_data_rid))) {
							cull_result.reflections.push_back(RID::from_uint64(idata.instance_data_rid));
						}
					}
				} else if (base_type == RSE::INSTANCE_DECAL) {
					cull_result.decals.push_back(RID::from_uint64(idata.instance_data_rid));

				} else if (base_type == RSE::INSTANCE_VOXEL_GI) {
					InstanceVoxelGIData *voxel_gi = static_cast<InstanceVoxelGIData *>(idata.instance->base_data);
					cull_data.cull->lock.lock();
					if (!voxel_gi->update_element.in_list()) {
						voxel_gi_update_list.add(&voxel_gi->update_element);
					}
					cull_data.cull->lock.unlock();
					cull_result.voxel_gi_instances.push_back(RID::from_uint64(idata.instance_data_rid));

				} else if (base_type == RSE::INSTANCE_LIGHTMAP) {
					cull_result.lightmaps.push_back(RID::from_uint64(idata.instance_data_rid));
				} else if (base_type == RSE::INSTANCE_FOG_VOLUME) {
					cull_result.fog_volumes.push_back(RID::from_uint64(idata.instance_data_rid));
				} else if (base_type == RSE::INSTANCE_VISIBLITY_NOTIFIER) {
					InstanceVisibilityNotifierData *vnd = idata.visibility_notifier;
					if (!vnd->list_element.in_list()) {
						visible_notifier_list_lock.lock();
						visible_notifier_list.add(&vnd->list_element);
						visible_notifier_list_lock.unlock();
						vnd->just_visible = true;
					}
					vnd->visible_in_frame = RSG::rasterizer->get_frame_number();
				} else if (((1 << base_type) & RSE::INSTANCE_GEOMETRY_MASK) && !(idata.flags & InstanceData::FLAG_CAST_SHADOWS_ONLY)) {
					bool keep = true;

					if (idata.flags & InstanceData::FLAG_REDRAW_IF_VISIBLE) {
						RenderingServerDefault::redraw_request();
					}

					if (base_type == RSE::INSTANCE_MESH) {
						mesh_visible = true;
					} else if (base_type == RSE::INSTANCE_PARTICLES) {
						//particles visible? process them
						if (RSG::particles_storage->particles_is_inactive(idata.base_rid)) {
							//but if nothing is going on, don't do it.
							keep = false;
						} else {
							cull_data.cull->lock.lock();
							RSG::particles_storage->particles_request_process(idata.base_rid);
							cull_data.cull->lock.unlock();

							RS::get_singleton()->call_on_render_thread(callable_mp_static(&RendererSceneCull::_scene_particles_set_view_axis).bind(idata.base_rid, -cull_data.cam_transform.basis.get_column(2).normalized(), cull_data.cam_transform.basis.get_column(1).normalized()));
							//particles visible? request redraw
							RenderingServerDefault::redraw_request();
						}
					}

					if (idata.parent_array_index != -1) {
						float fade = 1.0f;
						const uint32_t &parent_flags = cull_data.scenario->instance_data[idata.parent_array_index].flags;
						if (parent_flags & InstanceData::FLAG_VISIBILITY_DEPENDENCY_FADE_CHILDREN) {
							const int32_t &parent_idx = cull_data.scenario->instance_data[idata.parent_array_index].visibility_index;
							fade = cull_data.scenario->instance_visibility[parent_idx].children_fade_alpha;
						}
						idata.instance_geometry->set_parent_fade_alpha(fade);
					}

					if (geometry_instance_pair_mask & (1 << RSE::INSTANCE_LIGHT) && (idata.flags & InstanceData::FLAG_GEOM_LIGHTING_DIRTY)) {
						InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(idata.instance->base_data);
						ERR_FAIL_NULL(geom->geometry_instance);
						// Clear any existing light instances for this mesh and find the max count per-mesh, and total (per-scene).
						geom->geometry_instance->clear_light_instances();
						if ((max_lights_per_mesh > 0) && (max_lights_total > 0)) {
							// For the top N lights, track the score and the index into the internal light storage array.
							uint32_t total_omni_count = 0, total_spot_count = 0, total_area_count = 0;
							bool omni_needs_heap = true, spot_needs_heap = true, area_needs_heap = true;
							uint32_t omni_count = 0, spot_count = 0, area_count = 0;
							omni_score_idx.clear();
							spot_score_idx.clear();
							area_score_idx.clear();
							SortArray<Pair<float, uint32_t>> heapify; // SortArray has heap functions, but no local storage.
							// Iterate over the lights (possibly > max_renderable_lights), keeping the closest to the mesh center.
							Vector3 mesh_center = idata.instance->transformed_aabb.get_center();
							for (const Instance *E : geom->lights) {
								RSE::LightType light_type = RSG::light_storage->light_get_type(E->base);
								if (((RSE::LIGHT_OMNI == light_type) && (total_omni_count++ < max_lights_total)) ||
										((RSE::LIGHT_SPOT == light_type) && (total_spot_count++ < max_lights_total)) ||
										((RSE::LIGHT_AREA == light_type) && (total_area_count++ < max_lights_total))) {
									// Perform culling.
									if (!(RSG::light_storage->light_get_cull_mask(E->base) & idata.layer_mask)) {
										continue;
									}
									if ((RSG::light_storage->light_get_bake_mode(E->base) == RSE::LIGHT_BAKE_STATIC) && idata.instance->lightmap) {
										continue;
									}

									InstanceLightData *light = static_cast<InstanceLightData *>(E->base_data);
									// Large scores are worse, so linear with distance, inverse with energy and range.
									Vector3 light_center = E->transformed_aabb.get_center();
									float light_range_energy =
											RSG::light_storage->light_get_param(E->base, RSE::LightParam::LIGHT_PARAM_RANGE) *
											RSG::light_storage->light_get_param(E->base, RSE::LightParam::LIGHT_PARAM_ENERGY);
									float light_inst_score = mesh_center.distance_to(light_center) / MAX(0.01f, light_range_energy);
									// Of the N lights (on a per-light-type basis, Omni or Spot) keep only the M "best" lights.
									// If N <= M, we can simply store the lights, but once we exceed M, we need check each new
									// light and see if it's score is better than the worst light stored to date.  If the new
									// light is better, we can replace the current worst light with the new one.  In order to
									// efficiently track our currently worst light we use a "max heap".  This loosely orders
									// the elements in an array as a binary-tree structure, and has the properties that finding
									// the worst score element is O(1) (it will always be stored in element [0]), and removing
									// the old max and inserting a new value is O(log M).
#define VERIFY_RELEVANT_LIGHT_HEAP 0
#if VERIFY_RELEVANT_LIGHT_HEAP
									WARN_PRINT_ONCE("VERIFY_RELEVANT_LIGHT_HEAP is True");
#endif
									switch (light_type) {
										case RSE::LIGHT_OMNI: {
											if (omni_count < max_lights_per_mesh) {
												// We have room to just add it, and track the score and where it goes.
												omni_score_idx.push_back(Pair(light_inst_score, omni_count));
												geom->geometry_instance->pair_light_instance(light->instance, light_type, omni_count++);
											} else {
												if (omni_needs_heap) {
													// We need to make this a heap one time.
													heapify.make_heap(0, omni_count, &omni_score_idx[0]);
													omni_needs_heap = false;
												}
												if (light_inst_score < omni_score_idx[0].first) {
#if VERIFY_RELEVANT_LIGHT_HEAP
													// The [0] element should have the max score.
													for (uint32_t vi = 1; vi < max_lights_per_mesh; ++vi) {
														if (omni_score_idx[vi].first > omni_score_idx[0].first) {
															ERR_PRINT_ONCE("Relevant Omni Light Heap Error");
														}
													}
#endif
													uint32_t replace_index = omni_score_idx[0].second;
													geom->geometry_instance->pair_light_instance(light->instance, light_type, replace_index);
													heapify.adjust_heap(0, 0, omni_count, Pair(light_inst_score, replace_index), &omni_score_idx[0]);
												}
											}
										} break;
										case RSE::LIGHT_SPOT: {
											if (spot_count < max_lights_per_mesh) {
												// We have room to just add it, and track the score and where it goes.
												spot_score_idx.push_back(Pair(light_inst_score, spot_count));
												geom->geometry_instance->pair_light_instance(light->instance, light_type, spot_count++);
											} else {
												if (spot_needs_heap) {
													// We need to make this a heap one time.
													heapify.make_heap(0, spot_count, &spot_score_idx[0]);
													spot_needs_heap = false;
												}
												if (light_inst_score < spot_score_idx[0].first) {
#if VERIFY_RELEVANT_LIGHT_HEAP
													// The [0] element should have the max score.
													for (uint32_t vi = 1; vi < max_lights_per_mesh; ++vi) {
														if (spot_score_idx[vi].first > spot_score_idx[0].first) {
															ERR_PRINT_ONCE("Relevant Spot Light Heap Error");
														}
													}
#endif
													uint32_t replace_index = spot_score_idx[0].second;
													geom->geometry_instance->pair_light_instance(light->instance, light_type, replace_index);
													heapify.adjust_heap(0, 0, spot_count, Pair(light_inst_score, replace_index), &spot_score_idx[0]);
												}
											}
										} break;
										case RSE::LIGHT_AREA: {
											if (area_count < max_lights_per_mesh) {
												// We have room to just add it, and track the score and where it goes.
												area_score_idx.push_back(Pair(light_inst_score, area_count));
												geom->geometry_instance->pair_light_instance(light->instance, light_type, area_count++);
											} else {
												if (area_needs_heap) {
													// We need to make this a heap one time.
													heapify.make_heap(0, area_count, &area_score_idx[0]);
													area_needs_heap = false;
												}
												if (light_inst_score < area_score_idx[0].first) {
#if VERIFY_RELEVANT_LIGHT_HEAP
													// The [0] element should have the max score.
													for (uint32_t vi = 1; vi < max_lights_per_mesh; ++vi) {
														if (area_score_idx[vi].first > area_score_idx[0].first) {
															ERR_PRINT_ONCE("Relevant Area Light Heap Error");
														}
													}
#endif
													uint32_t replace_index = area_score_idx[0].second;
													geom->geometry_instance->pair_light_instance(light->instance, light_type, replace_index);
													heapify.adjust_heap(0, 0, area_count, Pair(light_inst_score, replace_index), &area_score_idx[0]);
												}
											}
										} break;
										default:
											break;
									}
								}
							}
						}
						idata.flags &= ~InstanceData::FLAG_GEOM_LIGHTING_DIRTY;
					}

					if (idata.flags & InstanceData::FLAG_GEOM_PROJECTOR_SOFTSHADOW_DIRTY) {
						InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(idata.instance->base_data);

						ERR_FAIL_NULL(geom->geometry_instance);
						cull_data.cull->lock.lock();
						geom->geometry_instance->set_softshadow_projector_pairing(geom->softshadow_count > 0, geom->projector_count > 0);
						cull_data.cull->lock.unlock();
						idata.flags &= ~InstanceData::FLAG_GEOM_PROJECTOR_SOFTSHADOW_DIRTY;
					}

					if (geometry_instance_pair_mask & (1 << RSE::INSTANCE_REFLECTION_PROBE) && (idata.flags & InstanceData::FLAG_GEOM_REFLECTION_DIRTY)) {
						InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(idata.instance->base_data);
						uint32_t idx = 0;

						for (const Instance *E : geom->reflection_probes) {
							InstanceReflectionProbeData *reflection_probe = static_cast<InstanceReflectionProbeData *>(E->base_data);

							instance_pair_buffer[idx++] = reflection_probe->instance;
							if (idx == MAX_INSTANCE_PAIRS) {
								break;
							}
						}

						ERR_FAIL_NULL(geom->geometry_instance);
						geom->geometry_instance->pair_reflection_probe_instances(instance_pair_buffer, idx);
						idata.flags &= ~InstanceData::FLAG_GEOM_REFLECTION_DIRTY;
					}

					if (geometry_instance_pair_mask & (1 << RSE::INSTANCE_DECAL) && (idata.flags & InstanceData::FLAG_GEOM_DECAL_DIRTY)) {
						InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(idata.instance->base_data);
						uint32_t idx = 0;

						for (const Instance *E : geom->decals) {
							InstanceDecalData *decal = static_cast<InstanceDecalData *>(E->base_data);

							instance_pair_buffer[idx++] = decal->instance;
							if (idx == MAX_INSTANCE_PAIRS) {
								break;
							}
						}

						ERR_FAIL_NULL(geom->geometry_instance);
						geom->geometry_instance->pair_decal_instances(instance_pair_buffer, idx);

						idata.flags &= ~InstanceData::FLAG_GEOM_DECAL_DIRTY;
					}

					if (idata.flags & InstanceData::FLAG_GEOM_VOXEL_GI_DIRTY) {
						InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(idata.instance->base_data);
						uint32_t idx = 0;
						for (const Instance *E : geom->voxel_gi_instances) {
							InstanceVoxelGIData *voxel_gi = static_cast<InstanceVoxelGIData *>(E->base_data);

							instance_pair_buffer[idx++] = voxel_gi->probe_instance;
							if (idx == MAX_INSTANCE_PAIRS) {
								break;
							}
						}

						ERR_FAIL_NULL(geom->geometry_instance);
						geom->geometry_instance->pair_voxel_gi_instances(instance_pair_buffer, idx);

						idata.flags &= ~InstanceData::FLAG_GEOM_VOXEL_GI_DIRTY;
					}

					if ((idata.flags & InstanceData::FLAG_LIGHTMAP_CAPTURE) && idata.instance->last_frame_pass != frame_number && !idata.instance->lightmap_target_sh.is_empty() && !idata.instance->lightmap_sh.is_empty()) {
						InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(idata.instance->base_data);
						Color *sh = idata.instance->lightmap_sh.ptrw();
						const Color *target_sh = idata.instance->lightmap_target_sh.ptr();
						for (uint32_t j = 0; j < 9; j++) {
							sh[j] = sh[j].lerp(target_sh[j], MIN(1.0, lightmap_probe_update_speed));
						}
						ERR_FAIL_NULL(geom->geometry_instance);
						cull_data.cull->lock.lock();
						geom->geometry_instance->set_lightmap_capture(sh);
						cull_data.cull->lock.unlock();
						idata.instance->last_frame_pass = frame_number;
					}

					if (keep) {
						cull_result.geometry_instances.push_back(idata.instance_geometry);
					}
				}
			}

			// FellowEngine automatic HLOD (decision 0122): proxies and their members are drawn per cascade (a cascade
			// starting beyond the distance draws the proxies, the others the members), not by the camera's visibility
			// dependencies: what a cascade draws does not depend on where the camera is, so the shadow cache keeps it.
			const uint32_t fellow_hlod = idata.flags & (InstanceData::FLAG_FELLOW_HLOD_PROXY | InstanceData::FLAG_FELLOW_HLOD_MEMBER);
#define SHADOW_VIS_CHECK (fellow_hlod != 0 || VIS_CHECK)
			real_t fellow_caster_diagonal2 = -1.0; // squared, < 0: not a candidate
			if (fellow_caster_texels > 0.0 && cull_data.cull->shadow_count > 0 && !(idata.flags & (InstanceData::FLAG_IGNORE_OCCLUSION_CULLING | InstanceData::FLAG_IGNORE_ALL_CULLING))) {
				const real_t *b = cull_data.scenario->instance_aabbs[i].bounds;
				fellow_caster_diagonal2 = Vector3(b[3] - b[0], b[4] - b[1], b[5] - b[2]).length_squared();
			}
			for (uint32_t j = 0; j < cull_data.cull->shadow_count; j++) {
				if (cull_data.cull->shadows[j].fellow_skip) {
					continue; // milestone 258
				}
				for (uint32_t k = 0; k < cull_data.cull->shadows[j].cascade_count; k++) {
					Cull::Shadow::Cascade &cascade = cull_data.cull->shadows[j].cascades[k];
					if (fellow_caster_diagonal2 >= 0.0) {
						const real_t min_diagonal = fellow_caster_texels * cascade.shadow_texel_size;
						if (fellow_caster_diagonal2 < min_diagonal * min_diagonal) {
							fellow_caster_count++;
							continue; // decision 0121: too small for this cascade's texels
						}
					}
					if (fellow_range_cascades && idata.instance->fellow_range_end > 0.0f && k > 0) {
						// FellowEngine (milestone 147): an instance range (the terrain's foliage, decision 0172; HLOD's
						// instanced proxies, decision 0122) that ends before a cascade begins: none of its instances is
						// drawn that far, so none casts a shadow there — per cascade, as the HLOD's hand-over below: what
						// a cascade draws does not depend on where the camera is (the shadow cache keeps it).
						if (cull_data.cull->shadows[j].cascades[k - 1].split >= (real_t)(idata.instance->fellow_range_end + idata.instance->fellow_range_end_margin)) {
							fellow_range_skips++;
							continue;
						}
					}
					if (fellow_hlod) {
						const real_t begin = k == 0 ? (real_t)0.0 : cull_data.cull->shadows[j].cascades[k - 1].split;
						const bool far_cascade = begin >= (real_t)idata.instance->fellow_hlod_distance;
						if (far_cascade != ((fellow_hlod & InstanceData::FLAG_FELLOW_HLOD_PROXY) != 0)) {
							continue;
						}
						// A proxy that hands over to a farther one (a mesh's instanced proxy to its impostors).
						if (far_cascade && idata.instance->fellow_hlod_end > 0.0f && begin >= (real_t)idata.instance->fellow_hlod_end) {
							continue;
						}
					}
					if (cascade.fellow_mode >= FELLOW_CASCADE_CACHED) {
						// FellowEngine directional shadow cache: casters unchanged since the cache was built are in the
						// cache; only the others are drawn this frame. On a rebuild, static casters of the whole cache
						// volume are collected (no camera-dependent tight culling: the cache outlives this camera).
						uint32_t base_type = idata.flags & InstanceData::FLAG_BASE_TYPE_MASK;
						if (!(((1 << base_type) & RSE::INSTANCE_GEOMETRY_MASK) && (idata.flags & InstanceData::FLAG_CAST_SHADOWS) && (LAYER_CHECK & cull_data.cull->shadows[j].caster_mask))) {
							continue;
						}
						// Decision 0125: a caster moved only by the wind is cached from the far cascades on.
						const InstanceGeometryData *fellow_geom = static_cast<InstanceGeometryData *>(idata.instance->base_data);
						const bool fellow_cacheable_material = fellow_geom->fellow_shadow_cacheable || (fellow_wind_from >= 0 && int(k) >= fellow_wind_from && fellow_geom->fellow_shadow_cacheable_far);
						const bool cacheable = (fellow_hlod != 0 || (idata.visibility_index == -1 && idata.parent_array_index == -1)) && !idata.instance->dynamic_gi && fellow_cacheable_material;
						const uint64_t change_frame = idata.instance->fellow_change_frame;
						const bool static_now = cacheable && change_frame + fellow_static_frames <= frame_number;
						const bool in_cache = cacheable && change_frame + fellow_static_frames <= cascade.fellow_build_frame;
						if (cascade.fellow_mode == FELLOW_CASCADE_REBUILD && static_now && IN_FRUSTUM(cascade.fellow_cache_frustum)) {
							cull_result.directional_shadows[j].fellow_cache_instances[k].push_back(idata.instance_geometry);
						}
						if (in_cache) {
							// Cost gate measurement (one frame per build): would stock have drawn this cached caster?
							if (cascade.fellow_measure_stock && light_culler->cull_directional_light(cull_data.scenario->instance_aabbs[i], j, k) && IN_FRUSTUM(cascade.frustum) && SHADOW_VIS_CHECK) {
								cascade.fellow_stock_static.increment();
							}
							continue;
						}
						if (!light_culler->cull_directional_light(cull_data.scenario->instance_aabbs[i], j, k)) {
							continue;
						}
						if (IN_FRUSTUM(cascade.frustum) && SHADOW_VIS_CHECK) {
							cull_result.directional_shadows[j].cascade_geometry_instances[k].push_back(idata.instance_geometry);
							mesh_visible = true;
							cascade.fellow_dynamic.increment();
							if (static_now) {
								cascade.fellow_promotable.increment();
							}
						}
						continue;
					}
					if (!light_culler->cull_directional_light(cull_data.scenario->instance_aabbs[i], j, k)) { // pass the cascade index
						continue;
					}
					if (IN_FRUSTUM(cull_data.cull->shadows[j].cascades[k].frustum) && SHADOW_VIS_CHECK) {
						uint32_t base_type = idata.flags & InstanceData::FLAG_BASE_TYPE_MASK;

						if (((1 << base_type) & RSE::INSTANCE_GEOMETRY_MASK) && idata.flags & InstanceData::FLAG_CAST_SHADOWS && (LAYER_CHECK & cull_data.cull->shadows[j].caster_mask)) {
							cull_result.directional_shadows[j].cascade_geometry_instances[k].push_back(idata.instance_geometry);
							mesh_visible = true;
						}
					}
				}
			}
		}

#undef HIDDEN_BY_VISIBILITY_CHECKS
#undef LAYER_CHECK
#undef IN_FRUSTUM
#undef VIS_RANGE_CHECK
#undef VIS_PARENT_CHECK
#undef VIS_CHECK
#undef OCCLUSION_CULLED
#undef FELLOW_CONTRIBUTION_CULLED
#undef SHADOW_VIS_CHECK

		for (uint32_t j = 0; j < cull_data.cull->sdfgi.region_count; j++) {
			if (cull_data.scenario->instance_aabbs[i].in_aabb(cull_data.cull->sdfgi.region_aabb[j])) {
				uint32_t base_type = idata.flags & InstanceData::FLAG_BASE_TYPE_MASK;

				if (base_type == RSE::INSTANCE_LIGHT) {
					InstanceLightData *instance_light = (InstanceLightData *)idata.instance->base_data;
					if (instance_light->bake_mode == RSE::LIGHT_BAKE_STATIC && cull_data.cull->sdfgi.region_cascade[j] <= instance_light->max_sdfgi_cascade) {
						if (sdfgi_last_light_index != i || sdfgi_last_light_cascade != cull_data.cull->sdfgi.region_cascade[j]) {
							sdfgi_last_light_index = i;
							sdfgi_last_light_cascade = cull_data.cull->sdfgi.region_cascade[j];
							cull_result.sdfgi_cascade_lights[sdfgi_last_light_cascade].push_back(instance_light->instance);
						}
					}
				} else if ((1 << base_type) & RSE::INSTANCE_GEOMETRY_MASK) {
					if ((idata.flags & InstanceData::FLAG_USES_BAKED_LIGHT) && (cull_data.visible_layers & idata.layer_mask)) {
						cull_result.sdfgi_region_geometry_instances[j].push_back(idata.instance_geometry);
						mesh_visible = true;
					}
				}
			}
		}

		if (mesh_visible && cull_data.scenario->instance_data[i].flags & InstanceData::FLAG_USES_MESH_INSTANCE) {
			cull_result.mesh_instances.push_back(cull_data.scenario->instance_data[i].instance->mesh_instance);
		}
	}
	if (fellow_contribution_count > 0) {
		Fellow::stats().geometry_contribution_culled.add(fellow_contribution_count);
	}
	if (fellow_range_skips > 0) {
		Fellow::stats().shadow_range_skips.add(fellow_range_skips);
	}
	if (fellow_caster_count > 0) {
		Fellow::stats().shadow_contribution_culled.add(fellow_caster_count);
	}
}

void RendererSceneCull::_scene_particles_set_view_axis(RID p_particles, const Vector3 &p_axis, const Vector3 &p_up_axis) {
	RSG::particles_storage->particles_set_view_axis(p_particles, p_axis, p_up_axis);
}

void RendererSceneCull::_render_scene(const RendererSceneRender::CameraData *p_camera_data, const Ref<RenderSceneBuffers> &p_render_buffers, RID p_environment, RID p_force_camera_attributes, RID p_compositor, uint32_t p_visible_layers, RID p_scenario, RID p_viewport, RID p_shadow_atlas, RID p_reflection_probe, int p_reflection_probe_pass, float p_screen_mesh_lod_threshold, float p_window_output_max_value, bool p_using_shadows, RenderingServerTypes::RenderInfo *r_render_info) {
	Instance *render_reflection_probe = instance_owner.get_or_null(p_reflection_probe); //if null, not rendering to it

	// Prepare the light - camera volume culling system.
	if (fellow_tighter_caster_culling) {
		light_culler->set_caster_culling_active(!Fellow::shadow_debug_no_caster_culling());
	}
	light_culler->prepare_camera(p_camera_data->main_transform, p_camera_data->main_projection);

	Scenario *scenario = scenario_owner.get_or_null(p_scenario);
	Vector3 camera_position = p_camera_data->main_transform.origin;

	if (scenario && scenario->instance_data.size() > thread_cull_threshold) {
		// FellowEngine hot workers (decision 0016): posted now, awake by the time the cull and the render lists need
		// them (scenes large enough for stock's threaded cull).
		const uint64_t linger = (uint64_t)Fellow::cpu_hot_workers_usec();
		if (linger > 0) {
			fellow_cull_parallel->set_linger_usec(linger);
			fellow_cull_parallel->prewarm((uint32_t)Fellow::cpu_worker_tasks());
		}
	}

	ERR_FAIL_COND(p_render_buffers.is_null());

	render_pass++;

	scene_render->set_scene_pass(render_pass);

	if (p_reflection_probe.is_null()) {
		//no rendering code here, this is only to set up what needs to be done, request regions, etc.
		if (scenario && p_viewport.is_valid() && (Fellow::sdfgi_follow_changes() || !fellow_gi_seen.is_empty())) {
			_fellow_gi_changes_for_view(scenario, p_viewport, p_render_buffers); // decision 0397
		}
		scene_render->sdfgi_update(p_render_buffers, p_environment, camera_position); //update conditions for SDFGI (whether its used or not)
	}

	RENDER_TIMESTAMP("Update Visibility Dependencies");

	if (scenario->instance_visibility.get_bin_count() > 0) {
		if (!scenario->viewport_visibility_masks.has(p_viewport)) {
			scenario_add_viewport_visibility_mask(scenario->self, p_viewport);
		}

		VisibilityCullData visibility_cull_data;
		visibility_cull_data.scenario = scenario;
		visibility_cull_data.viewport_mask = scenario->viewport_visibility_masks[p_viewport];
		visibility_cull_data.camera_position = camera_position;

		for (int i = scenario->instance_visibility.get_bin_count() - 1; i > 0; i--) { // We skip bin 0
			visibility_cull_data.cull_offset = scenario->instance_visibility.get_bin_start(i);
			visibility_cull_data.cull_count = scenario->instance_visibility.get_bin_size(i);

			if (visibility_cull_data.cull_count == 0) {
				continue;
			}

			if (visibility_cull_data.cull_count > thread_cull_threshold) {
				WorkerThreadPool::GroupID group_task = WorkerThreadPool::get_singleton()->add_template_group_task(this, &RendererSceneCull::_visibility_cull_threaded, &visibility_cull_data, WorkerThreadPool::get_singleton()->get_thread_count(), -1, true, SNAME("VisibilityCullInstances"));
				WorkerThreadPool::get_singleton()->wait_for_group_task_completion(group_task, true); // decision 0628
			} else {
				_visibility_cull(visibility_cull_data, visibility_cull_data.cull_offset, visibility_cull_data.cull_offset + visibility_cull_data.cull_count);
			}
		}
		// FellowEngine (decision 0260): with dithered fades, the shadows of the instances fading for this camera fade too.
		// Their shadow maps change every frame of the fade and once after it: the directional caches leave them out
		// meanwhile (drawn with the cascades' dynamic casters), the positional lights' shadows are drawn again.
		if (Fellow::dithered_fade()) {
			const Vector3 cam_pos = visibility_cull_data.camera_position;
			bool directional = false; // (a directional light's shadow cache to keep them out of)
			if (Fellow::directional_shadow_cache()) {
				for (const Instance *light : scenario->directional_lights) {
					directional = directional || (light->visible && RSG::light_storage->light_has_shadow(light->base));
				}
			}
			for (int bin = scenario->instance_visibility.get_bin_count() - 1; bin >= 0; bin--) {
				const uint64_t from = scenario->instance_visibility.get_bin_start(bin);
				const uint64_t to = from + scenario->instance_visibility.get_bin_size(bin);
				for (uint64_t i = from; i < to; i++) {
					const InstanceVisibilityData &vd = scenario->instance_visibility[i];
					InstanceData &idata = scenario->instance_data[vd.array_index];
					// Within a band of its own range (fading itself), or below a parent fading its children.
					bool fading = false;
					if (vd.fade_mode == RSE::VISIBILITY_RANGE_FADE_SELF) {
						const float dist = cam_pos.distance_to(vd.position);
						fading = (vd.range_end > 0.0f && dist > vd.range_end - vd.range_end_margin && dist <= vd.range_end + vd.range_end_margin) ||
								(vd.range_begin > 0.0f && dist < vd.range_begin + vd.range_begin_margin && dist >= vd.range_begin - vd.range_begin_margin);
					}
					if (!fading && idata.parent_array_index >= 0) {
						fading = scenario->instance_data[idata.parent_array_index].flags & InstanceData::FLAG_VISIBILITY_DEPENDENCY_FADE_CHILDREN;
					}
					if (idata.flags & (InstanceData::FLAG_FELLOW_HLOD_PROXY | InstanceData::FLAG_FELLOW_HLOD_MEMBER)) {
						fading = false; // their shadows are per cascade, not faded (decision 0122)
					}
					if ((fading || (idata.flags & InstanceData::FLAG_FELLOW_SHADOW_FADED)) && idata.instance) {
						_fellow_shadow_fading(idata.instance, directional);
					}
					if (fading) {
						idata.flags |= InstanceData::FLAG_FELLOW_SHADOW_FADED;
					} else {
						idata.flags &= ~InstanceData::FLAG_FELLOW_SHADOW_FADED;
					}
				}
			}
		}
	}

	RENDER_TIMESTAMP("Cull 3D Scene");

	//rasterizer->set_camera(p_camera_data->main_transform, p_camera_data.main_projection, p_camera_data.is_orthogonal);

	/* STEP 2 - CULL */

	Vector<Plane> planes = p_camera_data->main_projection.get_projection_planes(p_camera_data->main_transform);
	cull.frustum = Frustum(planes);

	Vector<RID> directional_lights;
	Instance *fellow_vsm_light = nullptr; // decision 0396: the first shadowed directional light
	// directional lights
	{
		cull.shadow_count = 0;
		fellow_vsm_skip_cascades = false; // milestone 258

		Vector<Instance *> lights_with_shadow;

		for (Instance *E : scenario->directional_lights) {
			if (!E->visible || !(E->layer_mask & p_visible_layers)) {
				continue;
			}

			if (directional_lights.size() >= RendererSceneRender::MAX_DIRECTIONAL_LIGHTS) {
				break;
			}

			InstanceLightData *light = static_cast<InstanceLightData *>(E->base_data);

			//check shadow..

			if (light) {
				if (p_using_shadows && p_shadow_atlas.is_valid() && RSG::light_storage->light_has_shadow(E->base) && !(RSG::light_storage->light_get_type(E->base) == RSE::LIGHT_DIRECTIONAL && RSG::light_storage->light_directional_get_sky_mode(E->base) == RSE::LIGHT_DIRECTIONAL_SKY_MODE_SKY_ONLY)) {
					lights_with_shadow.push_back(E);
				}
				//add to list
				directional_lights.push_back(light->instance);
			}
		}

		RSG::light_storage->set_directional_shadow_count(lights_with_shadow.size());
		fellow_vsm_light = lights_with_shadow.is_empty() ? nullptr : lights_with_shadow[0];
		// Milestone 258: the cascades of the light the virtual shadow map serves not drawn while its coarse pages are
		// all resident (from the last frame, the light unturned since).
		fellow_vsm_skip_cascades = fellow_vsm_light != nullptr && _fellow_vsm_can_replace_cascades(fellow_vsm_light, p_viewport, p_render_buffers, p_environment, p_reflection_probe, p_camera_data->main_transform);

		// FellowEngine directional shadow cache: only for the main render of a viewport, one shadowed directional
		// light (square cascade rects) and square split layouts (orthogonal or 4 splits).
		const uint64_t fellow_frame = RSG::rasterizer->get_frame_number();
		const bool fellow_cache_on = Fellow::directional_shadow_cache() && scene_render->fellow_directional_shadow_cache_supported() && p_reflection_probe.is_null() && p_viewport.is_valid() && lights_with_shadow.size() == 1;
		if (!fellow_cache_on && !Fellow::directional_shadow_cache()) {
			_fellow_shadow_cache_gc(fellow_frame, true);
		}
		for (int i = 0; i < lights_with_shadow.size() && i < RendererSceneRender::MAX_DIRECTIONAL_LIGHTS; i++) {
			FellowDirShadowCache *fellow_cache = nullptr;
			if (fellow_cache_on) {
				RSE::LightDirectionalShadowMode smode = RSG::light_storage->light_directional_get_shadow_mode(lights_with_shadow[i]->base);
				if (smode == RSE::LIGHT_DIRECTIONAL_SHADOW_ORTHOGONAL || smode == RSE::LIGHT_DIRECTIONAL_SHADOW_PARALLEL_4_SPLITS) {
					InstanceLightData *light = static_cast<InstanceLightData *>(lights_with_shadow[i]->base_data);
					HashMap<RID, FellowDirShadowCache> &vp_caches = fellow_dir_shadow_caches[p_viewport];
					FellowDirShadowCache *existing = vp_caches.getptr(light->instance);
					if (existing == nullptr) {
						FellowDirShadowCache nc;
						nc.cache_id = fellow_dir_shadow_cache_next_id++;
						nc.scenario = p_scenario;
						existing = &vp_caches.insert(light->instance, nc)->value;
					}
					if (existing->scenario != p_scenario) {
						for (FellowDirShadowCache::Cascade &cs : existing->cascades) {
							cs.valid = false;
						}
						existing->scenario = p_scenario;
					}
					fellow_cache = existing;
				}
			}
			for (int k = 0; k < RendererSceneRender::MAX_DIRECTIONAL_LIGHT_CASCADES; k++) {
				fellow_cascade_work[i][k].cache = fellow_cache;
			}
		}

		// FellowEngine depth-fitted sun shadows (decision 0388): this view's depth range from a recent frame.
		fellow_depth_fit_now = FellowDepthFitNow();
		if (Fellow::directional_depth_fit() && p_reflection_probe.is_null() && p_render_buffers.is_valid()) {
			Fellow::DepthFitRange r;
			// The range is a few frames old: the camera moved since by `moved` metres, which widens it as much; if it
			// turned by more than 15 degrees or jumped (a cut, a quick turn), what it sees now may lie anywhere: none.
			const Transform3D &cam = p_camera_data->main_transform;
			const Vector3 forward = -cam.basis.get_column(Vector3::AXIS_Z).normalized();
			bool ok = Fellow::depth_fit_get(p_render_buffers->get_instance_id(), r) && r.any && fellow_frame - r.frame <= 8 && r.far_held > 0.0f;
			const real_t moved = ok ? cam.origin.distance_to(r.cam_origin) : real_t(0.0);
			ok = ok && forward.dot(r.cam_forward) >= Math::cos(Math::deg_to_rad(real_t(15.0))) && moved <= MAX(real_t(1.0), real_t(r.far_held) * real_t(0.1));
			if (ok) {
				fellow_depth_fit_now.use = true;
				fellow_depth_fit_now.nearest = MAX(0.0f, r.near_held - float(moved));
				fellow_depth_fit_now.farthest = r.far_held + float(moved);
				Fellow::depth_fit_stats().fitted_renders.increment();
				Fellow::depth_fit_stats().last_near_mm.set(uint64_t(r.nearest * 1000.0f));
				Fellow::depth_fit_stats().last_far_mm.set(uint64_t(r.farthest * 1000.0f));
			}
		}
		for (int i = 0; i < lights_with_shadow.size(); i++) {
			_light_instance_setup_directional_shadow(i, lights_with_shadow[i], p_camera_data->main_transform, p_camera_data->main_projection, p_camera_data->is_orthogonal, p_camera_data->vaspect);
		}
		fellow_depth_fit_now = FellowDepthFitNow();

		for (int i = 0; i < lights_with_shadow.size() && i < RendererSceneRender::MAX_DIRECTIONAL_LIGHTS; i++) {
			_fellow_shadow_cache_decide(i, fellow_frame, p_visible_layers, scenario);
			cull.shadows[i].fellow_skip = i == 0 && fellow_vsm_skip_cascades;
			if (cull.shadows[i].fellow_skip) {
				// (milestone 258: not drawn — as stock, and the cache's cascades not kept: drawn again, they are rebuilt)
				for (uint32_t k = 0; k < cull.shadows[i].cascade_count; k++) {
					cull.shadows[i].cascades[k].fellow_mode = FELLOW_CASCADE_STOCK;
					if (fellow_cascade_work[i][k].cache != nullptr) {
						for (FellowDirShadowCache::Cascade &cs : fellow_cascade_work[i][k].cache->cascades) {
							cs.valid = false;
						}
					}
				}
				Fellow::vsm_stats().cascades_skipped.increment();
			}
		}

		if (fellow_cache_on) {
			// Forget invalidation events no live cache can still need, and free caches of vanished lights/viewports.
			_fellow_shadow_events_gc(scenario, fellow_frame);
			_fellow_shadow_cache_gc(fellow_frame, false);
		}
	}

	{ //sdfgi
		cull.sdfgi.region_count = 0;

		if (p_reflection_probe.is_null()) {
			cull.sdfgi.cascade_light_count = 0;

			uint32_t prev_cascade = 0xFFFFFFFF;
			uint32_t pending_region_count = scene_render->sdfgi_get_pending_region_count(p_render_buffers);

			for (uint32_t i = 0; i < pending_region_count; i++) {
				cull.sdfgi.region_aabb[i] = scene_render->sdfgi_get_pending_region_bounds(p_render_buffers, i);
				uint32_t region_cascade = scene_render->sdfgi_get_pending_region_cascade(p_render_buffers, i);
				cull.sdfgi.region_cascade[i] = region_cascade;

				if (region_cascade != prev_cascade) {
					cull.sdfgi.cascade_light_index[cull.sdfgi.cascade_light_count] = region_cascade;
					cull.sdfgi.cascade_light_count++;
					prev_cascade = region_cascade;
				}
			}

			cull.sdfgi.region_count = pending_region_count;
		}
	}

	scene_cull_result.clear();

	{
		uint64_t cull_from = 0;
		uint64_t cull_to = scenario->instance_data.size();

		CullData cull_data;

		//prepare for eventual thread usage
		cull_data.cull = &cull;
		cull_data.scenario = scenario;
		cull_data.shadow_atlas = p_shadow_atlas;
		cull_data.cam_transform = p_camera_data->main_transform;
		cull_data.visible_layers = p_visible_layers;
		cull_data.render_reflection_probe = render_reflection_probe;
		cull_data.occlusion_buffer = RendererSceneOcclusionCull::get_singleton()->buffer_get_ptr(p_viewport);
		cull_data.camera_matrix = &p_camera_data->main_projection;
		cull_data.visibility_viewport_mask = scenario->viewport_visibility_masks.has(p_viewport) ? scenario->viewport_visibility_masks[p_viewport] : 0;
		// FellowEngine contribution culling (decision 0121): the camera's threshold (a fraction of the viewport's width)
		// over its projection's x scale is the smallest bounding radius kept at unit depth (orthogonal: at any depth).
		if (fellow_contribution_fraction > 0.0f && render_reflection_probe == nullptr) {
			const real_t k = fellow_contribution_fraction / MAX((real_t)CMP_EPSILON, Math::abs(p_camera_data->main_projection.columns[0][0]));
			cull_data.fellow_contribution_forward = -p_camera_data->main_transform.basis.get_column(2).normalized();
			if (p_camera_data->is_orthogonal) {
				cull_data.fellow_contribution_b = k * k;
			} else {
				// The sphere's silhouette: r / sqrt(z^2 - r^2) < k  <=>  r^2 < z^2 k^2 / (1 + k^2).
				cull_data.fellow_contribution_a = k * k / (1.0 + k * k);
			}
		}
		cull_data.fellow_caster_texels = Fellow::shadow_contribution_cull_texels();
#ifdef DEBUG_CULL_TIME
		uint64_t time_from = OS::get_singleton()->get_ticks_usec();
#endif

		if (Fellow::list_markers()) {
			RENDER_TIMESTAMP("FellowEngine Scene Cull");
		}
		if (cull_to > thread_cull_threshold) {
			//multiple threads
			for (InstanceCullResult &thread : scene_cull_result_threads) {
				thread.clear();
			}

			if (Fellow::cpu_parallel_cull()) {
				// FellowEngine (decision 0016): the same ranges and per-range results, but the render thread culls ranges
				// itself and never waits for a worker to wake up.
				fellow_cull_data = &cull_data;
				// cpu/cull_ranges_per_thread > 1: smaller ranges (their own results).
				const uint32_t per_thread = (uint32_t)CLAMP(Fellow::cpu_cull_ranges_per_thread(), 1, 16);
				fellow_cull_range_count = 0;
				if (per_thread > 1) {
					const uint32_t count = scene_cull_result_threads.size() * per_thread;
					if (fellow_cull_ranges.size() < count) {
						const uint32_t from = fellow_cull_ranges.size();
						fellow_cull_ranges.resize(count);
						for (uint32_t r = from; r < count; r++) {
							fellow_cull_ranges[r].init(&rid_cull_page_pool, &geometry_instance_cull_page_pool, &instance_cull_page_pool);
						}
					}
					for (uint32_t r = 0; r < count; r++) {
						fellow_cull_ranges[r].clear();
					}
					fellow_cull_range_count = count;
				}
				// As many worker tasks as stock (one per range but the render thread's): fewer would leave ranges for
				// fewer threads (m4_f45_city_ab: with 6 the cull took longer than stock's). With hot workers (already
				// awake, posted when this function started), the render lists' worker count.
				const uint32_t ranges = fellow_cull_range_count > 0 ? fellow_cull_range_count : scene_cull_result_threads.size();
				const uint64_t linger = (uint64_t)Fellow::cpu_hot_workers_usec();
				fellow_cull_parallel->set_linger_usec(linger);
				fellow_cull_parallel->run(ranges, &RendererSceneCull::_fellow_scene_cull_range, this, linger > 0 ? (uint32_t)Fellow::cpu_worker_tasks() : ranges - 1);
			} else {
				WorkerThreadPool::GroupID group_task = WorkerThreadPool::get_singleton()->add_template_group_task(this, &RendererSceneCull::_scene_cull_threaded, &cull_data, scene_cull_result_threads.size(), -1, true, SNAME("RenderCullInstances"));
				WorkerThreadPool::get_singleton()->wait_for_group_task_completion(group_task, true); // decision 0628
			}

			if (Fellow::list_markers()) {
				RENDER_TIMESTAMP("FellowEngine Scene Cull Merge");
			}
			if (Fellow::cpu_parallel_cull()) {
				// Array by array on worker tasks (each array gets the ranges' results in order, as below).
				fellow_cull_parallel->run(InstanceCullResult::FELLOW_MERGE_KINDS, &RendererSceneCull::_fellow_scene_cull_merge, this, (uint32_t)Fellow::cpu_worker_tasks());
			} else {
				for (InstanceCullResult &thread : scene_cull_result_threads) {
					scene_cull_result.append_from(thread);
				}
			}

		} else {
			//single threaded
			_scene_cull(cull_data, scene_cull_result, cull_from, cull_to);
		}

#ifdef DEBUG_CULL_TIME
		static float time_avg = 0;
		static uint32_t time_count = 0;
		time_avg += double(OS::get_singleton()->get_ticks_usec() - time_from) / 1000.0;
		time_count++;
		print_line("time taken: " + rtos(time_avg / time_count));
#endif

		if (Fellow::list_markers()) {
			RENDER_TIMESTAMP("FellowEngine Scene Cull (after)");
		}
		if (scene_cull_result.mesh_instances.size()) {
			for (uint64_t i = 0; i < scene_cull_result.mesh_instances.size(); i++) {
				RSG::mesh_storage->mesh_instance_check_for_update(scene_cull_result.mesh_instances[i]);
			}
			RSG::mesh_storage->update_mesh_instances();
		}

		// FellowEngine virtual shadow maps (decision 0396): the main render of a viewport.
		fellow_vsm_frame.active = false;
		if (Fellow::vsm_enabled() && p_reflection_probe.is_null() && p_viewport.is_valid() && p_using_shadows) {
			if (Fellow::list_markers()) {
				RENDER_TIMESTAMP("FellowEngine Virtual Shadow Pages");
			}
			const uint64_t fellow_vsm_t0 = OS::get_singleton()->get_ticks_usec();
			_fellow_vsm_update(cull_data, fellow_vsm_light, p_viewport, p_render_buffers, p_camera_data->main_transform);
			Fellow::vsm_stats().update_usec.set(OS::get_singleton()->get_ticks_usec() - fellow_vsm_t0);
		} else if (!Fellow::vsm_enabled() && !fellow_vsm_states.is_empty()) {
			LocalVector<RID> all;
			for (const KeyValue<RID, FellowVSMState *> &E : fellow_vsm_states) {
				all.push_back(E.key);
			}
			for (const RID &vp : all) {
				_fellow_vsm_free(vp);
			}
		}
		// Spot lights' virtual maps (decision 0459).
		fellow_vsm_local_frame.active = false;
		if (Fellow::vsm_local_enabled() && p_reflection_probe.is_null() && p_viewport.is_valid() && p_using_shadows) {
			const uint64_t fellow_vsm_t0 = OS::get_singleton()->get_ticks_usec();
			_fellow_vsm_local_update(cull_data, scene_cull_result.lights, p_viewport, p_render_buffers, p_camera_data->main_transform);
			Fellow::vsm_local_stats().update_usec.set(OS::get_singleton()->get_ticks_usec() - fellow_vsm_t0);
		} else if (!Fellow::vsm_local_enabled() && !fellow_vsm_local_states.is_empty()) {
			LocalVector<RID> all;
			for (const KeyValue<RID, FellowVSMLocalState *> &E : fellow_vsm_local_states) {
				all.push_back(E.key);
			}
			for (const RID &vp : all) {
				_fellow_vsm_local_free(vp);
			}
		}
	}

	//render shadows

	max_shadows_used = 0;

	if (p_using_shadows) { //setup shadow maps

		// Directional Shadows

		for (uint32_t i = 0; i < cull.shadow_count; i++) {
			for (uint32_t j = 0; j < cull.shadows[i].cascade_count; j++) {
				const Cull::Shadow::Cascade &c = cull.shadows[i].cascades[j];
				//			print_line("shadow " + itos(i) + " cascade " + itos(j) + " elements: " + itos(c.cull_result.size()));
				RSG::light_storage->light_instance_set_shadow_transform(cull.shadows[i].light_instance, c.projection, c.transform, c.zfar, c.split, j, c.shadow_texel_size, c.bias_scale, c.range_begin, c.uv_scale);
				if (max_shadows_used == MAX_UPDATE_SHADOWS || cull.shadows[i].fellow_skip) {
					continue; // (milestone 258: the virtual shadow map stands in for them)
				}
				render_shadow_data[max_shadows_used].light = cull.shadows[i].light_instance;
				render_shadow_data[max_shadows_used].pass = j;
				render_shadow_data[max_shadows_used].instances.merge_unordered(scene_cull_result.directional_shadows[i].cascade_geometry_instances[j]);
				_fellow_shadow_cache_fill_render_data(i, j, render_shadow_data[max_shadows_used], RSG::rasterizer->get_frame_number());
				RendererSceneRender::FellowShadowCacheOp &fop = render_shadow_data[max_shadows_used].fellow;
				fop.caster_plane_count = light_culler->fellow_get_directional_cull_planes(i, j, fop.caster_planes, RendererSceneRender::FellowShadowCacheOp::MAX_CASTER_PLANES);
				max_shadows_used++;
			}
		}

		// Positional Shadows
		// FellowEngine positional shadow cache (decision 0373): main renders of a viewport (not reflection probes).
		{
			const uint64_t fellow_frame = RSG::rasterizer->get_frame_number();
			// (A renderer with the directional cache has the faces' FellowShadowCache and reads FellowShadowCacheOp for omni and
			// spot lights too: cache_id, rebuild, cache_instances.)
			fellow_pos_cache_frame_on = Fellow::positional_shadow_cache() && scene_render->fellow_directional_shadow_cache_supported() && p_reflection_probe.is_null() && p_viewport.is_valid() && p_shadow_atlas.is_valid();
			if (!Fellow::positional_shadow_cache()) {
				_fellow_pos_shadow_cache_gc(fellow_frame, true);
			} else if (fellow_pos_cache_gc_frame != fellow_frame) {
				fellow_pos_cache_gc_frame = fellow_frame;
				_fellow_shadow_events_gc(scenario, fellow_frame);
				_fellow_pos_shadow_cache_gc(fellow_frame, false);
			}
		}
		// FellowEngine shadows/positional_update_budget (decision 0380): the lights whose shadow wants drawing again.
		const int fellow_budget = Fellow::positional_update_budget();
		struct FellowBudgetLight {
			uint32_t order = 0;
			Instance *ins = nullptr;
			bool must = false;
			bool new_place = false;
			float score = 0.0f;
		};
		thread_local LocalVector<FellowBudgetLight> fellow_budget_lights;
		fellow_budget_lights.clear();
		for (uint32_t i = 0; i < (uint32_t)scene_cull_result.lights.size(); i++) {
			Instance *ins = scene_cull_result.lights[i];

			if (!p_shadow_atlas.is_valid()) {
				continue;
			}

			InstanceLightData *light = static_cast<InstanceLightData *>(ins->base_data);

			if (!RSG::light_storage->light_instance_is_shadow_visible_at_position(light->instance, camera_position)) {
				continue;
			}

			float coverage = 0.f;

			{ //compute coverage

				Transform3D cam_xf = p_camera_data->main_transform;
				float zn = p_camera_data->main_projection.get_z_near();
				Plane p(-cam_xf.basis.get_column(2), cam_xf.origin + cam_xf.basis.get_column(2) * -zn); //camera near plane

				// near plane half width and height
				Vector2 vp_half_extents = p_camera_data->main_projection.get_viewport_half_extents();

				switch (RSG::light_storage->light_get_type(ins->base)) {
					case RSE::LIGHT_OMNI: {
						float radius = RSG::light_storage->light_get_param(ins->base, RSE::LIGHT_PARAM_RANGE);

						//get two points parallel to near plane
						Vector3 points[2] = {
							ins->transform.origin,
							ins->transform.origin + cam_xf.basis.get_column(0) * radius
						};

						if (!p_camera_data->is_orthogonal) {
							//if using perspetive, map them to near plane
							for (int j = 0; j < 2; j++) {
								if (p.distance_to(points[j]) < 0) {
									points[j].z = -zn; //small hack to keep size constant when hitting the screen
								}

								p.intersects_segment(cam_xf.origin, points[j], &points[j]); //map to plane
							}
						}

						float screen_diameter = points[0].distance_to(points[1]) * 2;
						coverage = screen_diameter / (vp_half_extents.x + vp_half_extents.y);
					} break;
					case RSE::LIGHT_SPOT: {
						float radius = RSG::light_storage->light_get_param(ins->base, RSE::LIGHT_PARAM_RANGE);
						float angle = RSG::light_storage->light_get_param(ins->base, RSE::LIGHT_PARAM_SPOT_ANGLE);

						float w = radius * Math::sin(Math::deg_to_rad(angle));
						float d = radius * Math::cos(Math::deg_to_rad(angle));

						Vector3 base = ins->transform.origin - ins->transform.basis.get_column(2).normalized() * d;

						Vector3 points[2] = {
							base,
							base + cam_xf.basis.get_column(0) * w
						};

						if (!p_camera_data->is_orthogonal) {
							//if using perspetive, map them to near plane
							for (int j = 0; j < 2; j++) {
								if (p.distance_to(points[j]) < 0) {
									points[j].z = -zn; //small hack to keep size constant when hitting the screen
								}

								p.intersects_segment(cam_xf.origin, points[j], &points[j]); //map to plane
							}
						}

						float screen_diameter = points[0].distance_to(points[1]) * 2;
						coverage = screen_diameter / (vp_half_extents.x + vp_half_extents.y);

					} break;
					case RSE::LIGHT_AREA: {
						float diagonal = RSG::light_storage->light_area_get_size(ins->base).length();
						float radius = RSG::light_storage->light_get_param(ins->base, RSE::LIGHT_PARAM_RANGE) + diagonal;

						//get two points parallel to near plane
						Vector3 points[2] = {
							ins->transform.origin,
							ins->transform.origin + cam_xf.basis.get_column(0) * radius
						};

						if (!p_camera_data->is_orthogonal) {
							//if using perspetive, map them to near plane
							for (int j = 0; j < 2; j++) {
								if (p.distance_to(points[j]) < 0) {
									points[j].z = -zn; //small hack to keep size constant when hitting the screen
								}

								p.intersects_segment(cam_xf.origin, points[j], &points[j]); //map to plane
							}
						}

						float screen_diameter = points[0].distance_to(points[1]) * 2;
						coverage = screen_diameter / (vp_half_extents.x + vp_half_extents.y);
					} break;
					default: {
						ERR_PRINT("Invalid Light Type");
					}
				}
			}

			// We can detect whether multiple cameras are hitting this light, whether or not the shadow is dirty,
			// so that we can turn off tighter caster culling.
			// FellowEngine: the renderer's own frame number (the render thread's). Engine's frames_drawn is incremented by the
			// main thread, so with the separate render thread two cameras of one frame could read different values (a data
			// race ThreadSanitizer reports) and the light would not be seen as shared, keeping the tighter caster culling.
			light->detect_light_intersects_multiple_cameras(uint32_t(RSG::rasterizer->get_frame_number()));

			if (light->is_shadow_dirty()) {
				// Dirty shadows have no need to be drawn if
				// the light volume doesn't intersect the camera frustum.

				// Returns false if the entire light can be culled.
				bool allow_redraw = light_culler->prepare_regular_light(*ins);

				// Directional lights aren't handled here, _light_instance_update_shadow is called from elsewhere.
				// Checking for this in case this changes, as this is assumed.
				DEV_CHECK_ONCE(RSG::light_storage->light_get_type(ins->base) != RSE::LIGHT_DIRECTIONAL);

				// Tighter caster culling to the camera frustum should work correctly with multiple viewports + cameras.
				// The first camera will cull tightly, but if the light is present on more than 1 camera, the second will
				// do a full render, and mark the light as non-dirty.
				// There is however a cost to tighter shadow culling in this situation (2 shadow updates in 1 frame),
				// so we should detect this and switch off tighter caster culling automatically.
				// This is done in the logic for `decrement_shadow_dirty()`.
				if (allow_redraw) {
					light->last_version++;
					light->decrement_shadow_dirty();
				}
			}

			bool redraw = RSG::light_storage->shadow_atlas_update_light(p_shadow_atlas, light->instance, coverage, light->last_version);

			// FellowEngine shadows/positional_update_budget (decision 0380): the redraws decided after every light is seen.
			if (fellow_budget > 0 && redraw) {
				FellowBudgetLight bl;
				bl.order = i;
				bl.ins = ins;
				bl.new_place = RSG::light_storage->fellow_shadow_atlas_last_reallocated();
				bl.must = bl.new_place || light->fellow_shadow_wait + 1 >= uint32_t(Fellow::positional_update_max_wait());
				bl.score = coverage * float(1 + light->fellow_shadow_wait);
				fellow_budget_lights.push_back(bl);
				continue;
			}

			if (redraw && max_shadows_used < MAX_UPDATE_SHADOWS) {
				//must redraw!
				RENDER_TIMESTAMP("> Render Light3D " + itos(i));
				if (_light_instance_update_shadow(ins, p_camera_data->main_transform, p_camera_data->main_projection, p_camera_data->is_orthogonal, p_camera_data->vaspect, p_shadow_atlas, scenario, p_screen_mesh_lod_threshold, p_visible_layers)) {
					light->make_shadow_dirty();
				}
				RENDER_TIMESTAMP("< Render Light3D " + itos(i));
			} else {
				if (redraw) {
					light->make_shadow_dirty();
				}
			}
		}

		// FellowEngine shadows/positional_update_budget (decision 0380): the lights that must be drawn (a new place in the
		// atlas, or waited max_wait renders), then the largest on screen times the renders waited, up to the budget, drawn in
		// the order stock would have drawn them; the others keep their shadow and are dirty again (asked for next render).
		if (!fellow_budget_lights.is_empty()) {
			LocalVector<uint32_t> rank;
			rank.resize(fellow_budget_lights.size());
			for (uint32_t k = 0; k < rank.size(); k++) {
				rank[k] = k;
			}
			const FellowBudgetLight *bls = fellow_budget_lights.ptr();
			struct ByPriority {
				const FellowBudgetLight *b = nullptr;
				bool operator()(uint32_t p_a, uint32_t p_b) const {
					if (b[p_a].must != b[p_b].must) {
						return b[p_a].must;
					}
					if (b[p_a].score != b[p_b].score) {
						return b[p_a].score > b[p_b].score;
					}
					return b[p_a].order < b[p_b].order;
				}
			};
			SortArray<uint32_t, ByPriority> sorter;
			sorter.compare.b = bls;
			sorter.sort(rank.ptr(), rank.size());
			LocalVector<uint8_t> chosen;
			chosen.resize_initialized(fellow_budget_lights.size());
			const uint32_t budget = uint32_t(Fellow::positional_update_budget());
			for (uint32_t k = 0; k < rank.size(); k++) {
				if (k < budget || bls[rank[k]].must) {
					chosen[rank[k]] = 1;
				}
			}
			Fellow::PositionalShadowCacheStats &ps = Fellow::positional_shadow_cache_stats();
			for (uint32_t k = 0; k < fellow_budget_lights.size(); k++) {
				Instance *ins = bls[k].ins;
				InstanceLightData *light = static_cast<InstanceLightData *>(ins->base_data);
				if (chosen[k] && max_shadows_used < MAX_UPDATE_SHADOWS) {
					light->fellow_shadow_wait = 0;
					ps.budget_drawn.increment();
					if (bls[k].new_place) {
						ps.budget_new_place.increment();
					} else if (bls[k].must) {
						ps.budget_forced.increment();
					}
					if (_light_instance_update_shadow(ins, p_camera_data->main_transform, p_camera_data->main_projection, p_camera_data->is_orthogonal, p_camera_data->vaspect, p_shadow_atlas, scenario, p_screen_mesh_lod_threshold, p_visible_layers)) {
						light->make_shadow_dirty();
					}
				} else {
					light->fellow_shadow_wait++;
					ps.budget_deferred.increment();
					light->make_shadow_dirty();
				}
			}
			fellow_budget_lights.clear();
		}
	}

	//render SDFGI

	{
		// Q: Should this whole block be skipped if we're rendering our reflection probe?

		sdfgi_update_data.update_static = false;

		if (cull.sdfgi.region_count > 0) {
			//update regions
			for (uint32_t i = 0; i < cull.sdfgi.region_count; i++) {
				render_sdfgi_data[i].instances.merge_unordered(scene_cull_result.sdfgi_region_geometry_instances[i]);
				render_sdfgi_data[i].region = i;
			}
			//check if static lights were culled
			bool static_lights_culled = false;
			for (uint32_t i = 0; i < cull.sdfgi.cascade_light_count; i++) {
				if (scene_cull_result.sdfgi_cascade_lights[i].size()) {
					static_lights_culled = true;
					break;
				}
			}

			if (static_lights_culled) {
				sdfgi_update_data.static_cascade_count = cull.sdfgi.cascade_light_count;
				sdfgi_update_data.static_cascade_indices = cull.sdfgi.cascade_light_index;
				sdfgi_update_data.static_positional_lights = scene_cull_result.sdfgi_cascade_lights;
				sdfgi_update_data.update_static = true;
			}
		}

		if (p_reflection_probe.is_null()) {
			sdfgi_update_data.directional_lights = &directional_lights;
			sdfgi_update_data.positional_light_instances = scenario->dynamic_lights.ptr();
			sdfgi_update_data.positional_light_count = scenario->dynamic_lights.size();
		}
	}

	//append the directional lights to the lights culled
	for (int i = 0; i < directional_lights.size(); i++) {
		scene_cull_result.light_instances.push_back(directional_lights[i]);
	}

	RID camera_attributes;
	if (p_force_camera_attributes.is_valid()) {
		camera_attributes = p_force_camera_attributes;
	} else {
		camera_attributes = scenario->camera_attributes;
	}

	/* PROCESS GEOMETRY AND DRAW SCENE */

	RID occluders_tex;
	const RendererSceneRender::CameraData *prev_camera_data = p_camera_data;
	if (p_viewport.is_valid()) {
		occluders_tex = RSG::viewport->viewport_get_occluder_debug_texture(p_viewport);
		prev_camera_data = RSG::viewport->viewport_get_prev_camera_data(p_viewport);
	}

	// FellowEngine ray tracing (decision 0080): the instances near the camera, for the frame's ray tracing scene.
	scene_render->fellow_rt_instances.clear();
	scene_render->fellow_rt_masks.clear();
	const float fellow_rt_radius = p_reflection_probe.is_null() ? scene_render->fellow_raytracing_radius() : 0.0f;
	if (fellow_rt_radius > 0.0f) {
		RENDER_TIMESTAMP("FellowEngine Ray Tracing Instances");
		struct CullRayTracing {
			LocalVector<RenderGeometryInstance *> *instances;
			LocalVector<uint8_t> *masks;
			uint32_t visible_layers;
			bool missing_shadow_casters = false;
			_FORCE_INLINE_ bool operator()(void *p_data) {
				Instance *inst = (Instance *)p_data;
				if (!inst->visible || !(inst->layer_mask & visible_layers)) {
					return false;
				}
				if (inst->base_type != RSE::INSTANCE_MESH && inst->base_type != RSE::INSTANCE_MULTIMESH) {
					// Not in the scene (particles): noted when it casts shadows. MultiMesh instances the renderer adds
					// from their transforms (or notes when it cannot).
					if (inst->cast_shadows != RSE::SHADOW_CASTING_SETTING_OFF && inst->base_type == RSE::INSTANCE_PARTICLES) {
						missing_shadow_casters = true;
					}
					return false;
				}
				InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(inst->base_data);
				if (geom == nullptr || geom->geometry_instance == nullptr) {
					return false;
				}
				uint8_t mask = 0;
				if (inst->cast_shadows != RSE::SHADOW_CASTING_SETTING_SHADOWS_ONLY) {
					mask |= RendererSceneRender::FELLOW_RT_MASK_VISIBLE;
				}
				if (inst->cast_shadows != RSE::SHADOW_CASTING_SETTING_OFF && geom->can_cast_shadows) {
					mask |= RendererSceneRender::FELLOW_RT_MASK_SHADOW;
				}
				if (inst->base_type == RSE::INSTANCE_MULTIMESH) {
					mask |= RendererSceneRender::FELLOW_RT_GATHER_MULTIMESH;
				}
				instances->push_back(geom->geometry_instance);
				masks->push_back(mask);
				return false;
			}
		};
		CullRayTracing cull_rt;
		cull_rt.instances = &scene_render->fellow_rt_instances;
		cull_rt.masks = &scene_render->fellow_rt_masks;
		cull_rt.visible_layers = p_visible_layers;
		const Vector3 eye = p_camera_data->main_transform.origin;
		const Vector3 half(fellow_rt_radius, fellow_rt_radius, fellow_rt_radius);
		scenario->indexers[Scenario::INDEXER_GEOMETRY].aabb_query(AABB(eye - half, half * 2.0), cull_rt);
		scene_render->fellow_rt_missing_shadow_casters = cull_rt.missing_shadow_casters;
	}

	RENDER_TIMESTAMP("Render 3D Scene");
	scene_render->fellow_vsm_set_frame(fellow_vsm_frame.active ? &fellow_vsm_frame : nullptr);
	scene_render->fellow_vsm_local_set_frame(fellow_vsm_local_frame.active ? &fellow_vsm_local_frame : nullptr); // decision 0459
	scene_render->render_scene(p_render_buffers, p_camera_data, prev_camera_data, scene_cull_result.geometry_instances, scene_cull_result.light_instances, scene_cull_result.reflections, scene_cull_result.voxel_gi_instances, scene_cull_result.decals, scene_cull_result.lightmaps, scene_cull_result.fog_volumes, p_environment, camera_attributes, p_compositor, p_shadow_atlas, occluders_tex, p_reflection_probe.is_valid() ? RID() : scenario->reflection_atlas, p_reflection_probe, p_reflection_probe_pass, p_screen_mesh_lod_threshold, render_shadow_data, max_shadows_used, render_sdfgi_data, cull.sdfgi.region_count, p_window_output_max_value, &sdfgi_update_data, r_render_info);

	if (p_viewport.is_valid()) {
		RSG::viewport->viewport_set_prev_camera_data(p_viewport, p_camera_data);
	}

	for (uint32_t i = 0; i < max_shadows_used; i++) {
		render_shadow_data[i].instances.clear();
		render_shadow_data[i].fellow.reset();
	}
	max_shadows_used = 0;

	for (uint32_t i = 0; i < cull.sdfgi.region_count; i++) {
		render_sdfgi_data[i].instances.clear();
	}
}

RID RendererSceneCull::_render_get_environment(RID p_camera, RID p_scenario) {
	Camera *camera = camera_owner.get_or_null(p_camera);
	if (camera && scene_render->is_environment(camera->env)) {
		return camera->env;
	}

	Scenario *scenario = scenario_owner.get_or_null(p_scenario);
	if (!scenario) {
		return RID();
	}
	if (scene_render->is_environment(scenario->environment)) {
		return scenario->environment;
	}

	if (scene_render->is_environment(scenario->fallback_environment)) {
		return scenario->fallback_environment;
	}

	return RID();
}

RID RendererSceneCull::_render_get_compositor(RID p_camera, RID p_scenario) {
	Camera *camera = camera_owner.get_or_null(p_camera);
	if (camera && scene_render->is_compositor(camera->compositor)) {
		return camera->compositor;
	}

	Scenario *scenario = scenario_owner.get_or_null(p_scenario);
	if (scenario && scene_render->is_compositor(scenario->compositor)) {
		return scenario->compositor;
	}

	return RID();
}

void RendererSceneCull::render_empty_scene(const Ref<RenderSceneBuffers> &p_render_buffers, RID p_scenario, RID p_shadow_atlas, float p_window_output_max_value) {
#ifndef _3D_DISABLED
	Scenario *scenario = scenario_owner.get_or_null(p_scenario);

	RID environment;
	if (scenario->environment.is_valid()) {
		environment = scenario->environment;
	} else {
		environment = scenario->fallback_environment;
	}
	RID compositor = scenario->compositor;
	RENDER_TIMESTAMP("Render Empty 3D Scene");

	RendererSceneRender::CameraData camera_data;
	camera_data.set_camera(Transform3D(), Projection(), true, false);

	scene_render->render_scene(p_render_buffers, &camera_data, &camera_data, PagedArray<RenderGeometryInstance *>(), PagedArray<RID>(), PagedArray<RID>(), PagedArray<RID>(), PagedArray<RID>(), PagedArray<RID>(), PagedArray<RID>(), environment, RID(), compositor, p_shadow_atlas, RID(), scenario->reflection_atlas, RID(), 0, 0, nullptr, 0, nullptr, 0, p_window_output_max_value, nullptr);
#endif
}

bool RendererSceneCull::_render_reflection_probe_step(Instance *p_instance, int p_step) {
	InstanceReflectionProbeData *reflection_probe = static_cast<InstanceReflectionProbeData *>(p_instance->base_data);
	Scenario *scenario = p_instance->scenario;
	ERR_FAIL_NULL_V(scenario, true);

	RenderingServerDefault::redraw_request(); //update, so it updates in editor

	if (p_step == 0) {
		if (!RSG::light_storage->reflection_probe_instance_begin_render(reflection_probe->instance, scenario->reflection_atlas)) {
			return true; // All full, no atlas entry to render to.
		}
	} else if (!RSG::light_storage->reflection_probe_has_atlas_index(reflection_probe->instance)) {
		// We don't have an atlas to render to, just round off.
		// This is likely due to the atlas being reset.
		// If so the probe will be marked as dirty and start over.
		return true;
	}

	if (p_step == 0) {
		static const Vector3 view_normals[6] = {
			Vector3(+1, 0, 0),
			Vector3(-1, 0, 0),
			Vector3(0, +1, 0),
			Vector3(0, -1, 0),
			Vector3(0, 0, +1),
			Vector3(0, 0, -1)
		};
		static const Vector3 view_up[6] = {
			Vector3(0, -1, 0),
			Vector3(0, -1, 0),
			Vector3(0, 0, +1),
			Vector3(0, 0, -1),
			Vector3(0, -1, 0),
			Vector3(0, -1, 0)
		};

		Vector3 probe_size = RSG::light_storage->reflection_probe_get_size(p_instance->base);
		Vector3 origin_offset = RSG::light_storage->reflection_probe_get_origin_offset(p_instance->base);
		float max_distance = RSG::light_storage->reflection_probe_get_origin_max_distance(p_instance->base);
		float atlas_size = RSG::light_storage->reflection_atlas_get_size(scenario->reflection_atlas);
		float mesh_lod_threshold = RSG::light_storage->reflection_probe_get_mesh_lod_threshold(p_instance->base) / atlas_size;
		bool use_shadows = RSG::light_storage->reflection_probe_renders_shadows(p_instance->base);
		RID shadow_atlas = use_shadows ? scenario->reflection_probe_shadow_atlas : RID();
		RID environment = scenario->environment.is_valid() ? scenario->environment : scenario->fallback_environment;
		Ref<RenderSceneBuffers> render_buffers = RSG::light_storage->reflection_probe_atlas_get_render_buffers(scenario->reflection_atlas);
		for (uint32_t face = 0; face < 6; face++) {
			// Compute distance from origin offset to the actual view distance limit.
			Vector3 edge = view_normals[face] * probe_size / 2;
			float distance = Math::abs(view_normals[face].dot(edge) - view_normals[face].dot(origin_offset));
			max_distance = MAX(max_distance, distance);

			// Render cubemap side.
			Projection cm;
			cm.set_perspective(90, 1, 0.01, max_distance);

			Transform3D local_view;
			local_view.set_look_at(origin_offset, origin_offset + view_normals[face], view_up[face]);

			RendererSceneRender::CameraData camera_data;
			Transform3D xform = p_instance->transform * local_view;
			camera_data.set_camera(xform, cm, false, false);

			RENDER_TIMESTAMP("Render ReflectionProbe, Face " + itos(face));
			_render_scene(&camera_data, render_buffers, environment, RID(), RID(), RSG::light_storage->reflection_probe_get_cull_mask(p_instance->base), p_instance->scenario->self, RID(), shadow_atlas, reflection_probe->instance, face, mesh_lod_threshold, use_shadows);
		}

		RSG::light_storage->reflection_probe_instance_end_render(reflection_probe->instance, scenario->reflection_atlas);
	} else {
		// Do roughness postprocess step until it believes it's done.
		RENDER_TIMESTAMP("Post-Process ReflectionProbe, Step " + itos(p_step));
		return RSG::light_storage->reflection_probe_instance_postprocess_step(reflection_probe->instance);
	}

	return false;
}

void RendererSceneCull::render_probes() {
	/* REFLECTION PROBES */

	SelfList<InstanceReflectionProbeData> *ref_probe = reflection_probe_render_list.first();
	Vector<SelfList<InstanceReflectionProbeData> *> done_list;

	bool busy = false;

	if (ref_probe) {
		RENDER_TIMESTAMP("Render ReflectionProbes");

		while (ref_probe) {
			SelfList<InstanceReflectionProbeData> *next = ref_probe->next();
			RID base = ref_probe->self()->owner->base;

			switch (RSG::light_storage->reflection_probe_get_update_mode(base)) {
				case RSE::REFLECTION_PROBE_UPDATE_ONCE: {
					if (busy) { // Already rendering something.
						break;
					}

					bool done = _render_reflection_probe_step(ref_probe->self()->owner, ref_probe->self()->render_step);
					if (done) {
						done_list.push_back(ref_probe);
					} else {
						ref_probe->self()->render_step++;
					}

					busy = true; // Do not render another one of this kind.
				} break;
				case RSE::REFLECTION_PROBE_UPDATE_ALWAYS: {
					int step = 0;
					bool done = false;
					while (!done) {
						done = _render_reflection_probe_step(ref_probe->self()->owner, step);
						step++;
					}

					done_list.push_back(ref_probe);
				} break;
			}

			ref_probe = next;
		}

		// Now remove from our list
		for (SelfList<InstanceReflectionProbeData> *rp : done_list) {
			reflection_probe_render_list.remove(rp);
		}
	}

	/* VOXEL GIS */

	SelfList<InstanceVoxelGIData> *voxel_gi = voxel_gi_update_list.first();

	if (voxel_gi) {
		RENDER_TIMESTAMP("Render VoxelGI");
	}

	while (voxel_gi) {
		SelfList<InstanceVoxelGIData> *next = voxel_gi->next();

		InstanceVoxelGIData *probe = voxel_gi->self();
		//Instance *instance_probe = probe->owner;

		//check if probe must be setup, but don't do if on the lighting thread

		bool cache_dirty = false;
		int cache_count = 0;
		{
			int light_cache_size = probe->light_cache.size();
			const InstanceVoxelGIData::LightCache *caches = probe->light_cache.ptr();
			const RID *instance_caches = probe->light_instances.ptr();

			int idx = 0; //must count visible lights
			for (Instance *E : probe->lights) {
				Instance *instance = E;
				InstanceLightData *instance_light = (InstanceLightData *)instance->base_data;
				if (!instance->visible) {
					continue;
				}
				if (cache_dirty) {
					//do nothing, since idx must count all visible lights anyway
				} else if (idx >= light_cache_size) {
					cache_dirty = true;
				} else {
					const InstanceVoxelGIData::LightCache *cache = &caches[idx];

					if (
							instance_caches[idx] != instance_light->instance ||
							cache->has_shadow != RSG::light_storage->light_has_shadow(instance->base) ||
							cache->type != RSG::light_storage->light_get_type(instance->base) ||
							cache->transform != instance->transform ||
							cache->color != RSG::light_storage->light_get_color(instance->base) ||
							cache->energy != RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_ENERGY) ||
							cache->intensity != RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_INTENSITY) ||
							cache->bake_energy != RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_INDIRECT_ENERGY) ||
							cache->radius != RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_RANGE) ||
							cache->attenuation != RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_ATTENUATION) ||
							cache->spot_angle != RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_SPOT_ANGLE) ||
							cache->spot_attenuation != RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_SPOT_ATTENUATION) ||
							cache->area_size != RSG::light_storage->light_area_get_size(instance->base) ||
							cache->area_normalize_energy != RSG::light_storage->light_area_get_normalize_energy(instance->base) ||
							cache->area_texture != RSG::light_storage->light_area_get_texture(instance->base)) {
						cache_dirty = true;
					}
				}

				idx++;
			}

			for (const Instance *instance : probe->owner->scenario->directional_lights) {
				InstanceLightData *instance_light = (InstanceLightData *)instance->base_data;
				if (!instance->visible) {
					continue;
				}
				if (cache_dirty) {
					//do nothing, since idx must count all visible lights anyway
				} else if (idx >= light_cache_size) {
					cache_dirty = true;
				} else {
					const InstanceVoxelGIData::LightCache *cache = &caches[idx];

					if (
							instance_caches[idx] != instance_light->instance ||
							cache->has_shadow != RSG::light_storage->light_has_shadow(instance->base) ||
							cache->type != RSG::light_storage->light_get_type(instance->base) ||
							cache->transform != instance->transform ||
							cache->color != RSG::light_storage->light_get_color(instance->base) ||
							cache->energy != RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_ENERGY) ||
							cache->intensity != RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_INTENSITY) ||
							cache->bake_energy != RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_INDIRECT_ENERGY) ||
							cache->radius != RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_RANGE) ||
							cache->attenuation != RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_ATTENUATION) ||
							cache->spot_angle != RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_SPOT_ANGLE) ||
							cache->spot_attenuation != RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_SPOT_ATTENUATION) ||
							cache->sky_mode != RSG::light_storage->light_directional_get_sky_mode(instance->base)) {
						cache_dirty = true;
					}
				}

				idx++;
			}

			if (idx != light_cache_size) {
				cache_dirty = true;
			}

			cache_count = idx;
		}

		bool update_lights = scene_render->voxel_gi_needs_update(probe->probe_instance);

		if (cache_dirty) {
			probe->light_cache.resize(cache_count);
			probe->light_instances.resize(cache_count);

			if (cache_count) {
				InstanceVoxelGIData::LightCache *caches = probe->light_cache.ptrw();
				RID *instance_caches = probe->light_instances.ptrw();

				int idx = 0; //must count visible lights
				for (Instance *E : probe->lights) {
					Instance *instance = E;
					InstanceLightData *instance_light = (InstanceLightData *)instance->base_data;
					if (!instance->visible) {
						continue;
					}

					InstanceVoxelGIData::LightCache *cache = &caches[idx];

					instance_caches[idx] = instance_light->instance;
					cache->has_shadow = RSG::light_storage->light_has_shadow(instance->base);
					cache->type = RSG::light_storage->light_get_type(instance->base);
					cache->transform = instance->transform;
					cache->color = RSG::light_storage->light_get_color(instance->base);
					cache->energy = RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_ENERGY);
					cache->intensity = RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_INTENSITY);
					cache->bake_energy = RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_INDIRECT_ENERGY);
					cache->radius = RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_RANGE);
					cache->attenuation = RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_ATTENUATION);
					cache->spot_angle = RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_SPOT_ANGLE);
					cache->spot_attenuation = RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_SPOT_ATTENUATION);
					cache->area_size = RSG::light_storage->light_area_get_size(instance->base);
					cache->area_normalize_energy = RSG::light_storage->light_area_get_normalize_energy(instance->base);
					cache->area_texture = RSG::light_storage->light_area_get_texture(instance->base);
					idx++;
				}
				for (const Instance *instance : probe->owner->scenario->directional_lights) {
					InstanceLightData *instance_light = (InstanceLightData *)instance->base_data;
					if (!instance->visible) {
						continue;
					}

					InstanceVoxelGIData::LightCache *cache = &caches[idx];

					instance_caches[idx] = instance_light->instance;
					cache->has_shadow = RSG::light_storage->light_has_shadow(instance->base);
					cache->type = RSG::light_storage->light_get_type(instance->base);
					cache->transform = instance->transform;
					cache->color = RSG::light_storage->light_get_color(instance->base);
					cache->energy = RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_ENERGY);
					cache->intensity = RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_INTENSITY);
					cache->bake_energy = RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_INDIRECT_ENERGY);
					cache->radius = RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_RANGE);
					cache->attenuation = RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_ATTENUATION);
					cache->spot_angle = RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_SPOT_ANGLE);
					cache->spot_attenuation = RSG::light_storage->light_get_param(instance->base, RSE::LIGHT_PARAM_SPOT_ATTENUATION);
					cache->sky_mode = RSG::light_storage->light_directional_get_sky_mode(instance->base);

					idx++;
				}
			}

			update_lights = true;
		}

		scene_cull_result.geometry_instances.clear();

		RID instance_pair_buffer[MAX_INSTANCE_PAIRS];

		for (Instance *E : probe->dynamic_geometries) {
			Instance *ins = E;
			if (!ins->visible) {
				continue;
			}
			InstanceGeometryData *geom = (InstanceGeometryData *)ins->base_data;

			if (ins->scenario && ins->array_index >= 0 && (ins->scenario->instance_data[ins->array_index].flags & InstanceData::FLAG_GEOM_VOXEL_GI_DIRTY)) {
				uint32_t idx = 0;
				for (const Instance *F : geom->voxel_gi_instances) {
					InstanceVoxelGIData *voxel_gi2 = static_cast<InstanceVoxelGIData *>(F->base_data);

					instance_pair_buffer[idx++] = voxel_gi2->probe_instance;
					if (idx == MAX_INSTANCE_PAIRS) {
						break;
					}
				}

				ERR_FAIL_NULL(geom->geometry_instance);
				geom->geometry_instance->pair_voxel_gi_instances(instance_pair_buffer, idx);

				ins->scenario->instance_data[ins->array_index].flags &= ~InstanceData::FLAG_GEOM_VOXEL_GI_DIRTY;
			}

			ERR_FAIL_NULL(geom->geometry_instance);
			scene_cull_result.geometry_instances.push_back(geom->geometry_instance);
		}

		scene_render->voxel_gi_update(probe->probe_instance, update_lights, probe->light_instances, scene_cull_result.geometry_instances);

		voxel_gi_update_list.remove(voxel_gi);

		voxel_gi = next;
	}
}

void RendererSceneCull::render_particle_colliders() {
	while (heightfield_particle_colliders_update_list.begin()) {
		Instance *hfpc = *heightfield_particle_colliders_update_list.begin();

		if (hfpc->scenario && hfpc->base_type == RSE::INSTANCE_PARTICLES_COLLISION && RSG::particles_storage->particles_collision_is_heightfield(hfpc->base)) {
			//update heightfield
			instance_cull_result.clear();
			scene_cull_result.geometry_instances.clear();

			struct CullAABB {
				PagedArray<Instance *> *result;
				uint32_t heightfield_mask;
				_FORCE_INLINE_ bool operator()(void *p_data) {
					Instance *p_instance = (Instance *)p_data;
					if (p_instance->layer_mask & heightfield_mask) {
						result->push_back(p_instance);
					}
					return false;
				}
			};

			CullAABB cull_aabb;
			cull_aabb.result = &instance_cull_result;
			cull_aabb.heightfield_mask = RSG::particles_storage->particles_collision_get_height_field_mask(hfpc->base);
			hfpc->scenario->indexers[Scenario::INDEXER_GEOMETRY].aabb_query(hfpc->transformed_aabb, cull_aabb);
			hfpc->scenario->indexers[Scenario::INDEXER_VOLUMES].aabb_query(hfpc->transformed_aabb, cull_aabb);

			for (int i = 0; i < (int)instance_cull_result.size(); i++) {
				Instance *instance = instance_cull_result[i];
				if (!instance || !((1 << instance->base_type) & (RSE::INSTANCE_GEOMETRY_MASK & (~(1 << RSE::INSTANCE_PARTICLES))))) { //all but particles to avoid self collision
					continue;
				}
				InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(instance->base_data);
				ERR_FAIL_NULL(geom->geometry_instance);
				scene_cull_result.geometry_instances.push_back(geom->geometry_instance);
			}

			scene_render->render_particle_collider_heightfield(hfpc->base, hfpc->transform, scene_cull_result.geometry_instances);
		}
		heightfield_particle_colliders_update_list.remove(heightfield_particle_colliders_update_list.begin());
	}
}

void RendererSceneCull::_update_dirty_instance(Instance *p_instance) const {
	if (p_instance->update_aabb) {
		_update_instance_aabb(p_instance);
	}

	if (p_instance->update_dependencies) {
		p_instance->dependency_tracker.update_begin();

		if (p_instance->base.is_valid()) {
			RSG::utilities->base_update_dependency(p_instance->base, &p_instance->dependency_tracker);
		}

		if (p_instance->material_override.is_valid()) {
			RSG::material_storage->material_update_dependency(p_instance->material_override, &p_instance->dependency_tracker);
		}

		if (p_instance->material_overlay.is_valid()) {
			RSG::material_storage->material_update_dependency(p_instance->material_overlay, &p_instance->dependency_tracker);
		}

		if (p_instance->base_type == RSE::INSTANCE_MESH) {
			//remove materials no longer used and un-own them

			int new_mat_count = RSG::mesh_storage->mesh_get_surface_count(p_instance->base);
			p_instance->materials.resize(new_mat_count);

			_instance_update_mesh_instance(p_instance);
		}

		if (p_instance->base_type == RSE::INSTANCE_PARTICLES) {
			// update the process material dependency

			RID particle_material = RSG::particles_storage->particles_get_process_material(p_instance->base);
			if (particle_material.is_valid()) {
				RSG::material_storage->material_update_dependency(particle_material, &p_instance->dependency_tracker);
			}
		}

		if ((1 << p_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) {
			InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(p_instance->base_data);

			bool can_cast_shadows = true;
			bool is_animated = false;

			p_instance->instance_uniforms.materials_start();

			if (p_instance->cast_shadows == RSE::SHADOW_CASTING_SETTING_OFF) {
				can_cast_shadows = false;
			}

			if (p_instance->material_override.is_valid()) {
				if (!RSG::material_storage->material_casts_shadows(p_instance->material_override)) {
					can_cast_shadows = false;
				}
				is_animated = RSG::material_storage->material_is_animated(p_instance->material_override);
				p_instance->instance_uniforms.materials_append(p_instance->material_override);
			} else {
				if (p_instance->base_type == RSE::INSTANCE_MESH) {
					RID mesh = p_instance->base;

					if (mesh.is_valid()) {
						bool cast_shadows = false;

						for (int i = 0; i < p_instance->materials.size(); i++) {
							RID mat = p_instance->materials[i].is_valid() ? p_instance->materials[i] : RSG::mesh_storage->mesh_surface_get_material(mesh, i);

							if (!mat.is_valid()) {
								cast_shadows = true;
							} else {
								if (RSG::material_storage->material_casts_shadows(mat)) {
									cast_shadows = true;
								}

								if (RSG::material_storage->material_is_animated(mat)) {
									is_animated = true;
								}

								p_instance->instance_uniforms.materials_append(mat);

								RSG::material_storage->material_update_dependency(mat, &p_instance->dependency_tracker);
							}
						}

						if (!cast_shadows) {
							can_cast_shadows = false;
						}
					}

				} else if (p_instance->base_type == RSE::INSTANCE_MULTIMESH) {
					RID mesh = RSG::mesh_storage->multimesh_get_mesh(p_instance->base);
					if (mesh.is_valid()) {
						bool cast_shadows = false;

						int sc = RSG::mesh_storage->mesh_get_surface_count(mesh);
						for (int i = 0; i < sc; i++) {
							RID mat = RSG::mesh_storage->mesh_surface_get_material(mesh, i);

							if (!mat.is_valid()) {
								cast_shadows = true;

							} else {
								if (RSG::material_storage->material_casts_shadows(mat)) {
									cast_shadows = true;
								}
								if (RSG::material_storage->material_is_animated(mat)) {
									is_animated = true;
								}

								p_instance->instance_uniforms.materials_append(mat);

								RSG::material_storage->material_update_dependency(mat, &p_instance->dependency_tracker);
							}
						}

						if (!cast_shadows) {
							can_cast_shadows = false;
						}

						RSG::utilities->base_update_dependency(mesh, &p_instance->dependency_tracker);
					}
				} else if (p_instance->base_type == RSE::INSTANCE_PARTICLES) {
					bool cast_shadows = false;

					int dp = RSG::particles_storage->particles_get_draw_passes(p_instance->base);

					for (int i = 0; i < dp; i++) {
						RID mesh = RSG::particles_storage->particles_get_draw_pass_mesh(p_instance->base, i);
						if (!mesh.is_valid()) {
							continue;
						}

						int sc = RSG::mesh_storage->mesh_get_surface_count(mesh);
						for (int j = 0; j < sc; j++) {
							RID mat = RSG::mesh_storage->mesh_surface_get_material(mesh, j);

							if (!mat.is_valid()) {
								cast_shadows = true;
							} else {
								if (RSG::material_storage->material_casts_shadows(mat)) {
									cast_shadows = true;
								}

								if (RSG::material_storage->material_is_animated(mat)) {
									is_animated = true;
								}

								p_instance->instance_uniforms.materials_append(mat);

								RSG::material_storage->material_update_dependency(mat, &p_instance->dependency_tracker);
							}
						}
					}

					if (!cast_shadows) {
						can_cast_shadows = false;
					}
				}
			}

			if (p_instance->material_overlay.is_valid()) {
				can_cast_shadows = can_cast_shadows && RSG::material_storage->material_casts_shadows(p_instance->material_overlay);
				is_animated = is_animated || RSG::material_storage->material_is_animated(p_instance->material_overlay);
				p_instance->instance_uniforms.materials_append(p_instance->material_overlay);
			}

			if (can_cast_shadows != geom->can_cast_shadows) {
				//ability to cast shadows change, let lights now
				for (const Instance *E : geom->lights) {
					InstanceLightData *light = static_cast<InstanceLightData *>(E->base_data);
					light->make_shadow_dirty();
				}

				geom->can_cast_shadows = can_cast_shadows;
			}

			geom->material_is_animated = is_animated;

			// FellowEngine directional shadow cache: the shadow may only be cached if it depends on nothing but the
			// instance's transform, mesh and material state (all of which update the instance when they change).
			{
				bool cacheable = (p_instance->base_type == RSE::INSTANCE_MESH || p_instance->base_type == RSE::INSTANCE_MULTIMESH) && !p_instance->mesh_instance.is_valid() && !is_animated;
				bool cacheable_far = cacheable;
				auto check = [&](RID p_mat) {
					if (cacheable && p_mat.is_valid() && !RSG::material_storage->material_fellow_shadow_cacheable(p_mat)) {
						cacheable = false;
					}
					if (cacheable_far && p_mat.is_valid() && !RSG::material_storage->material_fellow_shadow_cacheable_far(p_mat)) {
						cacheable_far = false;
					}
				};
				if (cacheable_far) {
					if (p_instance->material_override.is_valid()) {
						check(p_instance->material_override);
					} else if (p_instance->base_type == RSE::INSTANCE_MESH && p_instance->base.is_valid()) {
						for (int i = 0; i < p_instance->materials.size(); i++) {
							check(p_instance->materials[i].is_valid() ? p_instance->materials[i] : RSG::mesh_storage->mesh_surface_get_material(p_instance->base, i));
						}
					} else if (p_instance->base_type == RSE::INSTANCE_MULTIMESH) {
						RID mesh = RSG::mesh_storage->multimesh_get_mesh(p_instance->base);
						if (mesh.is_valid()) {
							int sc = RSG::mesh_storage->mesh_get_surface_count(mesh);
							for (int i = 0; i < sc; i++) {
								check(RSG::mesh_storage->mesh_surface_get_material(mesh, i));
							}
						}
					}
					check(p_instance->material_overlay);
				}
				geom->fellow_shadow_cacheable = cacheable;
				geom->fellow_shadow_cacheable_far = cacheable_far;
				_fellow_vsm_sync_instance_data(p_instance); // decision 0396
			}

			if (p_instance->instance_uniforms.materials_finish(p_instance->self)) {
				geom->geometry_instance->set_instance_shader_uniforms_offset(p_instance->instance_uniforms.location());
			}
		}

		if (p_instance->skeleton.is_valid()) {
			RSG::mesh_storage->skeleton_update_dependency(p_instance->skeleton, &p_instance->dependency_tracker);
		}

		p_instance->dependency_tracker.update_end();

		if ((1 << p_instance->base_type) & RSE::INSTANCE_GEOMETRY_MASK) {
			InstanceGeometryData *geom = static_cast<InstanceGeometryData *>(p_instance->base_data);
			ERR_FAIL_NULL(geom->geometry_instance);
			geom->geometry_instance->set_surface_materials(p_instance->materials);
		}
	}

	_instance_update_list.remove(&p_instance->update_item);

	_update_instance(p_instance);

	p_instance->teleported = false;
	p_instance->update_aabb = false;
	p_instance->update_dependencies = false;
}

void RendererSceneCull::update_dirty_instances() const {
	while (_instance_update_list.first()) {
		_update_dirty_instance(_instance_update_list.first()->self());
	}

	// Update dirty resources after dirty instances as instance updates may affect resources.
	RSG::utilities->update_dirty_resources();
}

void RendererSceneCull::update() {
	//optimize bvhs

	const bool fellow_markers = Fellow::list_markers(); // FellowEngine profiling: the parts of the scene update
	if (fellow_markers) {
		RENDER_TIMESTAMP("FellowEngine Scene BVH Optimize");
	}
	uint32_t rid_count = scenario_owner.get_rid_count();
	RID *rids = (RID *)alloca(sizeof(RID) * rid_count);
	scenario_owner.fill_owned_buffer(rids);
	for (uint32_t i = 0; i < rid_count; i++) {
		Scenario *s = scenario_owner.get_or_null(rids[i]);
		s->indexers[Scenario::INDEXER_GEOMETRY].optimize_incremental(indexer_update_iterations);
		s->indexers[Scenario::INDEXER_VOLUMES].optimize_incremental(indexer_update_iterations);
	}
	if (fellow_markers) {
		RENDER_TIMESTAMP("FellowEngine Scene Render Update");
	}
	scene_render->update();
	if (fellow_markers) {
		RENDER_TIMESTAMP("FellowEngine Dirty Instances");
	}
	fellow_in_scene_update = true; // decision 0397
	update_dirty_instances();
	fellow_in_scene_update = false;
	if (fellow_markers) {
		RENDER_TIMESTAMP("FellowEngine Particle Colliders");
	}
	render_particle_colliders();
}

bool RendererSceneCull::free(RID p_rid) {
	if (p_rid.is_null()) {
		return true;
	}

	if (scene_render->free(p_rid)) {
		return true;
	}

	if (camera_owner.owns(p_rid)) {
		camera_owner.free(p_rid);

	} else if (scenario_owner.owns(p_rid)) {
		Scenario *scenario = scenario_owner.get_or_null(p_rid);

		while (scenario->instances.first()) {
			instance_set_scenario(scenario->instances.first()->self()->self, RID());
		}
		scenario->instance_aabbs.reset();
		scenario->instance_data.reset();
		scenario->instance_visibility.reset();

		RSG::light_storage->shadow_atlas_free(scenario->reflection_probe_shadow_atlas);
		RSG::light_storage->reflection_atlas_free(scenario->reflection_atlas);
		scenario_owner.free(p_rid);
		RendererSceneOcclusionCull::get_singleton()->remove_scenario(p_rid);

	} else if (RendererSceneOcclusionCull::get_singleton() && RendererSceneOcclusionCull::get_singleton()->is_occluder(p_rid)) {
		RendererSceneOcclusionCull::get_singleton()->free_occluder(p_rid);
	} else if (instance_owner.owns(p_rid)) {
		// delete the instance

		update_dirty_instances();

		Instance *instance = instance_owner.get_or_null(p_rid);

		instance_geometry_set_lightmap(p_rid, RID(), Rect2(), 0);
		instance_set_scenario(p_rid, RID());
		instance_set_base(p_rid, RID());
		instance_geometry_set_material_override(p_rid, RID());
		instance_geometry_set_material_overlay(p_rid, RID());
		instance_attach_skeleton(p_rid, RID());

		instance->instance_uniforms.free(instance->self);
		update_dirty_instances(); //in case something changed this

		instance_owner.free(p_rid);
	} else {
		return false;
	}

	return true;
}

TypedArray<Image> RendererSceneCull::bake_render_uv2(RID p_base, const TypedArray<RID> &p_material_overrides, const Size2i &p_image_size) {
	return scene_render->bake_render_uv2(p_base, p_material_overrides, p_image_size);
}

PackedByteArray RendererSceneCull::bake_render_area_light_atlas(const TypedArray<RID> &p_area_light_textures, const TypedArray<Rect2> &p_area_light_atlas_texture_rects, const Size2i &p_size, int p_mipmaps) {
	return scene_render->bake_render_area_light_atlas(p_area_light_textures, p_area_light_atlas_texture_rects, p_size, p_mipmaps);
}

void RendererSceneCull::update_visibility_notifiers() {
	SelfList<InstanceVisibilityNotifierData> *E = visible_notifier_list.first();
	while (E) {
		SelfList<InstanceVisibilityNotifierData> *N = E->next();

		InstanceVisibilityNotifierData *visibility_notifier = E->self();
		if (visibility_notifier->just_visible) {
			visibility_notifier->just_visible = false;

			RSG::utilities->visibility_notifier_call(visibility_notifier->base, true, RSG::threaded);
		} else {
			if (visibility_notifier->visible_in_frame != RSG::rasterizer->get_frame_number()) {
				visible_notifier_list.remove(E);

				RSG::utilities->visibility_notifier_call(visibility_notifier->base, false, RSG::threaded);
			}
		}

		E = N;
	}
}

/*******************************/
/* Passthrough to Scene Render */
/*******************************/

/* ENVIRONMENT API */

RendererSceneCull *RendererSceneCull::singleton = nullptr;

void RendererSceneCull::set_scene_render(RendererSceneRender *p_scene_render) {
	scene_render = p_scene_render;
	geometry_instance_pair_mask = scene_render->geometry_instance_get_pair_mask();
}

/* INTERPOLATION API */

void RendererSceneCull::update_interpolation_tick(bool p_process) {
	// MultiMesh: Update interpolation in storage.
	RSG::mesh_storage->update_interpolation_tick(p_process);
}

void RendererSceneCull::update_interpolation_frame(bool p_process) {
	// MultiMesh: Update interpolation in storage.
	RSG::mesh_storage->update_interpolation_frame(p_process);
}

void RendererSceneCull::set_physics_interpolation_enabled(bool p_enabled) {
	_interpolation_data.interpolation_enabled = p_enabled;
}

RendererSceneCull::RendererSceneCull() {
	fellow_cull_parallel = FellowParallelFor::shared_acquire();
	render_pass = 1;
	singleton = this;

	instance_cull_result.set_page_pool(&instance_cull_page_pool);
	instance_shadow_cull_result.set_page_pool(&instance_cull_page_pool);

	for (uint32_t i = 0; i < MAX_UPDATE_SHADOWS; i++) {
		render_shadow_data[i].instances.set_page_pool(&geometry_instance_cull_page_pool);
		render_shadow_data[i].fellow.cache_instances.set_page_pool(&geometry_instance_cull_page_pool);
	}
	for (uint32_t i = 0; i < SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE; i++) {
		render_sdfgi_data[i].instances.set_page_pool(&geometry_instance_cull_page_pool);
	}

	scene_cull_result.init(&rid_cull_page_pool, &geometry_instance_cull_page_pool, &instance_cull_page_pool);
	scene_cull_result_threads.resize(WorkerThreadPool::get_singleton()->get_thread_count());
	for (InstanceCullResult &thread : scene_cull_result_threads) {
		thread.init(&rid_cull_page_pool, &geometry_instance_cull_page_pool, &instance_cull_page_pool);
	}

	indexer_update_iterations = GLOBAL_GET("rendering/limits/spatial_indexer/update_iterations_per_frame");
	thread_cull_threshold = GLOBAL_GET("rendering/limits/spatial_indexer/threaded_cull_minimum_instances");
	thread_cull_threshold = MAX(thread_cull_threshold, (uint32_t)WorkerThreadPool::get_singleton()->get_thread_count()); //make sure there is at least one thread per CPU
	RendererSceneOcclusionCull::HZBuffer::occlusion_jitter_enabled = GLOBAL_GET("rendering/occlusion_culling/jitter_projection");

	dummy_occlusion_culling = memnew(RendererSceneOcclusionCull);

	light_culler = memnew(RenderingLightCuller);

	bool tighter_caster_culling = GLOBAL_DEF("rendering/lights_and_shadows/tighter_shadow_caster_culling", true);
	light_culler->set_caster_culling_active(tighter_caster_culling);
	light_culler->set_light_culling_active(tighter_caster_culling);
	fellow_tighter_caster_culling = tighter_caster_culling;
}

RendererSceneCull::~RendererSceneCull() {
	while (!fellow_vsm_states.is_empty()) {
		_fellow_vsm_free(fellow_vsm_states.begin()->key);
	}
	while (!fellow_vsm_local_states.is_empty()) {
		_fellow_vsm_local_free(fellow_vsm_local_states.begin()->key); // decision 0459
	}
	FellowParallelFor::shared_release();
	fellow_cull_parallel = nullptr;
	instance_cull_result.reset();
	instance_shadow_cull_result.reset();

	for (uint32_t i = 0; i < MAX_UPDATE_SHADOWS; i++) {
		render_shadow_data[i].instances.reset();
		render_shadow_data[i].fellow.cache_instances.reset();
	}
	for (uint32_t i = 0; i < SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE; i++) {
		render_sdfgi_data[i].instances.reset();
	}

	scene_cull_result.reset();
	for (InstanceCullResult &thread : scene_cull_result_threads) {
		thread.reset();
	}
	scene_cull_result_threads.clear();
	for (InstanceCullResult &range : fellow_cull_ranges) {
		range.reset();
	}
	fellow_cull_ranges.clear();

	if (dummy_occlusion_culling) {
		memdelete(dummy_occlusion_culling);
	}

	if (light_culler) {
		memdelete(light_culler);
		light_culler = nullptr;
	}
}
