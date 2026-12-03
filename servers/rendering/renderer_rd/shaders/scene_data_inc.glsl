// Scene data stores all our 3D rendering globals for a frame such as our matrices
// where this information is independent of the different RD implementations.
// This enables us to use this UBO in our main scene render shaders but also in
// effects that need access to this data.

#define SCENE_DATA_FLAGS_USE_AMBIENT_LIGHT (1 << 0)
#define SCENE_DATA_FLAGS_USE_AMBIENT_CUBEMAP (1 << 1)
#define SCENE_DATA_FLAGS_USE_REFLECTION_CUBEMAP (1 << 2)
#define SCENE_DATA_FLAGS_USE_ROUGHNESS_LIMITER (1 << 3)
#define SCENE_DATA_FLAGS_USE_FOG (1 << 4)
#define SCENE_DATA_FLAGS_USE_UV2_MATERIAL (1 << 5)
#define SCENE_DATA_FLAGS_USE_PANCAKE_SHADOWS (1 << 6)
#define SCENE_DATA_FLAGS_IN_SHADOW_PASS (1 << 7)
// FellowEngine (rendering/fellow/shadows/*): directional shadow sampling optimizations.
#define SCENE_DATA_FLAGS_FELLOW_SKIP_BACKFACING_SHADOW (1 << 8)
#define SCENE_DATA_FLAGS_FELLOW_SKIP_UNBLENDED_CASCADE (1 << 9)
#define SCENE_DATA_FLAGS_FELLOW_PCSS_BLEND_BAND (1 << 10)
#define SCENE_DATA_FLAGS_FELLOW_SKIP_BACKFACING_POSITIONAL (1 << 11)
#define SCENE_DATA_FLAGS_FELLOW_PCSS_DIRECTIONAL_PENUMBRA (1 << 12)
#define SCENE_DATA_FLAGS_FELLOW_SHADOW_MAX_MIP (1 << 13)
// FellowEngine (rendering/fellow/lights/cluster_depth_slices): logarithmic depth slices of the Forward+ clusters.
#define SCENE_DATA_FLAGS_FELLOW_CLUSTER_LOG_DEPTH (1 << 14)
// FellowEngine (rendering/fellow/lights/zero_attenuation_skip): positional lights with zero attenuation return early.
#define SCENE_DATA_FLAGS_FELLOW_LIGHT_ZERO_ATTENUATION_SKIP (1 << 15)
// FellowEngine (rendering/fellow/shadows/positional_max_mip): the positional atlas's min/max pyramid is valid.
#define SCENE_DATA_FLAGS_FELLOW_POSITIONAL_SHADOW_MAX_MIP (1 << 16)
// FellowEngine: mix-blended fragments whose alpha is exactly 0 are discarded before lighting (they leave the target unchanged).
#define SCENE_DATA_FLAGS_FELLOW_BLENDED_ALPHA_ZERO_SKIP (1 << 17)
// FellowEngine (rendering/fellow/shading/micro_shadows, decision 0414): the material's AO shadows grazing direct light.
#define SCENE_DATA_FLAGS_FELLOW_MICRO_SHADOWS (1 << 18)
// FellowEngine (rendering/fellow/shadows/positional_soft_half_taps_temporal, decision 0450): under a temporal filter the
// omni and spot lights' soft shadows filter with every other tap.
#define SCENE_DATA_FLAGS_FELLOW_POSITIONAL_SOFT_HALF_TAPS (1 << 19)
// FellowEngine (rendering/fellow/lights/sphere_light_specular, decision 0453): sized positional lights' lobes as sphere lights'.
#define SCENE_DATA_FLAGS_FELLOW_SPHERE_LIGHT_SPECULAR (1 << 20)
// FellowEngine (rendering/fellow/lights/sun_disk_specular, decision 0455): the sun's lobe as its disk's.
#define SCENE_DATA_FLAGS_FELLOW_SUN_DISK_SPECULAR (1 << 21)
// FellowEngine (rendering/fellow/lights/sphere_light_diffuse, decision 0456): sized positional lights' N.L as a sphere's.
#define SCENE_DATA_FLAGS_FELLOW_SPHERE_LIGHT_DIFFUSE (1 << 22)
// FellowEngine (rendering/fellow/shadows/positional_receiver_plane, decision 0457): positional PCSS against the receiver's plane.
#define SCENE_DATA_FLAGS_FELLOW_POSITIONAL_RECEIVER_PLANE (1 << 23)

struct SceneData {
	mat4 projection_matrix;
	mat4 inv_projection_matrix;
	mat3x4 inv_view_matrix;
	mat3x4 view_matrix;

#ifdef USE_DOUBLE_PRECISION
	vec4 inv_view_precision;
#endif

	// only used for multiview
	mat4 projection_matrix_view[MAX_VIEWS];
	mat4 inv_projection_matrix_view[MAX_VIEWS];
	vec4 eye_offset[MAX_VIEWS];

	// Used for billboards to cast correct shadows.
	mat4 main_cam_inv_view_matrix;

	vec2 viewport_size;
	vec2 screen_pixel_size;

	// Use vec4s because std140 doesn't play nice with vec2s, z and w are wasted.
	vec4 directional_penumbra_shadow_kernel[32];
	vec4 directional_soft_shadow_kernel[32];
	vec4 penumbra_shadow_kernel[32];
	vec4 soft_shadow_kernel[32];

	vec2 shadow_atlas_pixel_size;
	vec2 directional_shadow_pixel_size;

	float radiance_pixel_size;
	float radiance_border_size;
	vec2 reflection_atlas_border_size;

	uint directional_light_count;
	float dual_paraboloid_side;
	float z_far;
	float z_near;

	float roughness_limiter_amount;
	float roughness_limiter_limit;
	float opaque_prepass_threshold;
	uint flags;

	mat3 radiance_inverse_xform;

	vec4 ambient_light_color_energy;

	float ambient_color_sky_mix;
	float fog_density;
	float fog_height;
	float fog_height_density;

	float fog_depth_curve;
	float fog_depth_begin;
	float fog_depth_end;
	float fog_sun_scatter;

	vec3 fog_light_color;
	float fog_aerial_perspective;

	float time;
	float taa_frame_count;
	vec2 taa_jitter;

	float emissive_exposure_normalization;
	float IBL_exposure_normalization;
	uint camera_visible_layers;
	float pass_alpha_multiplier;
};
