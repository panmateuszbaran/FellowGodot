# 0414 — Micro-shadows: a material's AO shadows grazing direct light

Status: **KEEP** as an option (off by default; the showcase on; milestone 273: the omni and spot lights too) · Branch `fellow/geometry` · Setting:
`rendering/fellow/shading/micro_shadows` · Code: `scene_forward_clustered.glsl` (the material's AO kept before SSAO,
`fellow_material_ao`; the directional lights' loop), `scene_data_inc.glsl` and `render_scene_data_rd.{h,cpp}`
(`SCENE_DATA_FLAGS_FELLOW_MICRO_SHADOWS`), `fellow_settings.{h,cpp}` · Check: `climb_look.gd` on the RTX (the opaque
pass; pictures by day, at night, at the osteria's door, by the hay cart), the regression suite

## Problem

A normal map turns a surface's relief towards and away from the light, but nothing in it casts a shadow: the joints
between the showcase's ashlar blocks and the gaps between its setts stay lit under a grazing sun or moon wherever their
normals face it, and the relief reads flatter than it is (at night the osteria's walls show their joints as bright
lines). The materials carry their relief's occlusion (the photographed textures' AO, `facade_pbr.gdshader`'s cavity),
but Godot applies it to the ambient light and, uniformly, to a share of the direct light (`AO_LIGHT_AFFECT`).

## Change

The directional lights' light at a pixel times saturate(|N.L| + 2 AO² − 1), N the shading normal and AO the material's
own (its AO output, before SSAO): the micro-shadowing of "The Technical Art of Uncharted 4" (SIGGRAPH 2016), the cone
of directions a cavity of that occlusion leaves open. Where AO is 1 nothing changes; a cavity facing the light keeps
it; a cavity the light grazes goes dark. Materials without AO look the same. A scene data flag (no new shader
variant); off, the shader as before.

## Checks (RTX 5070 Ti Laptop, 1920 × 1080, the showcase)

* The opaque pass on the square by day: 3.48 ms without, 3.48-3.55 ms with (the runs' spread).
* Pictures without, with, without again (`docs/showcase/micro_shadows_m272.jpg`): by day the façades' joints and the
  left house's face under the grazing sun darker, the blocks standing out (2.51 levels on average against 0.20 between
  two runs without; the frame 1.7 % darker); by the hay cart the setts' gaps (1.44 against 0.03); at the osteria's door
  at night the joints no longer bright lines under the moon (1.46 against 0.32); the square at night as before (0.40
  against 0.33).
* The regression suite (off): 48 of 48 exact.

## Decision

KEEP as an option, off by default (it changes the look of every material with AO); the showcase on. The directional
lights only — the omni and spot lights not yet (milestone 273: those too).

## Later

Milestone 273: the omni and spot lights too (the material's AO through a global that `scene_forward_lights_inc.glsl`'s
functions read in Forward+, the mobile renderer untouched). RTX, the showcase at night: the lamps' light on the bell
tower's base and on the osteria's walls dark in the joints as the moon's (the square at night 0.89 levels on average
against 0.35 between two runs without; the osteria's door 1.58 against 0.38); the opaque pass inside the osteria
2.917-2.920 ms without, 2.918 ms with; on the square at night 3.39-3.42 ms without, 3.43-3.45 ms with (the runs' spread).
The regression suite (off): 48 of 48 exact.
