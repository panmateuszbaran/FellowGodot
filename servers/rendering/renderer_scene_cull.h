/**************************************************************************/
/*  renderer_scene_cull.h                                                 */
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

#pragma once

#include "core/math/dynamic_bvh.h"
#include "core/math/transform_interpolator.h"
#include "core/templates/bin_sorted_array.h"
#include "core/templates/local_vector.h"
#include "core/templates/paged_allocator.h"
#include "core/templates/paged_array.h"
#include "core/templates/pass_func.h"
#include "core/templates/rid_owner.h"
#include "core/templates/self_list.h"
#include "servers/rendering/fellow_parallel.h"
#include "servers/rendering/fellow_settings.h"
#include "servers/rendering/fellow_virtual_shadow.h"
#include "servers/rendering/instance_uniforms.h"
#include "servers/rendering/renderer_scene_occlusion_cull.h"
#include "servers/rendering/renderer_scene_render.h"
#include "servers/rendering/rendering_method.h"
#include "servers/rendering/rendering_server_globals.h"
#include "servers/rendering/rendering_server_types.h"
#include "servers/rendering/storage/utilities.h"

class RenderingLightCuller;

class RendererSceneCull : public RenderingMethod {
public:
	RendererSceneRender *scene_render = nullptr;

	enum {
		SDFGI_MAX_CASCADES = 8,
		SDFGI_MAX_REGIONS_PER_CASCADE = 3,
		MAX_INSTANCE_PAIRS = 32,
		MAX_UPDATE_SHADOWS = 512
	};

	uint64_t render_pass;

	static RendererSceneCull *singleton;

	/* EVENT QUEUING */

	void tick();
	void pre_draw(bool p_will_draw);

	/* CAMERA API */

	struct Camera {
		enum Type {
			PERSPECTIVE,
			ORTHOGONAL,
			FRUSTUM
		};
		Type type;
		float fov;
		float znear, zfar;
		float size;
		Vector2 offset;
		uint32_t visible_layers;
		bool vaspect;
		RID env;
		RID attributes;
		RID compositor;

		Transform3D transform;

		Camera() {
			visible_layers = 0xFFFFFFFF;
			fov = 75;
			type = PERSPECTIVE;
			znear = 0.05;
			zfar = 4000;
			size = 1.0;
			offset = Vector2();
			vaspect = false;
		}
	};

	mutable RID_Owner<Camera, true> camera_owner;

	virtual RID camera_allocate();
	virtual void camera_initialize(RID p_rid);

	virtual void camera_set_perspective(RID p_camera, float p_fovy_degrees, float p_z_near, float p_z_far);
	virtual void camera_set_orthogonal(RID p_camera, float p_size, float p_z_near, float p_z_far);
	virtual void camera_set_frustum(RID p_camera, float p_size, Vector2 p_offset, float p_z_near, float p_z_far);
	virtual void camera_set_transform(RID p_camera, const Transform3D &p_transform);
	virtual void camera_set_cull_mask(RID p_camera, uint32_t p_layers);
	virtual void camera_set_environment(RID p_camera, RID p_env);
	virtual void camera_set_camera_attributes(RID p_camera, RID p_attributes);
	virtual void camera_set_compositor(RID p_camera, RID p_compositor);
	virtual void camera_set_use_vertical_aspect(RID p_camera, bool p_enable);
	virtual bool is_camera(RID p_camera) const;

	/* OCCLUDER API */

	virtual RID occluder_allocate();
	virtual void occluder_initialize(RID p_occluder);
	virtual void occluder_set_mesh(RID p_occluder, const PackedVector3Array &p_vertices, const PackedInt32Array &p_indices);

	/* VISIBILITY NOTIFIER API */

	RendererSceneOcclusionCull *dummy_occlusion_culling = nullptr;

	/* SCENARIO API */

	struct Instance;

	struct PlaneSign {
		_ALWAYS_INLINE_ PlaneSign() {}
		_ALWAYS_INLINE_ PlaneSign(const Plane &p_plane) {
			if (p_plane.normal.x > 0) {
				signs[0] = 0;
			} else {
				signs[0] = 3;
			}
			if (p_plane.normal.y > 0) {
				signs[1] = 1;
			} else {
				signs[1] = 4;
			}
			if (p_plane.normal.z > 0) {
				signs[2] = 2;
			} else {
				signs[2] = 5;
			}
		}

		uint32_t signs[3];
	};

	struct Frustum {
		Vector<Plane> planes;
		Vector<PlaneSign> plane_signs;
		const Plane *planes_ptr;
		const PlaneSign *plane_signs_ptr;
		uint32_t plane_count;

		_ALWAYS_INLINE_ Frustum() {}
		_ALWAYS_INLINE_ Frustum(const Frustum &p_frustum) {
			planes = p_frustum.planes;
			plane_signs = p_frustum.plane_signs;

			planes_ptr = planes.ptr();
			plane_signs_ptr = plane_signs.ptr();
			plane_count = p_frustum.plane_count;
		}
		_ALWAYS_INLINE_ void operator=(const Frustum &p_frustum) {
			planes = p_frustum.planes;
			plane_signs = p_frustum.plane_signs;

			planes_ptr = planes.ptr();
			plane_signs_ptr = plane_signs.ptr();
			plane_count = p_frustum.plane_count;
		}
		_ALWAYS_INLINE_ Frustum(const Vector<Plane> &p_planes) {
			planes = p_planes;
			planes_ptr = planes.ptrw();
			plane_count = planes.size();
			for (int i = 0; i < planes.size(); i++) {
				PlaneSign ps(p_planes[i]);
				plane_signs.push_back(ps);
			}

			plane_signs_ptr = plane_signs.ptr();
		}
	};

	struct InstanceBounds {
		// Efficiently store instance bounds.
		// Because bounds checking is performed first,
		// keep it separated from data.

		real_t bounds[6];
		_ALWAYS_INLINE_ InstanceBounds() {}

		_ALWAYS_INLINE_ InstanceBounds(const AABB &p_aabb) {
			bounds[0] = p_aabb.position.x;
			bounds[1] = p_aabb.position.y;
			bounds[2] = p_aabb.position.z;
			bounds[3] = p_aabb.position.x + p_aabb.size.x;
			bounds[4] = p_aabb.position.y + p_aabb.size.y;
			bounds[5] = p_aabb.position.z + p_aabb.size.z;
		}
		_ALWAYS_INLINE_ bool in_frustum(const Frustum &p_frustum) const {
			// This is not a full SAT check and the possibility of false positives exist,
			// but the tradeoff vs performance is still very good.

			for (uint32_t i = 0; i < p_frustum.plane_count; i++) {
				Vector3 min(
						bounds[p_frustum.plane_signs_ptr[i].signs[0]],
						bounds[p_frustum.plane_signs_ptr[i].signs[1]],
						bounds[p_frustum.plane_signs_ptr[i].signs[2]]);

				if (p_frustum.planes_ptr[i].distance_to(min) >= 0.0) {
					return false;
				}
			}

			return true;
		}
		_ALWAYS_INLINE_ bool in_aabb(const AABB &p_aabb) const {
			Vector3 end = p_aabb.position + p_aabb.size;

			if (bounds[0] >= end.x) {
				return false;
			}
			if (bounds[3] <= p_aabb.position.x) {
				return false;
			}
			if (bounds[1] >= end.y) {
				return false;
			}
			if (bounds[4] <= p_aabb.position.y) {
				return false;
			}
			if (bounds[2] >= end.z) {
				return false;
			}
			if (bounds[5] <= p_aabb.position.z) {
				return false;
			}

			return true;
		}
	};

	struct InstanceVisibilityNotifierData;

	struct InstanceData {
		// Store instance pointer as well as common instance processing information,
		// to make processing more cache friendly.
		enum Flags : uint32_t {
			FLAG_BASE_TYPE_MASK = 0xFF,
			FLAG_CAST_SHADOWS = (1 << 8),
			FLAG_CAST_SHADOWS_ONLY = (1 << 9),
			FLAG_REDRAW_IF_VISIBLE = (1 << 10),
			FLAG_GEOM_LIGHTING_DIRTY = (1 << 11),
			FLAG_GEOM_REFLECTION_DIRTY = (1 << 12),
			FLAG_GEOM_DECAL_DIRTY = (1 << 13),
			FLAG_GEOM_VOXEL_GI_DIRTY = (1 << 14),
			FLAG_LIGHTMAP_CAPTURE = (1 << 15),
			FLAG_USES_BAKED_LIGHT = (1 << 16),
			FLAG_USES_MESH_INSTANCE = (1 << 17),
			FLAG_REFLECTION_PROBE_DIRTY = (1 << 18),
			FLAG_IGNORE_OCCLUSION_CULLING = (1 << 19),
			FLAG_VISIBILITY_DEPENDENCY_NEEDS_CHECK = (3 << 20), // 2 bits, overlaps with the other vis. dependency flags
			FLAG_VISIBILITY_DEPENDENCY_HIDDEN_CLOSE_RANGE = (1 << 20),
			FLAG_VISIBILITY_DEPENDENCY_HIDDEN = (1 << 21),
			FLAG_VISIBILITY_DEPENDENCY_FADE_CHILDREN = (1 << 22),
			FLAG_GEOM_PROJECTOR_SOFTSHADOW_DIRTY = (1 << 23),
			FLAG_IGNORE_ALL_CULLING = (1 << 24),
			// FellowEngine automatic HLOD (decision 0122): its role in directional shadow cascades.
			FLAG_FELLOW_HLOD_PROXY = (1 << 25),
			FLAG_FELLOW_HLOD_MEMBER = (1 << 26),
			// FellowEngine (decision 0260): its shadow faded last frame (shadow maps drawn again once it stops).
			FLAG_FELLOW_SHADOW_FADED = (1 << 27),
			// FellowEngine virtual shadow maps (decision 0396): copies of what makes its shadow uncacheable (its material
			// or mesh instance, dynamic GI: Instance and InstanceGeometryData), and at a cascade's far texels.
			FLAG_FELLOW_SHADOW_NOCACHE = (1 << 28),
			FLAG_FELLOW_SHADOW_NOCACHE_FAR = (1 << 29),
		};

		uint32_t flags = 0;
		uint32_t layer_mask = 0; //for fast layer-mask discard
		RID base_rid;
		union {
			uint64_t instance_data_rid;
			RenderGeometryInstance *instance_geometry;
			InstanceVisibilityNotifierData *visibility_notifier = nullptr;
		};
		Instance *instance = nullptr;
		int32_t parent_array_index = -1;
		int32_t visibility_index = -1;
		uint32_t fellow_change_frame = 0; // decision 0396: Instance::fellow_change_frame's low bits (read without the instance)

		// Each time occlusion culling determines an instance is visible,
		// set this to occlusion_frame plus some delay.
		// Once the timeout is reached, allow the instance to be occlusion culled.
		// This creates a delay for occlusion culling, which prevents flickering
		// when jittering the raster occlusion projection.
		uint64_t occlusion_timeout = 0;
	};

	struct InstanceVisibilityData {
		uint64_t viewport_state = 0;
		int32_t array_index = -1;
		RSE::VisibilityRangeFadeMode fade_mode = RSE::VISIBILITY_RANGE_FADE_DISABLED;
		Vector3 position;
		Instance *instance = nullptr;
		float range_begin = 0.0f;
		float range_end = 0.0f;
		float range_begin_margin = 0.0f;
		float range_end_margin = 0.0f;
		float children_fade_alpha = 1.0f;
	};

	class VisibilityArray : public BinSortedArray<InstanceVisibilityData> {
		_FORCE_INLINE_ virtual void _update_idx(InstanceVisibilityData &r_element, uint64_t p_idx) {
			r_element.instance->visibility_index = p_idx;
			if (r_element.instance->scenario && r_element.instance->array_index != -1) {
				r_element.instance->scenario->instance_data[r_element.instance->array_index].visibility_index = p_idx;
			}
		}
	};

	PagedArrayPool<InstanceBounds> instance_aabb_page_pool;
	PagedArrayPool<InstanceData> instance_data_page_pool;
	PagedArrayPool<InstanceVisibilityData> instance_visibility_data_page_pool;

	struct Scenario {
		enum IndexerType {
			INDEXER_GEOMETRY, //for geometry
			INDEXER_VOLUMES, //for everything else
			INDEXER_MAX
		};

		DynamicBVH indexers[INDEXER_MAX];

		RID self;

		List<Instance *> directional_lights;
		RID environment;
		RID fallback_environment;
		RID camera_attributes;
		RID compositor;
		RID reflection_probe_shadow_atlas;
		RID reflection_atlas;
		uint64_t used_viewport_visibility_bits;
		HashMap<RID, uint64_t> viewport_visibility_masks;

		SelfList<Instance>::List instances;

		LocalVector<RID> dynamic_lights;

		PagedArray<InstanceBounds> instance_aabbs;
		PagedArray<InstanceData> instance_data;
		VisibilityArray instance_visibility;

		// FellowEngine directional shadow cache: world AABBs of shadow casters that were old enough to be cached and
		// then changed or left the scenario. Caches built after `prev_change_frame + static_frames` must re-render.
		struct FellowShadowInvalidation {
			AABB aabb;
			uint64_t seq = 0;
			uint64_t frame = 0;
			uint64_t prev_change_frame = 0;
		};
		LocalVector<FellowShadowInvalidation> fellow_shadow_invalidations;
		uint64_t fellow_shadow_event_seq = 0;
		uint64_t fellow_shadow_events_dropped_seq = 0; // events up to this sequence number were forgotten (decision 0373)

		// FellowEngine: SDFGI follows the scene (decision 0397): world boxes of GI instances that changed (before and
		// after), for the views' SDFGI; instances changed again while moving, logged once they stay put.
		struct FellowGIChange {
			AABB aabb;
			uint64_t seq = 0;
			uint64_t frame = 0;
		};
		LocalVector<FellowGIChange> fellow_gi_changes;
		uint64_t fellow_gi_change_seq = 0;
		uint64_t fellow_gi_dropped_seq = 0; // changes up to this sequence number were forgotten
		HashSet<Instance *> fellow_gi_unsettled;

		Scenario() {
			indexers[INDEXER_GEOMETRY].set_index(INDEXER_GEOMETRY);
			indexers[INDEXER_VOLUMES].set_index(INDEXER_VOLUMES);
			used_viewport_visibility_bits = 0;
		}
	};

	int indexer_update_iterations = 0;

	mutable RID_Owner<Scenario, true> scenario_owner;

	static void _instance_pair(Instance *p_A, Instance *p_B);
	static void _instance_unpair(Instance *p_A, Instance *p_B);

	void _instance_update_mesh_instance(Instance *p_instance) const;

	virtual RID scenario_allocate();
	virtual void scenario_initialize(RID p_rid);

	virtual void scenario_set_environment(RID p_scenario, RID p_environment);
	virtual void scenario_set_camera_attributes(RID p_scenario, RID p_attributes);
	virtual void scenario_set_fallback_environment(RID p_scenario, RID p_environment);
	virtual void scenario_set_compositor(RID p_scenario, RID p_compositor);
	virtual void scenario_set_reflection_atlas_size(RID p_scenario, int p_reflection_size, int p_reflection_count);
	virtual bool is_scenario(RID p_scenario) const;
	virtual RID scenario_get_environment(RID p_scenario);
	virtual void scenario_add_viewport_visibility_mask(RID p_scenario, RID p_viewport);
	virtual void scenario_remove_viewport_visibility_mask(RID p_scenario, RID p_viewport);

	/* INSTANCING API */

	struct InstancePair {
		Instance *a = nullptr;
		Instance *b = nullptr;
		SelfList<InstancePair> list_a;
		SelfList<InstancePair> list_b;
		InstancePair() :
				list_a(this), list_b(this) {}
	};

	mutable PagedAllocator<InstancePair> pair_allocator;

	struct InstanceBaseData {
		virtual ~InstanceBaseData() {}
	};

	struct Instance {
		RSE::InstanceType base_type;
		RID base;

		RID skeleton;
		RID material_override;
		RID material_overlay;

		RID mesh_instance; //only used for meshes and when skeleton/blendshapes exist

		Transform3D transform;
		bool teleported = false;

		float lod_bias;

		bool ignore_occlusion_culling;
		bool ignore_all_culling;
		uint8_t fellow_hlod_role = 0; // decision 0122: RenderingServer::FELLOW_HLOD_*
		float fellow_hlod_distance = 0.0f;
		float fellow_hlod_end = 0.0f; // a proxy: the distance it stands in up to (0: no bound)
		float fellow_range_begin = 0.0f; // a MultiMesh: the camera's per-instance range (fellow_instance_set_instance_range)
		float fellow_range_end = 0.0f;
		bool fellow_vertices_bounded = false;
		float fellow_range_fade = 0.0f; // fellow_instance_set_instance_range_fade (decision 0172)
		float fellow_range_begin_margin = 0.0f; // fellow_instance_set_instance_range_margins (decision 0257)
		float fellow_range_end_margin = 0.0f;
		float fellow_dither_alpha = 1.0f; // fellow_instance_set_dither_alpha (decision 0258)
		bool fellow_dither_other = false;

		Vector<RID> materials;

		RSE::ShadowCastingSetting cast_shadows;

		uint32_t layer_mask;
		// Fit in 32 bits.
		bool mirror : 1;
		bool receive_shadows : 1;
		bool visible : 1;
		bool baked_light : 1; // This flag is only to know if it actually did use baked light.
		bool dynamic_gi : 1; // Same as above for dynamic objects.
		bool redraw_if_visible : 1;

		Instance *lightmap = nullptr;
		Rect2 lightmap_uv_scale;
		int lightmap_slice_index;
		uint32_t lightmap_cull_index;
		Vector<Color> lightmap_sh; //spherical harmonic

		AABB aabb;
		AABB transformed_aabb;
		AABB prev_transformed_aabb;

		InstanceUniforms instance_uniforms;

		//

		RID self;
		//scenario stuff
		DynamicBVH::ID indexer_id;
		int32_t array_index = -1;
		int32_t visibility_index = -1;
		float visibility_range_begin = 0.0f;
		float visibility_range_end = 0.0f;
		float visibility_range_begin_margin = 0.0f;
		float visibility_range_end_margin = 0.0f;
		RSE::VisibilityRangeFadeMode visibility_range_fade_mode = RSE::VISIBILITY_RANGE_FADE_DISABLED;
		Instance *visibility_parent = nullptr;
		HashSet<Instance *> visibility_dependencies;
		uint32_t visibility_dependencies_depth = 0;
		float transparency = 0.0f;
		Scenario *scenario = nullptr;
		SelfList<Instance> scenario_item;

		//aabb stuff
		bool update_aabb;
		bool update_dependencies;

		SelfList<Instance> update_item;

		AABB *custom_aabb = nullptr; // <Zylann> would using aabb directly with a bool be better?
		float extra_margin;
		ObjectID object_id;

		// sorting
		float sorting_offset = 0.0;
		bool use_aabb_center = true;

		Vector<Color> lightmap_target_sh; //target is used for incrementally changing the SH over time, this avoids pops in some corner cases and when going interior <-> exterior

		uint64_t last_frame_pass;

		uint64_t version; // changes to this, and changes to base increase version

		// FellowEngine directional shadow cache: frame of the last change that can affect this instance's shadow.
		uint64_t fellow_change_frame = 0;
		uint64_t fellow_gi_change_frame = 0; // decision 0397: its last change (logged for SDFGI or put off)
		uint64_t fellow_gi_event_frame = 0; // the first frame drawn with its pending update's cause (0: none pending)
		uint64_t fellow_gi_added_frame = 0; // the first frame drawn with it placed
		AABB fellow_gi_pending_box; // the boxes it had while its changes were put off (fellow_gi_unsettled)
		bool fellow_gi_pending = false;
		uint64_t fellow_gi_logged_frame = 0; // the start of its window of 600 frames of changes logged
		uint32_t fellow_gi_logged_count = 0; // changes logged in it
		uint64_t fellow_gi_quiet_until = 0; // changing too often: not logged until then
		// FellowEngine (decision 0222): the pending update has a cause that can change the instance's shadow (all but
		// a streamed texture's swap in a material whose shadows do not read it).
		bool fellow_shadow_relevant_update = false;

		InstanceBaseData *base_data = nullptr;

		SelfList<InstancePair>::List pairs;
		uint64_t pair_check;

		DependencyTracker dependency_tracker;

		static void dependency_changed(Dependency::DependencyChangedNotification p_notification, DependencyTracker *tracker) {
			Instance *instance = (Instance *)tracker->userdata;
			switch (p_notification) {
				case Dependency::DEPENDENCY_CHANGED_SKELETON_DATA:
				case Dependency::DEPENDENCY_CHANGED_SKELETON_BONES:
				case Dependency::DEPENDENCY_CHANGED_AABB: {
					singleton->_instance_queue_update(instance, true, false);

				} break;
				case Dependency::DEPENDENCY_CHANGED_MULTIMESH_VISIBLE_INSTANCES:
				case Dependency::DEPENDENCY_CHANGED_MATERIAL: {
					if (p_notification == Dependency::DEPENDENCY_CHANGED_MATERIAL && Fellow::material_change_is_gi_only()) {
						singleton->_fellow_gi_material_changed(instance); // decision 0397
						break;
					}
					singleton->_instance_queue_update(instance, false, true, !(p_notification == Dependency::DEPENDENCY_CHANGED_MATERIAL && Fellow::material_change_is_texture_swap()));
				} break;
				case Dependency::DEPENDENCY_CHANGED_MESH:
				case Dependency::DEPENDENCY_CHANGED_PARTICLES:
				case Dependency::DEPENDENCY_CHANGED_MULTIMESH:
				case Dependency::DEPENDENCY_CHANGED_DECAL:
				case Dependency::DEPENDENCY_CHANGED_LIGHT: {
					singleton->_instance_queue_update(instance, true, true);
				} break;
				case Dependency::DEPENDENCY_CHANGED_REFLECTION_PROBE:
				case Dependency::DEPENDENCY_CHANGED_LIGHT_SOFT_SHADOW_AND_PROJECTOR:
				case Dependency::DEPENDENCY_CHANGED_CULL_MASK: {
					//requires repairing
					if (instance->indexer_id.is_valid()) {
						singleton->_unpair_instance(instance);
						singleton->_instance_queue_update(instance, true, true);
					}

				} break;
				default: {
					// Ignored notifications.
				} break;
			}
		}

		static void dependency_deleted(const RID &p_dependency, DependencyTracker *tracker) {
			Instance *instance = (Instance *)tracker->userdata;

			if (p_dependency == instance->base) {
				singleton->instance_set_base(instance->self, RID());
			} else if (p_dependency == instance->skeleton) {
				singleton->instance_attach_skeleton(instance->self, RID());
			} else {
				// It's possible the same material is used in multiple slots,
				// so we check whether we need to clear them all.
				if (p_dependency == instance->material_override) {
					singleton->instance_geometry_set_material_override(instance->self, RID());
				}
				if (p_dependency == instance->material_overlay) {
					singleton->instance_geometry_set_material_overlay(instance->self, RID());
				}
				for (int i = 0; i < instance->materials.size(); i++) {
					if (p_dependency == instance->materials[i]) {
						singleton->instance_set_surface_override_material(instance->self, i, RID());
					}
				}
				if (instance->base_type == RSE::INSTANCE_PARTICLES) {
					RID particle_material = RSG::particles_storage->particles_get_process_material(instance->base);
					if (p_dependency == particle_material) {
						RSG::particles_storage->particles_set_process_material(instance->base, RID());
					}
				}

				// Even if no change is made we still need to call `_instance_queue_update`.
				// This dependency could also be a result of the freed material being used
				// by the mesh this mesh instance uses.
				singleton->_instance_queue_update(instance, false, true);
			}
		}

		Instance() :
				scenario_item(this),
				update_item(this) {
			base_type = RSE::INSTANCE_NONE;
			cast_shadows = RSE::SHADOW_CASTING_SETTING_ON;
			receive_shadows = true;
			visible = true;
			layer_mask = 1;
			baked_light = true;
			dynamic_gi = false;
			redraw_if_visible = false;

			lightmap_slice_index = 0;
			lightmap = nullptr;
			lightmap_cull_index = 0;
			lod_bias = 1.0;
			ignore_occlusion_culling = false;
			ignore_all_culling = false;

			scenario = nullptr;

			update_aabb = false;
			update_dependencies = false;

			extra_margin = 0;

			visible = true;

			visibility_range_begin = 0;
			visibility_range_end = 0;
			visibility_range_begin_margin = 0;
			visibility_range_end_margin = 0;

			last_frame_pass = 0;
			version = 1;
			base_data = nullptr;

			custom_aabb = nullptr;

			pair_check = 0;
			array_index = -1;

			dependency_tracker.userdata = this;
			dependency_tracker.changed_callback = dependency_changed;
			dependency_tracker.deleted_callback = dependency_deleted;
		}

		~Instance() {
			if (base_data) {
				memdelete(base_data);
			}
			if (custom_aabb) {
				memdelete(custom_aabb);
			}
		}
	};

	mutable SelfList<Instance>::List _instance_update_list;
	mutable bool fellow_in_scene_update = false; // decision 0397: update() runs (in the frame's draw, after begin_frame)
	void _instance_queue_update(Instance *p_instance, bool p_update_aabb, bool p_update_dependencies = false, bool p_shadow_relevant = true) const;

	struct InstanceGeometryData : public InstanceBaseData {
		RenderGeometryInstance *geometry_instance = nullptr;
		HashSet<Instance *> lights;
		bool can_cast_shadows;
		bool material_is_animated;
		bool fellow_shadow_cacheable = false; // FellowEngine: shadow depends only on transform/mesh/material state.
		bool fellow_shadow_cacheable_far = false; // as above, the wind's motion aside (decision 0125)
		uint32_t projector_count = 0;
		uint32_t softshadow_count = 0;

		HashSet<Instance *> decals;
		HashSet<Instance *> reflection_probes;
		HashSet<Instance *> voxel_gi_instances;
		HashSet<Instance *> lightmap_captures;

		InstanceGeometryData() {
			can_cast_shadows = true;
			material_is_animated = true;
		}
	};

	struct InstanceReflectionProbeData : public InstanceBaseData {
		Instance *owner = nullptr;

		HashSet<Instance *> geometries;

		RID instance;
		SelfList<InstanceReflectionProbeData> update_list;

		int render_step;

		InstanceReflectionProbeData() :
				update_list(this) {
			render_step = -1;
		}
	};

	struct InstanceDecalData : public InstanceBaseData {
		Instance *owner = nullptr;
		RID instance;
		uint32_t cull_mask = 0xFFFFFFFF;

		HashSet<Instance *> geometries;

		InstanceDecalData() {
		}
	};

	SelfList<InstanceReflectionProbeData>::List reflection_probe_render_list;

	struct InstanceParticlesCollisionData : public InstanceBaseData {
		RID instance;
		uint32_t cull_mask = 0xFFFFFFFF;
	};

	struct InstanceFogVolumeData : public InstanceBaseData {
		RID instance;
		bool is_global;
	};

	struct InstanceVisibilityNotifierData : public InstanceBaseData {
		bool just_visible = false;
		uint64_t visible_in_frame = 0;
		RID base;
		SelfList<InstanceVisibilityNotifierData> list_element;
		InstanceVisibilityNotifierData() :
				list_element(this) {}
	};

	SpinLock visible_notifier_list_lock;
	SelfList<InstanceVisibilityNotifierData>::List visible_notifier_list;

	struct InstanceLightData : public InstanceBaseData {
		RID instance;
		uint64_t last_version;
		List<Instance *>::Element *D; // directional light in scenario

		bool uses_projector = false;
		bool uses_softshadow = false;

		HashSet<Instance *> geometries;

		Instance *baked_light = nullptr;

		RSE::LightBakeMode bake_mode;
		uint32_t max_sdfgi_cascade = 2;
		uint32_t cull_mask = 0xFFFFFFFF;
		uint32_t fellow_shadow_wait = 0; // shadows/positional_update_budget (decision 0380): renders its redraw was put off

	private:
		// Instead of a single dirty flag, we maintain a count
		// so that we can detect lights that are being made dirty
		// each frame, and switch on tighter caster culling.
		int32_t shadow_dirty_count;

		uint32_t light_update_frame_id;
		bool light_intersects_multiple_cameras;
		uint32_t light_intersects_multiple_cameras_timeout_frame_id;

	public:
		bool is_shadow_dirty() const { return shadow_dirty_count != 0; }
		void make_shadow_dirty() { shadow_dirty_count = light_intersects_multiple_cameras ? 1 : 2; }
		void detect_light_intersects_multiple_cameras(uint32_t p_frame_id) {
			// We need to detect the case where shadow updates are occurring
			// more than once per frame. In this case, we need to turn off
			// tighter caster culling, so situation reverts to one full shadow update
			// per frame (light_intersects_multiple_cameras is set).
			if (p_frame_id == light_update_frame_id) {
				light_intersects_multiple_cameras = true;
				light_intersects_multiple_cameras_timeout_frame_id = p_frame_id + 60;
			} else {
				// When shadow_volume_intersects_multiple_cameras is set, we
				// want to detect the situation this is no longer the case, via a timeout.
				// The system can go back to tighter caster culling in this situation.
				// Having a long-ish timeout prevents rapid cycling.
				if (light_intersects_multiple_cameras && (p_frame_id >= light_intersects_multiple_cameras_timeout_frame_id)) {
					light_intersects_multiple_cameras = false;
					light_intersects_multiple_cameras_timeout_frame_id = UINT32_MAX;
				}
			}
			light_update_frame_id = p_frame_id;
		}

		void decrement_shadow_dirty() {
			shadow_dirty_count--;
			DEV_ASSERT(shadow_dirty_count >= 0);
		}

		// Shadow updates can either full (everything in the shadow volume)
		// or closely culled to the camera frustum.
		bool is_shadow_update_full() const { return shadow_dirty_count == 0; }

		InstanceLightData() {
			bake_mode = RSE::LIGHT_BAKE_DISABLED;
			D = nullptr;
			last_version = 0;
			baked_light = nullptr;

			shadow_dirty_count = 1;
			light_update_frame_id = UINT32_MAX;
			light_intersects_multiple_cameras_timeout_frame_id = UINT32_MAX;
			light_intersects_multiple_cameras = false;
		}
	};

	struct InstanceVoxelGIData : public InstanceBaseData {
		Instance *owner = nullptr;

		HashSet<Instance *> geometries;
		HashSet<Instance *> dynamic_geometries;

		HashSet<Instance *> lights;

		struct LightCache {
			RSE::LightType type;
			Transform3D transform;
			Color color;
			float energy;
			float intensity;
			float bake_energy;
			float radius;
			float attenuation;
			float spot_angle;
			float spot_attenuation;
			bool has_shadow;
			RSE::LightDirectionalSkyMode sky_mode;
			Vector2 area_size;
			bool area_normalize_energy;
			RID area_texture;
		};

		Vector<LightCache> light_cache;
		Vector<RID> light_instances;

		RID probe_instance;

		bool invalid;
		uint32_t base_version;

		SelfList<InstanceVoxelGIData> update_element;

		InstanceVoxelGIData() :
				update_element(this) {
			invalid = true;
			base_version = 0;
		}
	};

	SelfList<InstanceVoxelGIData>::List voxel_gi_update_list;

	struct InstanceLightmapData : public InstanceBaseData {
		RID instance;
		HashSet<Instance *> geometries;
		HashSet<Instance *> users;

		InstanceLightmapData() {
		}
	};

	mutable uint64_t pair_pass = 1;

	struct PairInstances {
		Instance *instance = nullptr;
		PagedAllocator<InstancePair> *pair_allocator = nullptr;
		SelfList<InstancePair>::List pairs_found;
		DynamicBVH *bvh = nullptr;
		DynamicBVH *bvh2 = nullptr; //some may need to cull in two
		uint32_t pair_mask;
		uint64_t pair_pass;

		_FORCE_INLINE_ bool operator()(void *p_data) {
			Instance *p_instance = (Instance *)p_data;

			if (instance != p_instance && instance->transformed_aabb.intersects(p_instance->transformed_aabb) && (pair_mask & (1 << p_instance->base_type))) {
				//test is more coarse in indexer
				p_instance->pair_check = pair_pass;
				InstancePair *pair = pair_allocator->alloc();
				pair->a = instance;
				pair->b = p_instance;
				pairs_found.add(&pair->list_a);
			}
			return false;
		}

		void pair() {
			if (bvh) {
				bvh->aabb_query(instance->transformed_aabb, *this);
			}
			if (bvh2) {
				bvh2->aabb_query(instance->transformed_aabb, *this);
			}
			while (instance->pairs.first()) {
				InstancePair *pair = instance->pairs.first()->self();
				Instance *other_instance = instance == pair->a ? pair->b : pair->a;
				if (other_instance->pair_check != pair_pass) {
					//unpaired
					_instance_unpair(instance, other_instance);
				} else {
					//kept
					other_instance->pair_check = 0; // if kept, then put pair check to zero, so we can distinguish with the newly added ones
				}

				pair_allocator->free(pair);
			}
			while (pairs_found.first()) {
				InstancePair *pair = pairs_found.first()->self();
				pairs_found.remove(pairs_found.first());

				if (pair->b->pair_check == pair_pass) {
					//paired
					_instance_pair(instance, pair->b);
				}
				pair->a->pairs.add(&pair->list_a);
				pair->b->pairs.add(&pair->list_b);
			}
		}
	};

	mutable HashSet<Instance *> heightfield_particle_colliders_update_list;

	PagedArrayPool<Instance *> instance_cull_page_pool;
	PagedArrayPool<RenderGeometryInstance *> geometry_instance_cull_page_pool;
	PagedArrayPool<RID> rid_cull_page_pool;

	PagedArray<Instance *> instance_cull_result;
	PagedArray<Instance *> instance_shadow_cull_result;

	struct InstanceCullResult {
		PagedArray<RenderGeometryInstance *> geometry_instances;
		PagedArray<Instance *> lights;
		PagedArray<RID> light_instances;
		PagedArray<RID> lightmaps;
		PagedArray<RID> reflections;
		PagedArray<RID> decals;
		PagedArray<RID> voxel_gi_instances;
		PagedArray<RID> mesh_instances;
		PagedArray<RID> fog_volumes;

		struct DirectionalShadow {
			PagedArray<RenderGeometryInstance *> cascade_geometry_instances[RendererSceneRender::MAX_DIRECTIONAL_LIGHT_CASCADES];
			PagedArray<RenderGeometryInstance *> fellow_cache_instances[RendererSceneRender::MAX_DIRECTIONAL_LIGHT_CASCADES];
		} directional_shadows[RendererSceneRender::MAX_DIRECTIONAL_LIGHTS];

		PagedArray<RenderGeometryInstance *> sdfgi_region_geometry_instances[SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE];
		PagedArray<RID> sdfgi_cascade_lights[SDFGI_MAX_CASCADES];

		void clear() {
			geometry_instances.clear();
			lights.clear();
			light_instances.clear();
			lightmaps.clear();
			reflections.clear();
			decals.clear();
			voxel_gi_instances.clear();
			mesh_instances.clear();
			fog_volumes.clear();
			for (int i = 0; i < RendererSceneRender::MAX_DIRECTIONAL_LIGHTS; i++) {
				for (int j = 0; j < RendererSceneRender::MAX_DIRECTIONAL_LIGHT_CASCADES; j++) {
					directional_shadows[i].cascade_geometry_instances[j].clear();
					directional_shadows[i].fellow_cache_instances[j].clear();
				}
			}

			for (int i = 0; i < SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE; i++) {
				sdfgi_region_geometry_instances[i].clear();
			}

			for (int i = 0; i < SDFGI_MAX_CASCADES; i++) {
				sdfgi_cascade_lights[i].clear();
			}
		}

		void reset() {
			geometry_instances.reset();
			lights.reset();
			light_instances.reset();
			lightmaps.reset();
			reflections.reset();
			decals.reset();
			voxel_gi_instances.reset();
			mesh_instances.reset();
			fog_volumes.reset();
			for (int i = 0; i < RendererSceneRender::MAX_DIRECTIONAL_LIGHTS; i++) {
				for (int j = 0; j < RendererSceneRender::MAX_DIRECTIONAL_LIGHT_CASCADES; j++) {
					directional_shadows[i].cascade_geometry_instances[j].reset();
					directional_shadows[i].fellow_cache_instances[j].reset();
				}
			}

			for (int i = 0; i < SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE; i++) {
				sdfgi_region_geometry_instances[i].reset();
			}

			for (int i = 0; i < SDFGI_MAX_CASCADES; i++) {
				sdfgi_cascade_lights[i].reset();
			}
		}

		// FellowEngine (decision 0016): append_from() array by array, so that worker tasks can merge different arrays at
		// once; each array still receives the sources in the same order (the same pages, the same elements).
		static constexpr uint32_t FELLOW_MERGE_SIMPLE = 9;
		static constexpr uint32_t FELLOW_MERGE_DIRECTIONAL = RendererSceneRender::MAX_DIRECTIONAL_LIGHTS * RendererSceneRender::MAX_DIRECTIONAL_LIGHT_CASCADES;
		static constexpr uint32_t FELLOW_MERGE_KINDS = FELLOW_MERGE_SIMPLE + FELLOW_MERGE_DIRECTIONAL * 2 + SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE + SDFGI_MAX_CASCADES;
		void fellow_merge_kind(uint32_t p_kind, InstanceCullResult *p_sources, uint32_t p_source_count) {
#define FELLOW_MERGE(m_member) \
	for (uint32_t s = 0; s < p_source_count; s++) { \
		m_member.merge_unordered(p_sources[s].m_member); \
	} \
	return;
			switch (p_kind) {
				case 0:
					FELLOW_MERGE(geometry_instances)
				case 1:
					FELLOW_MERGE(lights)
				case 2:
					FELLOW_MERGE(light_instances)
				case 3:
					FELLOW_MERGE(lightmaps)
				case 4:
					FELLOW_MERGE(reflections)
				case 5:
					FELLOW_MERGE(decals)
				case 6:
					FELLOW_MERGE(voxel_gi_instances)
				case 7:
					FELLOW_MERGE(mesh_instances)
				case 8:
					FELLOW_MERGE(fog_volumes)
				default:
					break;
			}
			uint32_t k = p_kind - FELLOW_MERGE_SIMPLE;
			if (k < FELLOW_MERGE_DIRECTIONAL) {
				const uint32_t i = k / RendererSceneRender::MAX_DIRECTIONAL_LIGHT_CASCADES;
				const uint32_t j = k % RendererSceneRender::MAX_DIRECTIONAL_LIGHT_CASCADES;
				FELLOW_MERGE(directional_shadows[i].cascade_geometry_instances[j])
			}
			k -= FELLOW_MERGE_DIRECTIONAL;
			if (k < FELLOW_MERGE_DIRECTIONAL) {
				const uint32_t i = k / RendererSceneRender::MAX_DIRECTIONAL_LIGHT_CASCADES;
				const uint32_t j = k % RendererSceneRender::MAX_DIRECTIONAL_LIGHT_CASCADES;
				FELLOW_MERGE(directional_shadows[i].fellow_cache_instances[j])
			}
			k -= FELLOW_MERGE_DIRECTIONAL;
			if (k < SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE) {
				FELLOW_MERGE(sdfgi_region_geometry_instances[k])
			}
			k -= SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE;
			if (k < SDFGI_MAX_CASCADES) {
				FELLOW_MERGE(sdfgi_cascade_lights[k])
			}
#undef FELLOW_MERGE
		}

		void append_from(InstanceCullResult &p_cull_result) {
			geometry_instances.merge_unordered(p_cull_result.geometry_instances);
			lights.merge_unordered(p_cull_result.lights);
			light_instances.merge_unordered(p_cull_result.light_instances);
			lightmaps.merge_unordered(p_cull_result.lightmaps);
			reflections.merge_unordered(p_cull_result.reflections);
			decals.merge_unordered(p_cull_result.decals);
			voxel_gi_instances.merge_unordered(p_cull_result.voxel_gi_instances);
			mesh_instances.merge_unordered(p_cull_result.mesh_instances);
			fog_volumes.merge_unordered(p_cull_result.fog_volumes);

			for (int i = 0; i < RendererSceneRender::MAX_DIRECTIONAL_LIGHTS; i++) {
				for (int j = 0; j < RendererSceneRender::MAX_DIRECTIONAL_LIGHT_CASCADES; j++) {
					directional_shadows[i].cascade_geometry_instances[j].merge_unordered(p_cull_result.directional_shadows[i].cascade_geometry_instances[j]);
					directional_shadows[i].fellow_cache_instances[j].merge_unordered(p_cull_result.directional_shadows[i].fellow_cache_instances[j]);
				}
			}

			for (int i = 0; i < SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE; i++) {
				sdfgi_region_geometry_instances[i].merge_unordered(p_cull_result.sdfgi_region_geometry_instances[i]);
			}

			for (int i = 0; i < SDFGI_MAX_CASCADES; i++) {
				sdfgi_cascade_lights[i].merge_unordered(p_cull_result.sdfgi_cascade_lights[i]);
			}
		}

		void init(PagedArrayPool<RID> *p_rid_pool, PagedArrayPool<RenderGeometryInstance *> *p_geometry_instance_pool, PagedArrayPool<Instance *> *p_instance_pool) {
			geometry_instances.set_page_pool(p_geometry_instance_pool);
			light_instances.set_page_pool(p_rid_pool);
			lights.set_page_pool(p_instance_pool);
			lightmaps.set_page_pool(p_rid_pool);
			reflections.set_page_pool(p_rid_pool);
			decals.set_page_pool(p_rid_pool);
			voxel_gi_instances.set_page_pool(p_rid_pool);
			mesh_instances.set_page_pool(p_rid_pool);
			fog_volumes.set_page_pool(p_rid_pool);
			for (int i = 0; i < RendererSceneRender::MAX_DIRECTIONAL_LIGHTS; i++) {
				for (int j = 0; j < RendererSceneRender::MAX_DIRECTIONAL_LIGHT_CASCADES; j++) {
					directional_shadows[i].cascade_geometry_instances[j].set_page_pool(p_geometry_instance_pool);
					directional_shadows[i].fellow_cache_instances[j].set_page_pool(p_geometry_instance_pool);
				}
			}

			for (int i = 0; i < SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE; i++) {
				sdfgi_region_geometry_instances[i].set_page_pool(p_geometry_instance_pool);
			}

			for (int i = 0; i < SDFGI_MAX_CASCADES; i++) {
				sdfgi_cascade_lights[i].set_page_pool(p_rid_pool);
			}
		}
	};

	InstanceCullResult scene_cull_result;
	LocalVector<InstanceCullResult> scene_cull_result_threads;

	RendererSceneRender::RenderShadowData render_shadow_data[MAX_UPDATE_SHADOWS];
	uint32_t max_shadows_used = 0;

	RendererSceneRender::RenderSDFGIData render_sdfgi_data[SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE];
	RendererSceneRender::RenderSDFGIUpdateData sdfgi_update_data;

	uint32_t thread_cull_threshold = 200;

	mutable RID_Owner<Instance, true> instance_owner{ 65536, 4194304 };

	uint32_t geometry_instance_pair_mask = 0; // used in traditional forward, unnecessary on clustered

	LocalVector<Vector2> camera_jitter_array;
	RenderingLightCuller *light_culler = nullptr;

	virtual RID instance_allocate();
	virtual void instance_initialize(RID p_rid);

	virtual void instance_set_base(RID p_instance, RID p_base);
	virtual void instance_set_scenario(RID p_instance, RID p_scenario);
	virtual void instance_set_layer_mask(RID p_instance, uint32_t p_mask);
	virtual void instance_set_pivot_data(RID p_instance, float p_sorting_offset, bool p_use_aabb_center);
	virtual void instance_set_transform(RID p_instance, const Transform3D &p_transform);
	virtual void instance_attach_object_instance_id(RID p_instance, ObjectID p_id);
	virtual void instance_set_blend_shape_weight(RID p_instance, int p_shape, float p_weight);
	virtual void instance_set_surface_override_material(RID p_instance, int p_surface, RID p_material);
	virtual void instance_set_visible(RID p_instance, bool p_visible);
	virtual void instance_geometry_set_transparency(RID p_instance, float p_transparency);

	virtual void instance_teleport(RID p_instance);

	virtual void instance_set_custom_aabb(RID p_instance, AABB p_aabb);

	virtual void instance_attach_skeleton(RID p_instance, RID p_skeleton);

	virtual void instance_set_extra_visibility_margin(RID p_instance, real_t p_margin);

	virtual void instance_set_visibility_parent(RID p_instance, RID p_parent_instance);

	virtual void instance_set_ignore_culling(RID p_instance, bool p_enabled);
	virtual void fellow_instance_set_hlod(RID p_instance, int p_role, float p_distance, float p_end_distance);
	// FellowEngine texture streaming (milestone 45): the evaluation's position in its cycle over the scenarios the last
	// frame's cameras rendered.
	LocalVector<RID> fellow_stream_scenarios;
	uint32_t fellow_stream_scenario_index = 0;
	uint32_t fellow_stream_instance_index = 0;
	virtual void fellow_texture_streaming_update(); // no `override`: the class has none (clang's -Winconsistent-missing-override)
	virtual void fellow_instance_set_instance_range(RID p_instance, float p_begin, float p_end, bool p_vertices_bounded);
	virtual void fellow_instance_set_instance_range_fade(RID p_instance, float p_fade);
	virtual void fellow_instance_set_instance_range_margins(RID p_instance, float p_begin_margin, float p_end_margin);
	virtual void fellow_instance_set_dither_alpha(RID p_instance, float p_alpha, bool p_other_share);

	bool _update_instance_visibility_depth(Instance *p_instance);
	void _update_instance_visibility_dependencies(Instance *p_instance) const;

	// don't use these in a game!
	virtual Vector<ObjectID> instances_cull_aabb(const AABB &p_aabb, RID p_scenario = RID()) const;
	virtual Vector<ObjectID> instances_cull_ray(const Vector3 &p_from, const Vector3 &p_to, RID p_scenario = RID()) const;
	virtual Vector<ObjectID> instances_cull_convex(const Vector<Plane> &p_convex, RID p_scenario = RID()) const;

	virtual void instance_geometry_set_flag(RID p_instance, RSE::InstanceFlags p_flags, bool p_enabled);
	virtual void instance_geometry_set_cast_shadows_setting(RID p_instance, RSE::ShadowCastingSetting p_shadow_casting_setting);
	virtual void instance_geometry_set_material_override(RID p_instance, RID p_material);
	virtual void instance_geometry_set_material_overlay(RID p_instance, RID p_material);

	virtual void instance_geometry_set_visibility_range(RID p_instance, float p_min, float p_max, float p_min_margin, float p_max_margin, RSE::VisibilityRangeFadeMode p_fade_mode);

	virtual void instance_geometry_set_lightmap(RID p_instance, RID p_lightmap, const Rect2 &p_lightmap_uv_scale, int p_slice_index);
	virtual void instance_geometry_set_lod_bias(RID p_instance, float p_lod_bias);

	virtual void instance_geometry_set_shader_parameter(RID p_instance, const StringName &p_parameter, const Variant &p_value);
	virtual void instance_geometry_get_shader_parameter_list(RID p_instance, List<PropertyInfo> *p_parameters) const;
	virtual Variant instance_geometry_get_shader_parameter(RID p_instance, const StringName &p_parameter) const;
	virtual Variant instance_geometry_get_shader_parameter_default_value(RID p_instance, const StringName &p_parameter) const;

	virtual void mesh_generate_pipelines(RID p_mesh, bool p_background_compilation);
	virtual uint32_t get_pipeline_compilations(RSE::PipelineSource p_source);

	_FORCE_INLINE_ void _update_instance(Instance *p_instance) const;
	_FORCE_INLINE_ void _update_instance_aabb(Instance *p_instance) const;
	_FORCE_INLINE_ void _update_dirty_instance(Instance *p_instance) const;
	_FORCE_INLINE_ void _update_instance_lightmap_captures(Instance *p_instance) const;
	void _unpair_instance(Instance *p_instance);

	void _light_instance_setup_directional_shadow(int p_shadow_index, Instance *p_instance, const Transform3D p_cam_transform, const Projection &p_cam_projection, bool p_cam_orthogonal, bool p_cam_vaspect);
	// FellowEngine depth-fitted sun shadows (decision 0388): the view's depth range for this render's cascades (from the
	// renderer's readback of an earlier frame; any false: none, the cascades as stock sets them).
	struct FellowDepthFitNow {
		bool use = false;
		float nearest = 0.0f;
		float farthest = 0.0f;
	} fellow_depth_fit_now;

	/* FellowEngine virtual shadow maps (docs/decisions/0396-virtual-shadow-maps.md) */

	struct FellowVSMPage {
		uint32_t phys = 0;
		uint64_t used_frame = 0; // last asked for
		bool dyn = false; // milestone 260: its page read holds dynamic casters
	};
	struct FellowVSMCandidate {
		RenderGeometryInstance *geometry = nullptr;
		Instance *instance = nullptr; // (its HLOD distances and range end read only for those with them)
		real_t u0, v0, u1, v1; // light-space box across the light
		bool dynamic = false;
		bool wind_far = false; // moved only by the wind: static on the coarse levels (decision 0125)
		bool ranged = false; // a visibility range (decision 0272)
		uint32_t hlod = 0; // InstanceData::FLAG_FELLOW_HLOD_*
		Vector3 center, extents; // milestone 270: its box (the depths, the levels, its pixels ask for)
	};
	struct FellowVSMState {
		uint32_t state_id = 0;
		RID light_instance;
		Scenario *scenario = nullptr;
		Vector3 axis_x, axis_y, axis_z;
		int levels = 0;
		float texel0 = 0.0f;
		int pool_pages = 0;
		uint64_t last_event_seq = 0;
		uint64_t last_frame = 0;
		float footprint = 0.0f; // from the requests: a pixel's size per metre of depth (0: not known yet)
		float lod_bias = 0.0f;
		HashMap<Vector2i, FellowVSMPage> pages[Fellow::VSM_MAX_LEVELS]; // resident, by absolute page coordinates
		LocalVector<uint32_t> free_phys;
		HashMap<Vector2i, uint8_t> requested[Fellow::VSM_MAX_LEVELS]; // the latest requests (absolute pages)
		HashMap<RenderGeometryInstance *, Rect2> dynamic_prev; // dynamic casters' boxes last frame
		LocalVector<PagedArray<RenderGeometryInstance *> *> pass_lists; // one per pass (regions of a level's pages)
		LocalVector<FellowVSMCandidate> candidates;
		HashMap<RenderGeometryInstance *, uint64_t> seen_since; // milestone 270: the dynamic casters the camera saw last frame, since when
		Transform3D seen_camera; // the camera last frame (a cut: a jump or a turn)
		uint64_t cut_frame = 0;
		bool seen_camera_set = false;
		bool coarse_complete = false; // milestone 258: every coarse page resident (drawn) this frame
		uint32_t stable_frames = 0; // frames since the state began (a new state: nothing resident)
		Transform3D cam_history[4]; // the view's camera the last frames (cam_history[frame % 4])
		int band_levels = 0; // milestone 260: the near band's levels kept resident (and complete with the coarse ones)
		real_t band_reach = 0; // its finest level's reach (m)
	};
	HashMap<RID, FellowVSMState *> fellow_vsm_states; // by viewport
	struct CullData;
	Fellow::VSMFrame fellow_vsm_frame;
	bool fellow_vsm_skip_cascades = false; // milestone 258: this render's cascades of the map's light not drawn
	bool _fellow_vsm_can_replace_cascades(Instance *p_light, RID p_viewport, const Ref<RenderSceneBuffers> &p_render_buffers, RID p_environment, RID p_reflection_probe, const Transform3D &p_cam_transform) const;
	uint32_t fellow_vsm_next_state_id = 1;
	void _fellow_vsm_update(const CullData &p_cull_data, Instance *p_light, RID p_viewport, const Ref<RenderSceneBuffers> &p_render_buffers, const Transform3D &p_cam_transform);
	void _fellow_vsm_free(RID p_viewport);
	static void _fellow_vsm_sync_instance_data(Instance *p_instance);

	/* FellowEngine: spot lights' virtual shadow maps (docs/decisions/0459-local-virtual-shadow-maps.md) */
	struct FellowVSMLocalCandidate {
		RenderGeometryInstance *geometry = nullptr;
		real_t u0, v0, u1, v1; // its box in the map's texture space (0-1)
	};
	struct FellowVSMLocalMapState {
		RID light_instance;
		uint32_t map_id = 0;
		Transform3D transform;
		float tan_half = 0.0f;
		float range = 0.0f;
		int face = -1; // -1 a spot light's map, 0-5 an omni light's face (decision 0460)
		float light_size = 0.0f; // decision 0461
		uint64_t last_frame = 0; // last assigned to a light
		LocalVector<uint32_t> phys; // per page (Fellow::VSM_LOCAL_MAP_ENTRIES): the physical page + 1, 0 none
		LocalVector<uint64_t> asked; // per page: the frame of the latest requests that asked for it
		LocalVector<uint8_t> drawn; // per page: its page read made at least once (looked up)
		LocalVector<uint8_t> dirty; // per page: its static layer to draw (1: a new page, a static caster over it changed; 2: drawn this frame)
		// Milestone 312 (decision 0463): static layers and pages read, as the sun's map.
		LocalVector<uint8_t> static_ok; // per page: its static layer drawn (the static pool holds it)
		LocalVector<uint64_t> rows; // milestone 314: per row of a mip's pages (127), the resident pages' bits
		LocalVector<uint32_t> remake_stamp; // per page: the frame (low bits) it was last marked to make again
		LocalVector<uint16_t> remake; // the frame's pages to make again: dynamic casters over them now or last frame
		LocalVector<uint16_t> touched; // the entries whose table carries a frame's bits (made again, or their static layer drawn)
		LocalVector<FellowVSMLocalCandidate> dynamic_prev; // dynamic casters' boxes (texture space) last frame
		// Milestone 311 (decision 0462): counts kept as pages change, so a map at rest costs no pass over its pages.
		uint32_t missing = 0; // pages the latest requests asked for that are not resident
		uint32_t dirty_count = 0; // resident pages whose static layer is to draw
		uint32_t resident = 0;
		bool table_changed = true; // its table to make again whole (a new map, a page evicted)
		uint64_t table_version = 0; // milestone 314: its frames (Fellow::VSMLocalMap::table_version)
		LocalVector<uint32_t> table; // the frame's table (Fellow::VSMLocalMap::table)
	};
	struct FellowVSMLocalMotion { // milestone 312 (decision 0463): a light's moves
		Transform3D xf;
		uint64_t moved = 0; // the last frame it moved
		uint32_t streak = 0; // the frames in a row it moved, to then
		uint64_t seen = 0;
	};
	struct FellowVSMLocalState {
		uint32_t state_id = 0;
		Scenario *scenario = nullptr;
		int pool_pages = 0;
		uint64_t last_frame = 0;
		uint64_t last_event_seq = 0;
		uint64_t requests_frame = 0; // the frame of the latest requests taken
		LocalVector<uint32_t> free_phys;
		FellowVSMLocalMapState maps[Fellow::VSM_LOCAL_MAX_MAPS];
		LocalVector<PagedArray<RenderGeometryInstance *> *> pass_lists;
		HashMap<RID, FellowVSMLocalMotion> motion; // by light instance
	};
	HashMap<RID, FellowVSMLocalState *> fellow_vsm_local_states; // by viewport
	Fellow::VSMLocalFrame fellow_vsm_local_frame;
	uint32_t fellow_vsm_local_next_id = 1;
	void _fellow_vsm_local_update(const CullData &p_cull_data, const PagedArray<Instance *> &p_lights, RID p_viewport, const Ref<RenderSceneBuffers> &p_render_buffers, const Transform3D &p_cam_transform);
	void _fellow_vsm_local_free(RID p_viewport);

	/* FellowEngine: SDFGI follows the scene (docs/decisions/0397-sdfgi-follows-changes.md) */
	struct FellowGISeen {
		Scenario *scenario = nullptr;
		uint64_t seq = 0;
		uint64_t frame = 0;
	};
	HashMap<RID, FellowGISeen> fellow_gi_seen; // by viewport: the changes its SDFGI was given
	static bool _fellow_gi_relevant(const Instance *p_instance);
	static void _fellow_gi_log(Instance *p_instance, const AABB &p_aabb, uint64_t p_frame = 0);
	static bool _fellow_gi_allowed(Instance *p_instance, uint64_t p_frame);
	static void _fellow_gi_material_changed(Instance *p_instance);
	static void _fellow_gi_defer(Instance *p_instance, const AABB &p_aabb);
	static AABB _fellow_gi_take_pending(Instance *p_instance, const AABB &p_aabb);
	void _fellow_gi_changes_for_view(Scenario *p_scenario, RID p_viewport, const Ref<RenderSceneBuffers> &p_render_buffers);

	/* FellowEngine directional shadow cache (docs/decisions/0004-directional-shadow-cache.md) */

	enum FellowCascadeMode : uint8_t {
		FELLOW_CASCADE_STOCK, // cache off / not applicable: stock rendering
		FELLOW_CASCADE_FALLBACK, // cache wanted but not available this frame: stock rendering
		FELLOW_CASCADE_CACHED, // copy the cache, draw dynamic casters on top
		FELLOW_CASCADE_REBUILD, // re-render static casters into the cache, then as CACHED
	};

	struct FellowDirShadowCache {
		struct Cascade {
			bool valid = false;
			real_t texel = 0.0; // light-space texel size (square), lattice unit
			int64_t ix = 0; // cache origin on the texel lattice
			int64_t iy = 0;
			int32_t size = 0; // cache size in texels (cascade_size + 2 * guard)
			int32_t cascade_size = 0;
			int32_t guard = 0;
			real_t z_near_plane = 0.0; // light-space z of the cache's near plane (towards the light)
			real_t z_far_plane = 0.0; // light-space z of the cache's far plane
			Basis light_basis;
			uint32_t visible_layers = 0;
			uint32_t caster_mask = 0;
			Vector3 build_cam_pos;
			real_t lod_travel = 0.0;
			uint64_t build_frame = 0;
			uint64_t last_event_seq = 0; // invalidation events up to this sequence number were checked
			uint64_t last_promotion_frame = 0;
			uint32_t promotable = 0; // from the previous frame's cull
			float miss_ema = 0.0; // fraction of recent frames not served from the cache
			uint32_t cooldown = 0; // frames left in stock mode after thrashing
			real_t zoom_texel = 0.0; // cascade texel size when it last changed (zoom / FOV animation detection)
			int32_t zoom_n = 0;
			uint64_t zoom_frame = 0; // frame of the last texel size change
			bool cost_checked = false; // the cost gate has evaluated the current build
			uint32_t cache_casters = 0; // casters rendered into the current build
			bool stock_measured = false; // stock_casters is known for the current build
			uint32_t stock_casters = 0; // of those, casters stock would draw (camera-dependent tight culling)
			uint64_t uneconomic_until = 0; // stock while the cascade stays in the evaluated volume, until this frame
		};

		Cascade cascades[RendererSceneRender::MAX_DIRECTIONAL_LIGHT_CASCADES];
		int64_t cache_id = -1;
		uint64_t last_used_frame = 0;
		RID scenario;
		Basis last_light_basis;
		uint64_t light_basis_changed_frame = 0;
	};

	// viewport -> light instance -> cache
	HashMap<RID, HashMap<RID, FellowDirShadowCache>> fellow_dir_shadow_caches;
	int64_t fellow_dir_shadow_cache_next_id = 0;
	bool fellow_tighter_caster_culling = true; // project setting at startup (diagnostic toggle can turn it off)
	int fellow_rebuild_budget = 0; // rebuilds left in the current frame
	uint64_t fellow_budget_frame = 0;

	struct FellowCascadeCandidate {
		int shadow = -1;
		int cascade = -1;
		float priority = 0.0; // lower = more urgent
		bool forced = false;
		uint8_t kind = 0; // 0 forced, 1 proactive, 2 promotion
	};

	struct FellowCascadeWork {
		// filled by _light_instance_setup_directional_shadow, consumed after culling
		FellowDirShadowCache *cache = nullptr;
		Vector3 cam_pos;
		real_t t = 0.0;
		int64_t ix = 0;
		int64_t iy = 0;
		int32_t n = 0;
		bool regular = true; // rect is exactly n texels of size t
		real_t z_max = 0.0; // stock near plane (light-space z)
		real_t z_min = 0.0; // stock far plane
		real_t zfar = 0.0;
		Basis basis;
		Vector3 x_vec, y_vec, z_vec;
	} fellow_cascade_work[RendererSceneRender::MAX_DIRECTIONAL_LIGHTS][RendererSceneRender::MAX_DIRECTIONAL_LIGHT_CASCADES];

	void _fellow_shadow_instance_changed(Instance *p_instance) const;
	void _fellow_shadow_fading(Instance *p_instance, bool p_directional) const; // decision 0260
	bool _fellow_shadow_cache_events_hit(const Scenario *p_scenario, const FellowDirShadowCache::Cascade &p_cascade, const Vector3 &p_x, const Vector3 &p_y, const Vector3 &p_z, uint64_t p_frame) const;
	void _fellow_shadow_cache_decide(int p_shadow_index, uint64_t p_frame, uint32_t p_visible_layers, Scenario *p_scenario);
	void _fellow_shadow_cache_fill_render_data(int p_shadow_index, int p_cascade, RendererSceneRender::RenderShadowData &r_data, uint64_t p_frame);
	void _fellow_shadow_cache_gc(uint64_t p_frame, bool p_free_all);

	// FellowEngine positional shadow cache (docs/decisions/0373-positional-shadow-cache.md): an omni or spot light's
	// static casters kept per shadow map face (the renderer's FellowShadowCache); when the light's shadow is drawn
	// again, each face is copied from it and only the other casters are drawn over the copy.
	enum FellowPosShadowMode : int8_t {
		FELLOW_POS_SPOT,
		FELLOW_POS_DUAL_PARABOLOID,
		FELLOW_POS_CUBE,
	};
	struct FellowPosShadowCache {
		int64_t cache_id = -1;
		RID scenario;
		bool valid = false;
		bool rebuilding = false; // the faces are re-made in the current draw of the light
		bool promote = false; // casters that became static were drawn over the copy: take them in at a redraw
		uint64_t build_frame = 0; // casters unchanged since build_frame - static_frames are in the faces
		uint64_t last_event_seq = 0; // invalidation events up to this sequence number were checked
		uint64_t last_used_frame = 0;
		uint64_t light_changed_frame = 0; // the light's own parameters below last changed (drawn the stock way since)
		Vector3 build_cam_pos;
		// What the faces were made for (the light's parameters, unchanged since light_changed_frame).
		Transform3D light_transform;
		real_t range = 0.0;
		real_t spot_angle = 0.0;
		int8_t mode = -1; // FellowPosShadowMode
		bool reverse_cull_face = false;
		uint32_t caster_mask = 0;
		uint32_t visible_layers = 0;
	};
	// shadow atlas -> light instance -> cache
	HashMap<RID, HashMap<RID, FellowPosShadowCache>> fellow_pos_shadow_caches;
	bool fellow_pos_cache_frame_on = false; // the cache may be used in this render_scene() (main viewport render)
	uint64_t fellow_pos_cache_gc_frame = 0;

	FellowPosShadowCache *_fellow_pos_shadow_cache_prepare(Instance *p_instance, FellowPosShadowMode p_mode, const Transform3D &p_light_transform, RID p_shadow_atlas, Scenario *p_scenario, uint32_t p_visible_layers, const Vector3 &p_cam_pos);
	// Splits a face's casters: static ones of the cache into r_data.fellow.cache_instances (from p_all, before the
	// camera-dependent caster culling: the cache outlives the camera); returns whether p_instance is in the cache.
	void _fellow_pos_shadow_collect_static(const PagedArray<Instance *> &p_all, const Instance *p_light, uint32_t p_visible_layers, const FellowPosShadowCache *p_cache, RendererSceneRender::RenderShadowData &r_data) const;
	_FORCE_INLINE_ bool _fellow_pos_shadow_in_cache(const Instance *p_instance, const FellowPosShadowCache *p_cache, uint64_t p_frame, uint32_t &r_promotable) const;
	void _fellow_pos_shadow_cache_fill(FellowPosShadowCache *p_cache, bool p_rebuild, uint32_t p_promotable, RendererSceneRender::RenderShadowData &r_data);
	void _fellow_pos_shadow_cache_gc(uint64_t p_frame, bool p_free_all);
	void _fellow_shadow_events_gc(Scenario *p_scenario, uint64_t p_frame);

	_FORCE_INLINE_ bool _light_instance_update_shadow(Instance *p_instance, const Transform3D p_cam_transform, const Projection &p_cam_projection, bool p_cam_orthogonal, bool p_cam_vaspect, RID p_shadow_atlas, Scenario *p_scenario, float p_screen_mesh_lod_threshold, uint32_t p_visible_layers = 0xFFFFFF);

	RID _render_get_environment(RID p_camera, RID p_scenario);
	RID _render_get_compositor(RID p_camera, RID p_scenario);

	struct Cull {
		struct Shadow {
			RID light_instance;
			uint32_t caster_mask;
			struct Cascade {
				Frustum frustum;

				Projection projection;
				Transform3D transform;
				real_t zfar;
				real_t split;
				real_t shadow_texel_size;
				real_t bias_scale;
				real_t range_begin;
				Vector2 uv_scale;

				// FellowEngine directional shadow cache, decided per frame before culling.
				uint8_t fellow_mode = 0; // FellowCascadeMode
				uint64_t fellow_build_frame = 0; // casters unchanged since before this frame are in the cache
				Frustum fellow_cache_frustum; // cache volume (rebuild only)
				SafeNumeric<uint32_t> fellow_promotable; // static-eligible casters still drawn per frame
				SafeNumeric<uint32_t> fellow_dynamic; // casters drawn per frame on top of the cache
				bool fellow_measure_stock = false; // cost gate: count the cached casters stock would draw this frame
				SafeNumeric<uint32_t> fellow_stock_static; // that count

			} cascades[RendererSceneRender::MAX_DIRECTIONAL_LIGHT_CASCADES]; //max 4 cascades
			uint32_t cascade_count;
			bool fellow_skip = false; // milestone 258: the virtual shadow map stands in: no casters culled, no passes

		} shadows[RendererSceneRender::MAX_DIRECTIONAL_LIGHTS];

		uint32_t shadow_count;

		struct SDFGI {
			//have arrays here because SDFGI functions expects this, plus regions can have areas
			AABB region_aabb[SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE]; //max 3 regions per cascade
			uint32_t region_cascade[SDFGI_MAX_CASCADES * SDFGI_MAX_REGIONS_PER_CASCADE]; //max 3 regions per cascade
			uint32_t region_count = 0;

			uint32_t cascade_light_index[SDFGI_MAX_CASCADES];
			uint32_t cascade_light_count = 0;

		} sdfgi;

		SpinLock lock;

		Frustum frustum;
	} cull;

	struct VisibilityCullData {
		uint64_t viewport_mask;
		Scenario *scenario = nullptr;
		Vector3 camera_position;
		uint32_t cull_offset;
		uint32_t cull_count;
	};

	void _visibility_cull_threaded(uint32_t p_thread, VisibilityCullData *cull_data);
	void _visibility_cull(const VisibilityCullData &cull_data, uint64_t p_from, uint64_t p_to);
	template <bool p_fade_check>
	_FORCE_INLINE_ int _visibility_range_check(InstanceVisibilityData &r_vis_data, const Vector3 &p_camera_pos, uint64_t p_viewport_mask);

	struct CullData {
		Cull *cull = nullptr;
		Scenario *scenario = nullptr;
		RID shadow_atlas;
		Transform3D cam_transform;
		uint32_t visible_layers;
		Instance *render_reflection_probe = nullptr;
		const RendererSceneOcclusionCull::HZBuffer *occlusion_buffer;
		const Projection *camera_matrix;
		uint64_t visibility_viewport_mask;
		// FellowEngine contribution culling (decision 0121): a mesh or MultiMesh node is not drawn by the camera when its
		// bounding sphere's radius r (half its box's diagonal) satisfies r^2 < a * z^2 + b, z its center's depth along
		// fellow_contribution_forward from the camera (a = k^2 / (1 + k^2) for a perspective camera, b = k^2 for an
		// orthogonal one, k the threshold over the projection's x scale); off when both are 0.
		Vector3 fellow_contribution_forward;
		real_t fellow_contribution_a = 0.0;
		real_t fellow_contribution_b = 0.0;
		// Directional shadow casters: not drawn into a cascade when their box's diagonal is below this many of its texels.
		real_t fellow_caster_texels = 0.0;
	};

	void _scene_cull_threaded(uint32_t p_thread, CullData *cull_data);
	// FellowEngine (decision 0016): cull ranges processed by the render thread with worker tasks helping.
	FellowParallelFor *fellow_cull_parallel = nullptr; // shared with the render lists (FellowParallelFor::shared_acquire())
	CullData *fellow_cull_data = nullptr;
	// cpu/cull_ranges_per_thread: the instances are culled in this many more (smaller) ranges than stock's one per
	// thread, for a better balance (visible instances cost more than the others, and instances are stored by creation
	// order, often spatially); the ranges' results are merged in order, as stock merges its ranges'.
	LocalVector<InstanceCullResult> fellow_cull_ranges;
	uint32_t fellow_cull_range_count = 0;
	static void _fellow_scene_cull_range(void *p_self, uint32_t p_range);
	static void _fellow_scene_cull_merge(void *p_self, uint32_t p_kind);
	void _scene_cull(CullData &cull_data, InstanceCullResult &cull_result, uint64_t p_from, uint64_t p_to);
	static void _scene_particles_set_view_axis(RID p_particles, const Vector3 &p_axis, const Vector3 &p_up_axis);
	_FORCE_INLINE_ bool _visibility_parent_check(const CullData &p_cull_data, const InstanceData &p_instance_data);

	bool _render_reflection_probe_step(Instance *p_instance, int p_step);

	void _render_scene(const RendererSceneRender::CameraData *p_camera_data, const Ref<RenderSceneBuffers> &p_render_buffers, RID p_environment, RID p_force_camera_attributes, RID p_compositor, uint32_t p_visible_layers, RID p_scenario, RID p_viewport, RID p_shadow_atlas, RID p_reflection_probe, int p_reflection_probe_pass, float p_screen_mesh_lod_threshold, float p_window_output_max_value, bool p_using_shadows = true, RenderingServerTypes::RenderInfo *r_render_info = nullptr);
	void render_empty_scene(const Ref<RenderSceneBuffers> &p_render_buffers, RID p_scenario, RID p_shadow_atlas, float p_window_output_max_value);

	void render_camera(const Ref<RenderSceneBuffers> &p_render_buffers, RID p_camera, RID p_scenario, RID p_viewport, Size2 p_viewport_size, uint32_t p_jitter_phase_count, float p_screen_mesh_lod_threshold, RID p_shadow_atlas, Ref<XRInterface> &p_xr_interface, float p_window_output_max_value, RenderingServerTypes::RenderInfo *r_render_info = nullptr);
	float fellow_contribution_fraction = 0.0f; // decision 0121, for the cameras the viewport renders next
	virtual void fellow_set_contribution_fraction(float p_fraction) { fellow_contribution_fraction = p_fraction; }
	void update_dirty_instances() const;

	void render_particle_colliders();
	virtual void render_probes();

	TypedArray<Image> bake_render_uv2(RID p_base, const TypedArray<RID> &p_material_overrides, const Size2i &p_image_size);
	PackedByteArray bake_render_area_light_atlas(const TypedArray<RID> &p_area_light_textures, const TypedArray<Rect2> &p_area_light_atlas_texture_rects, const Size2i &p_size, int p_mipmaps);

	//pass to scene render

	/* ENVIRONMENT API */

#ifdef PASSBASE
#undef PASSBASE
#endif

#define PASSBASE scene_render

	PASS1(voxel_gi_set_quality, RSE::VoxelGIQuality)

	/* SKY API */

	PASS0R(RID, sky_allocate)
	PASS1(sky_initialize, RID)

	PASS2(sky_set_radiance_size, RID, int)
	PASS2(sky_set_mode, RID, RSE::SkyMode)
	PASS2(sky_set_material, RID, RID)
	PASS4R(Ref<Image>, sky_bake_panorama, RID, float, bool, const Size2i &)

	// Compositor effect

	PASS0R(RID, compositor_effect_allocate)
	PASS1(compositor_effect_initialize, RID)

	PASS1RC(bool, is_compositor_effect, RID)

	PASS2(compositor_effect_set_enabled, RID, bool)
	PASS3(compositor_effect_set_callback, RID, RSE::CompositorEffectCallbackType, const Callable &)
	PASS3(compositor_effect_set_flag, RID, RSE::CompositorEffectFlags, bool)

	// Compositor

	PASS0R(RID, compositor_allocate)
	PASS1(compositor_initialize, RID)

	PASS1RC(bool, is_compositor, RID)

	PASS2(compositor_set_compositor_effects, RID, const TypedArray<RID> &)

	// Environment

	PASS0R(RID, environment_allocate)
	PASS1(environment_initialize, RID)

	PASS1RC(bool, is_environment, RID)

	// Background
	PASS2(environment_set_background, RID, RSE::EnvironmentBG)
	PASS2(environment_set_sky, RID, RID)
	PASS2(environment_set_sky_custom_fov, RID, float)
	PASS2(environment_set_sky_orientation, RID, const Basis &)
	PASS2(environment_set_bg_color, RID, const Color &)
	PASS3(environment_set_bg_energy, RID, float, float)
	PASS2(environment_set_canvas_max_layer, RID, int)
	PASS6(environment_set_ambient_light, RID, const Color &, RSE::EnvironmentAmbientSource, float, float, RSE::EnvironmentReflectionSource)
	PASS2(environment_set_camera_feed_id, RID, int)

	PASS1RC(RSE::EnvironmentBG, environment_get_background, RID)
	PASS1RC(RID, environment_get_sky, RID)
	PASS1RC(float, environment_get_sky_custom_fov, RID)
	PASS1RC(Basis, environment_get_sky_orientation, RID)
	PASS1RC(Color, environment_get_bg_color, RID)
	PASS1RC(float, environment_get_bg_energy_multiplier, RID)
	PASS1RC(float, environment_get_bg_intensity, RID)
	PASS1RC(int, environment_get_canvas_max_layer, RID)
	PASS1RC(RSE::EnvironmentAmbientSource, environment_get_ambient_source, RID)
	PASS1RC(Color, environment_get_ambient_light, RID)
	PASS1RC(float, environment_get_ambient_light_energy, RID)
	PASS1RC(float, environment_get_ambient_sky_contribution, RID)
	PASS1RC(RSE::EnvironmentReflectionSource, environment_get_reflection_source, RID)

	// Tonemap
	PASS4(environment_set_tonemap, RID, RSE::EnvironmentToneMapper, float, float)
	PASS2(environment_set_tonemap_agx_contrast, RID, float)
	PASS1RC(RSE::EnvironmentToneMapper, environment_get_tone_mapper, RID)
	PASS1RC(float, environment_get_exposure, RID)
	PASS3RC(float, environment_get_white, RID, bool, float)

	// Fog
	PASS11(environment_set_fog, RID, bool, const Color &, float, float, float, float, float, float, float, RSE::EnvironmentFogMode)

	PASS1RC(bool, environment_get_fog_enabled, RID)
	PASS1RC(Color, environment_get_fog_light_color, RID)
	PASS1RC(float, environment_get_fog_light_energy, RID)
	PASS1RC(float, environment_get_fog_sun_scatter, RID)
	PASS1RC(float, environment_get_fog_density, RID)
	PASS1RC(float, environment_get_fog_sky_affect, RID)
	PASS1RC(float, environment_get_fog_height, RID)
	PASS1RC(float, environment_get_fog_height_density, RID)
	PASS1RC(float, environment_get_fog_aerial_perspective, RID)
	PASS1RC(RSE::EnvironmentFogMode, environment_get_fog_mode, RID)

	PASS2(environment_set_volumetric_fog_volume_size, int, int)
	PASS1(environment_set_volumetric_fog_filter_active, bool)

	// Depth Fog
	PASS4(environment_set_fog_depth, RID, float, float, float)
	PASS1RC(float, environment_get_fog_depth_curve, RID)
	PASS1RC(float, environment_get_fog_depth_begin, RID)
	PASS1RC(float, environment_get_fog_depth_end, RID)

	// Volumentric Fog
	PASS14(environment_set_volumetric_fog, RID, bool, float, const Color &, const Color &, float, float, float, float, float, bool, float, float, float)

	PASS1RC(bool, environment_get_volumetric_fog_enabled, RID)
	PASS1RC(float, environment_get_volumetric_fog_density, RID)
	PASS1RC(Color, environment_get_volumetric_fog_scattering, RID)
	PASS1RC(Color, environment_get_volumetric_fog_emission, RID)
	PASS1RC(float, environment_get_volumetric_fog_emission_energy, RID)
	PASS1RC(float, environment_get_volumetric_fog_anisotropy, RID)
	PASS1RC(float, environment_get_volumetric_fog_length, RID)
	PASS1RC(float, environment_get_volumetric_fog_detail_spread, RID)
	PASS1RC(float, environment_get_volumetric_fog_gi_inject, RID)
	PASS1RC(float, environment_get_volumetric_fog_sky_affect, RID)
	PASS1RC(bool, environment_get_volumetric_fog_temporal_reprojection, RID)
	PASS1RC(float, environment_get_volumetric_fog_temporal_reprojection_amount, RID)
	PASS1RC(float, environment_get_volumetric_fog_ambient_inject, RID)

	// Glow
	PASS13(environment_set_glow, RID, bool, Vector<float>, float, float, float, float, RSE::EnvironmentGlowBlendMode, float, float, float, float, RID)

	PASS1RC(bool, environment_get_glow_enabled, RID)
	PASS1RC(Vector<float>, environment_get_glow_levels, RID)
	PASS1RC(float, environment_get_glow_intensity, RID)
	PASS1RC(float, environment_get_glow_strength, RID)
	PASS1RC(float, environment_get_glow_bloom, RID)
	PASS1RC(float, environment_get_glow_mix, RID)
	PASS1RC(RSE::EnvironmentGlowBlendMode, environment_get_glow_blend_mode, RID)
	PASS1RC(float, environment_get_glow_hdr_bleed_threshold, RID)
	PASS1RC(float, environment_get_glow_hdr_luminance_cap, RID)
	PASS1RC(float, environment_get_glow_hdr_bleed_scale, RID)
	PASS1RC(float, environment_get_glow_map_strength, RID)
	PASS1RC(RID, environment_get_glow_map, RID)

	PASS1(environment_glow_set_use_bicubic_upscale, bool)

	// SSR
	PASS6(environment_set_ssr, RID, bool, int, float, float, float)

	PASS1RC(bool, environment_get_ssr_enabled, RID)
	PASS1RC(int, environment_get_ssr_max_steps, RID)
	PASS1RC(float, environment_get_ssr_fade_in, RID)
	PASS1RC(float, environment_get_ssr_fade_out, RID)
	PASS1RC(float, environment_get_ssr_depth_tolerance, RID)

	PASS1(environment_set_ssr_half_size, bool)
	PASS1(environment_set_ssr_roughness_quality, RSE::EnvironmentSSRRoughnessQuality)

	// SSAO
	PASS10(environment_set_ssao, RID, bool, float, float, float, float, float, float, float, float)

	PASS1RC(bool, environment_get_ssao_enabled, RID)
	PASS1RC(float, environment_get_ssao_radius, RID)
	PASS1RC(float, environment_get_ssao_intensity, RID)
	PASS1RC(float, environment_get_ssao_power, RID)
	PASS1RC(float, environment_get_ssao_detail, RID)
	PASS1RC(float, environment_get_ssao_horizon, RID)
	PASS1RC(float, environment_get_ssao_sharpness, RID)
	PASS1RC(float, environment_get_ssao_direct_light_affect, RID)
	PASS1RC(float, environment_get_ssao_ao_channel_affect, RID)

	PASS6(environment_set_ssao_quality, RSE::EnvironmentSSAOQuality, bool, float, int, float, float)

	// SSIL
	PASS6(environment_set_ssil, RID, bool, float, float, float, float)

	PASS1RC(bool, environment_get_ssil_enabled, RID)
	PASS1RC(float, environment_get_ssil_radius, RID)
	PASS1RC(float, environment_get_ssil_intensity, RID)
	PASS1RC(float, environment_get_ssil_sharpness, RID)
	PASS1RC(float, environment_get_ssil_normal_rejection, RID)

	PASS6(environment_set_ssil_quality, RSE::EnvironmentSSILQuality, bool, float, int, float, float)

	// SDFGI

	PASS11(environment_set_sdfgi, RID, bool, int, float, RSE::EnvironmentSDFGIYScale, bool, float, bool, float, float, float)

	PASS1RC(bool, environment_get_sdfgi_enabled, RID)
	PASS1RC(int, environment_get_sdfgi_cascades, RID)
	PASS1RC(float, environment_get_sdfgi_min_cell_size, RID)
	PASS1RC(bool, environment_get_sdfgi_use_occlusion, RID)
	PASS1RC(float, environment_get_sdfgi_bounce_feedback, RID)
	PASS1RC(bool, environment_get_sdfgi_read_sky_light, RID)
	PASS1RC(float, environment_get_sdfgi_energy, RID)
	PASS1RC(float, environment_get_sdfgi_normal_bias, RID)
	PASS1RC(float, environment_get_sdfgi_probe_bias, RID)
	PASS1RC(RSE::EnvironmentSDFGIYScale, environment_get_sdfgi_y_scale, RID)

	PASS1(environment_set_sdfgi_ray_count, RSE::EnvironmentSDFGIRayCount)
	PASS1(environment_set_sdfgi_frames_to_converge, RSE::EnvironmentSDFGIFramesToConverge)
	PASS1(environment_set_sdfgi_frames_to_update_light, RSE::EnvironmentSDFGIFramesToUpdateLight)

	// Adjustment
	PASS7(environment_set_adjustment, RID, bool, float, float, float, bool, RID)

	PASS1RC(bool, environment_get_adjustments_enabled, RID)
	PASS1RC(float, environment_get_adjustments_brightness, RID)
	PASS1RC(float, environment_get_adjustments_contrast, RID)
	PASS1RC(float, environment_get_adjustments_saturation, RID)
	PASS1RC(bool, environment_get_use_1d_color_correction, RID)
	PASS1RC(RID, environment_get_color_correction, RID)

	PASS3R(Ref<Image>, environment_bake_panorama, RID, bool, const Size2i &)

	PASS3(screen_space_roughness_limiter_set_active, bool, float, float)
	PASS1(sub_surface_scattering_set_quality, RSE::SubSurfaceScatteringQuality)
	PASS2(sub_surface_scattering_set_scale, float, float)

	PASS1(positional_soft_shadow_filter_set_quality, RSE::ShadowQuality)
	PASS1(directional_soft_shadow_filter_set_quality, RSE::ShadowQuality)

	PASS2(sdfgi_set_debug_probe_select, const Vector3 &, const Vector3 &)

	/* Render Buffers */

	PASS0R(Ref<RenderSceneBuffers>, render_buffers_create)
	PASS1(gi_set_use_half_resolution, bool)

	/* Misc */
	PASS1(set_debug_draw_mode, RSE::ViewportDebugDraw)

	PASS1(decals_set_filter, RSE::DecalFilter)
	PASS1(light_projectors_set_filter, RSE::LightProjectorFilter)
	PASS1(lightmaps_set_bicubic_filter, bool)
	PASS1(material_set_use_debanding, bool)

	virtual void update();

	bool free(RID p_rid);

	void set_scene_render(RendererSceneRender *p_scene_render);

	virtual void update_visibility_notifiers();

	/* INTERPOLATION */

	void update_interpolation_tick(bool p_process = true);
	void update_interpolation_frame(bool p_process = true);
	virtual void set_physics_interpolation_enabled(bool p_enabled);

	struct InterpolationData {
		bool interpolation_enabled = false;
	} _interpolation_data;

	RendererSceneCull();
	virtual ~RendererSceneCull();
};
