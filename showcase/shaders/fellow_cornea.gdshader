shader_type spatial;
// Milestone 454 (decision 0612): the eye's cornea, drawn over the eye as its material's next pass (FellowPerson
// ._wet_eyes). Only what it reflects: alpha 0 with premultiplied alpha adds its reflections over the iris and the
// sclera, which show through it unchanged. It draws on the cornea's island of the eye's UVs, which the eye's own material
// cuts away (MakeHuman's high-poly eyes: a shell bulging over the iris, UVs in the corner from 0.88).
render_mode blend_premul_alpha, depth_draw_never, cull_back, specular_schlick_ggx;

uniform vec2 cornea_uv_min = vec2(0.87);
// A tear film's: a mirror, the sun's reflection a sharp point.
uniform float cornea_roughness : hint_range(0.0, 1.0) = 0.03;
// Its reflectance at normal incidence, ((1.376 - 1) / (1.376 + 1))^2 = 0.025, as Godot's 0.16 SPECULAR^2.
uniform float cornea_specular : hint_range(0.0, 1.0) = 0.395;

void fragment() {
	if (UV.x < cornea_uv_min.x || UV.y < cornea_uv_min.y) {
		discard;
	}
	ALBEDO = vec3(0.0);
	METALLIC = 0.0;
	ROUGHNESS = cornea_roughness;
	SPECULAR = cornea_specular;
	ALPHA = 0.0;
}
