// FellowEngine weather (decision 0124): the scene shaders' FellowWeatherData (Forward+'s binding 49, Mobile's 26: milestone
// 364), the head of the weather's uniform block (servers/rendering/renderer_rd/effects/fellow_weather.h's UBO).
struct FellowWeatherData {
	vec4 params; // wetness, puddles, rain, time
	vec4 occlusion; // origin x, origin z, 1 / width x, 1 / width z
	vec4 occlusion2; // origin y, half height, enabled, bias
	vec4 ripples; // 1 / tile, strength
	// The wind (decision 0125), this frame's and the previous one's (motion vectors).
	vec4 wind; // direction x, direction z, speed (m/s), gustiness
	vec4 wind2; // the gusts' offset along the wind (m), 1 / gust size, flutter, enabled
	vec4 wind_prev;
	vec4 wind2_prev;
	vec4 wind_time; // this frame's and the previous frame's time of the wind (s)
	vec4 snow; // the snow's cover (0-1), its sparkle (decision 0128), its depth (m), tracks on (decision 0130)
	vec4 tracks; // the tracks' window: centre x, z (m), 1 / side (m), half its side less a margin (m)
	vec4 cloud_shadow; // the clouds' shadow map (decision 0133): centre x, z (m), 1 / side (1/m), strength
	vec4 cloud_shadow2; // the sun's directional light index, its direction's x / y and z / y, the ground's height (m)
	vec4 cloud_shadow3; // beyond the map: the sun's share there (the clear sky's share); the sky light's cover
	vec4 frost; // decision 0136: how much of the wet surfaces' water is ice (0..1), the hoarfrost (0..1); z: decision 0138's drying patches (0..1); w: decision 0140's slush (0..1)
	vec4 slant; // decision 0139: the rain's drift per metre of fall (x, z), how slanted the shelter is (0..1)
	vec4 weathering; // decision 0332: strength, streaks, 1 / streak length (1/m), damp
	vec4 weathering2; // damp height (m), patina, cull mask (a float), seed
	vec4 weathering3; // stain colour (rgb): what a full streak multiplies the albedo by
	vec4 weathering4; // damp colour (rgb); the layers' overlap (m)
	vec4 weathering_occ; // its layers (binding 55): 1 / their width x, 1 / their width z
	vec4 weathering_occ2; // their base (m), a layer's height (m), the layers' count (0: none drawn), texels per metre
	vec4 weathering_centers[8]; // each layer's centre (x, z): layer 2i in .xy, 2i + 1 in .zw
};
