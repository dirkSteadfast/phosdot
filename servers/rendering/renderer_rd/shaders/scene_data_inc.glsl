// Scene data stores all our 3D rendering globals for a frame such as our matrices
// where this information is independent of the different RD implementations.
// This enables us to use this UBO in our main scene render shaders but also in
// effects that need access to this data.

#define SCENE_DATA_FLAGS_USE_AMBIENT_LIGHT (1 << 0)
#define SCENE_DATA_FLAGS_USE_AMBIENT_CUBEMAP (1 << 1)
#define SCENE_DATA_FLAGS_USE_REFLECTION_COLOR (1 << 2)
#define SCENE_DATA_FLAGS_USE_REFLECTION_CUBEMAP (1 << 3)
#define SCENE_DATA_FLAGS_USE_ROUGHNESS_LIMITER (1 << 4)
#define SCENE_DATA_FLAGS_USE_FOG (1 << 5)
#define SCENE_DATA_FLAGS_USE_UV2_MATERIAL (1 << 6)
#define SCENE_DATA_FLAGS_USE_PANCAKE_SHADOWS (1 << 7)
#define SCENE_DATA_FLAGS_IN_SHADOW_PASS (1 << 8)
#define SCENE_DATA_FLAGS_RETRO_VERTEX_SNAP (1 << 9)
#define SCENE_DATA_FLAGS_RETRO_AFFINE (1 << 10)
#define SCENE_DATA_FLAGS_RETRO_COLOR_DEPTH (1 << 11)
#define SCENE_DATA_FLAGS_RETRO_DITHER (1 << 12)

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

	vec3 reflection_color;
	uint pad;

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

	vec2 retro_resolution;
	float retro_color_levels;
	float retro_pad;
	vec4 retro_dither_matrix[4];
};

#ifdef USE_RETRO_RENDERING

// Retro rendering's vertex snapping: the clip-space position moved to the top-left corner of its grid cell, counted from the
// picture's top-left (the projection says which way y goes).
vec4 retro_vertex_snap(SceneData data, vec4 position) {
	if (position.w <= 0.0) {
		return position;
	}
	bool down = data.projection_matrix[1][1] < 0.0;
	vec2 ndc = position.xy / position.w;
	vec2 cell = floor(vec2(ndc.x * 0.5 + 0.5, down ? ndc.y * 0.5 + 0.5 : 0.5 - ndc.y * 0.5) * data.retro_resolution + 1e-3) / data.retro_resolution;
	ndc = vec2(cell.x * 2.0 - 1.0, down ? cell.y * 2.0 - 1.0 : 1.0 - cell.y * 2.0);
	return vec4(ndc * position.w, position.zw);
}

// Retro rendering's colour depth: each channel truncated to one of 2^bits levels from 0 to 1 (k / (2^bits - 1)), an ordered dither
// offset (in levels) added by grid cell first where it dithers. The small bias keeps a value on a level from rounding below it.
vec3 retro_color_cut(SceneData data, vec3 color, bool dither, vec2 frag_coord) {
	float levels = data.retro_color_levels;
	vec3 c = color * levels + 1e-4;
	if (dither && bool(data.flags & SCENE_DATA_FLAGS_RETRO_DITHER)) {
		ivec2 cell = ivec2(floor(frag_coord * data.retro_resolution / data.viewport_size));
		c += data.retro_dither_matrix[cell.y & 3][cell.x & 3];
	}
	return clamp(floor(c), 0.0, levels) / levels;
}

#endif // USE_RETRO_RENDERING
