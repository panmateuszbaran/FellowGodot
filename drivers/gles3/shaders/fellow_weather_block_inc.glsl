// FellowEngine weather (milestones 365 and 391): the Compatibility renderer's FellowWeatherBlock, read by the wind's
// plants in the vertex stage (decision 0522) and by the weather on surfaces in the fragment stage (decision 0548): the
// same declaration in both (servers/rendering/fellow_compatibility_wind.h's Block). FellowWeatherData holds the members
// the RenderingDevice renderers' shared code reads from theirs (renderer_rd/shaders/fellow_weather_data_inc.glsl).
struct FellowWeatherData {
	vec4 wind;
	vec4 wind2;
	vec4 wind_prev;
	vec4 wind2_prev;
	vec4 wind_time;
	vec4 params; // wetness, puddles, rain (0: no ripples here), time
	vec4 occlusion; // origin x, origin z, 1 / width x, 1 / width z
	vec4 occlusion2; // origin y, half height, enabled, bias
	vec4 ripples;
	vec4 snow; // cover, sparkle, depth (m), tracks (none here)
	vec4 tracks;
	vec4 frost; // ice, hoarfrost, drying patches, slush
	vec4 slant; // the drops' drift per metre of fall (x, z), how slanted the shelter is
	// Milestone 428 (decision 0586): the weathering (FellowCompatibilityWind::Block's, as RendererRD::FellowWeather's).
	vec4 weathering; // strength, streaks, 1 / streak length, damp
	vec4 weathering2; // damp height, patina, cull mask (a float), seed
	vec4 weathering3; // the stain's colour
	vec4 weathering4; // the damp's colour, the layers' overlap
	vec4 weathering_occ; // 1 / the layers' width x, z
	vec4 weathering_occ2; // their base (m), a layer's height (m), their count, texels a metre
	vec4 weathering_centers[8]; // the layers' centres (xz), two a vector
};

/* clang-format off */
layout(std140) uniform FellowWeatherBlock { // ubo:15
	FellowWeatherData data;
	vec4 pushers_info;
	vec4 pushers_bounds;
	vec4 pushers_bounds_prev;
	vec4 trample;
	vec4 pushers[48];
	vec4 light_function[3]; // milestone 401: x and y (axes over the tile, offset), the light's index and strength
	vec4 decals[320]; // milestone 403: 32 decals of 10 vectors (FellowCompatibilityWind::Block's decals)
	vec4 volumetric_fog[3]; // milestone 411: the volumetric fog's volume (FellowCompatibilityWind::Block's volumetric_fog)
	vec4 light_grid[2]; // milestone 414: the light grid's tiles, bins and lights (FellowCompatibilityWind::Block's light_grid)
	vec4 rainbow[2]; // milestone 418: the rainbow's anti-sun, its distance and light (FellowCompatibilityWind::Block's rainbow)
} fellow_weather;
/* clang-format on */
