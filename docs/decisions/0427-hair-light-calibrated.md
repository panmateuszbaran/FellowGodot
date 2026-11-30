# 0427 — The hair's light against a matte surface: its lobes cut, its light from behind shadowed

Status: **KEEP** (FellowHair3D's look: both render modes; the regression goldens `hair` and `hair_strands` blessed) ·
Branch `fellow/geometry` · Code: `modules/fellow_fluid/fellow_hair_3d.cpp` (the ribbons' material, `light()`),
`servers/rendering/renderer_rd/shaders/effects/fellow_strands.glsl` (`hair_light()`) · Check:
`bench/hair_light_check.gd` (new) on lavapipe, the regression suite, `person_look.gd`

## Problem

Decision 0426 found the showcase people's strands three to four times lighter than their cards, and turning the
strands' `specular_strength` from 0.5 to 0.15 hardly changed them. Decision 0402 had found the same hair model's two
lobes on the people's cards making "white blotches". Nothing had measured FellowHair3D's light against a surface of
the same colour.

## The check

`bench/hair_light_check.gd`: a card (a quad, `StandardMaterial3D` of the colour, roughness 0.8) and a curtain of
straight vertical strands of the same colour (FellowHair3D from `guide_shapes`, not simulated, no colour variation or
root occlusion) side by side in one plane facing the camera; one directional light of energy 1 from in front, from the
side (60° across the strands), from above (45°, along them) or from behind; or the ambient light alone; the linear tone
mapper. Mean linear colour over each; the strands' luminance over the card's (dark brown, sRGB 0.25, 0.18, 0.13):

| light | before | after |
|---|---|---|
| front | 3.28 | 1.12 |
| side | 7.83 | 2.41 |
| above, along the strands | 0.52 | 0.50 |
| the ambient light alone | 0.85 | 0.85 |
| from behind | (card unlit) 0.059 | 0.059 |
| from behind, a box between the light and both (shadows on) | 0.0235 | 0 |

The ribbons and the strands measure the same (within 0.5 %). Before: the narrow white lobe peaked at
0.12 × `specular_strength` × π times the light (0.19 at 0.5: about five times a hair fibre's surface reflection, which
peaks at a few per cent), and Kajiya-Kay's lobes have no falloff around the strand, so a whole curtain lit across its
strands sat at the peak — the white over the colour made dark hair blond. The coloured lobe (1.2 × the colour) was
twice the diffuse light. And the light through the hair from behind took half the light whatever its shadow said:
behind the box (the head, to hair seen from the front with a light behind it) the strands still got 40 % of it.

## Change

Both render modes (the ribbons' material and the strand rasterizer's `hair_light()`, kept the same):

* the white lobe 0.025 (was 0.12) and the coloured lobe 0.3 (was 1.2) at the same `specular_strength`: hair facing a
  light about as bright as a matte surface of its colour (1.1), a little more where its highlight runs;
* the light through the hair from behind shadowed and attenuated as the light on it (`ATTENUATION`; it was
  `mix(ATTENUATION, 1, 0.5)`, which for an omni or spot light also kept half of the light out to its range's end).

## Checks

* The regression suite: `hair` and `hair_strands` differ (the strands browner, their grey sheen gone; looked at, then
  blessed); the other 47 exact.
* Giulia from behind (`person_look.gd --view=hair --strands=2`, decision 0426's guides, the sun behind her right): the
  white patches on the lit side of her head gone, her hair as brown as her cards' with the strands' detail. Figure
  `docs/showcase/hair_light_m287.jpg` (the check's pictures before and after above).
* The faces with the key light from the side (`--view=face --light=key`): Marco's and Rosa's strands still lighter than
  their cards. Not the lobes then: Kajiya-Kay's diffuse lights a strand across the light fully (a strand on top of the
  head under a low side light: 0.8 of the light, the card's surface 0.37), the people have no self-shadow (`self_shadow`
  is the player's), and their cards render far darker than their texture's colour (their layers shading each other).
  The showcase's strands stay off (decision 0426).

## Decision

KEEP: FellowHair3D's light measured against a matte surface and brought near it; the light from behind no longer
passes through what shadows the hair. The look of every FellowHair3D changes (browner, less sheen); a hairstyle that
wants its old shine raises `specular_strength` (about four times).
