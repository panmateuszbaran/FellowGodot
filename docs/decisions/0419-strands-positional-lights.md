# 0419 — The hair's strands lit by omni and spot lights

Status: **KEEP** (wherever `FellowHair3D.render_mode` is STRANDS) · Branch `fellow/geometry` · Code:
`servers/rendering/renderer_rd/shaders/effects/fellow_strands.glsl` (`shade()`, `hair_light()`, `positional_shadow()`),
`effects/fellow_strands.{h,cpp}` (each hair's list of lights in `begin_frame()`), `storage_rd/light_storage.h`
(`fellow_get_positional_spheres()`), `forward_clustered/render_forward_clustered.cpp` (`_fellow_render_strands`: the
light buffers and the shadow atlas) · Check: `bench/hair_check.gd --lamp=2 [--lamp_spot=1] [--lamp_shadow=1]
[--lamp_block=1] [--self_shadow=1]` on lavapipe, ribbons against strands

## Problem

Decision 0418's strands were lit by the directional lights and the environment only: under a lamp at night (the
showcase's lanterns, a torch) the hair would get the ambient light alone while the ribbons' material is lit by every
light of the scene shader's clusters.

## Change

* Each frame, for each hair drawn, the omni and spot lights of the scene shader's buffers whose range reaches the hair's
  bounding sphere and whose cull mask has the node's layers: the first eight in the buffers' order (nearest the camera
  first), in the hair's uniform buffer (`LightStorage::fellow_get_positional_spheres()`: their view-space positions and
  ranges, as `update_light_buffers()` left them).
* Each segment end lit by them as by the directional lights (the ribbons' material, now one function `hair_light()` for
  every light): attenuated as the scene shader's (range, decay, the spot's cone), the hair's deep opacity when it was
  made for that light (milestone 149's flag), and their shadows: one tap of the positional shadow atlas — the omni
  light's dual paraboloid, the spot's projection — 3 mm towards the light, with the directional maps' falloff (1/e at
  6.7 mm behind the nearest caster).

## Checks (lavapipe, 960 × 540, `hair_check.gd`, TAA)

An omni lamp 2 m away where the sun was (the sun off), the hair shadowing itself from it (`--self_shadow=1`), the lamp
with shadows; the hair's mean levels (R, G, B) in the views' crops, ribbons → strands:

| view | omni lamp | spot lamp |
|---|---|---|
| back | 86.6 77.6 74.1 → 86.0 79.1 77.3 | 86.4 77.4 73.9 → 85.8 78.9 77.1 |
| side | 93.9 83.9 79.3 → 90.9 82.2 78.4 | 93.4 83.5 78.9 → 90.3 81.6 77.9 |
| front | 116.8 118.2 126.0 → 116.5 117.8 125.7 | 116.6 118.0 125.9 → 116.3 117.7 125.6 |

The lamp's shadow map: with shadows against without, the strands' pictures differ by 950-1 500 pixels (the head's shadow
on the hair behind it).

A board half way between the lamp and the head, over half of it (`--lamp_block=1`, the lamp with shadows): the shadow
falls on the same strands with the ribbons and with the strands (the side view's hair in it, the front view's left;
pictures), the means within 1-5 levels:

| view | omni lamp | spot lamp |
|---|---|---|
| back | 78.0 68.5 64.6 → 78.6 71.3 69.2 | 78.0 68.5 64.6 → 78.0 70.6 68.5 |
| side (in the board's shadow) | 35.5 28.8 26.3 → 33.7 27.8 26.0 | 35.4 28.7 26.2 → 33.7 27.8 26.0 |
| front | 92.3 97.0 107.6 → 91.4 96.2 107.1 | 92.3 97.0 107.6 → 91.4 96.2 107.1 |

Figure: `docs/showcase/hair_strands_lamp_m279.jpg`. The regression suite: 49 of 49 exact (`hair_strands`, lit by its
sun and sky alone, the same bits through the refactored shading).

## Decision

KEEP: the strands are lit by the lights the ribbons are lit by — directional, omni and spot, with their shadows — to
within a few levels of the ribbons' means.
