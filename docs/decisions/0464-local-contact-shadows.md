# 0464 — Contact shadows for omni and spot lights

Status: **KEEP as an option** (`rendering/fellow/post/contact_shadows/local_lights`, off, read every frame; changes the
image) · Branch `fellow/geometry` · Code: `servers/rendering/fellow_settings*.{h,cpp}`, `storage_rd/light_storage.cpp`
(a light's contact shadows in its LightData's `pad[1]`), `forward_clustered/render_forward_clustered.*` (the depth
pre-pass's copy, binding 64, the specialization bit `fellow_contact_local`, the march's parameters in the implementation
data), `scene_shader_forward_clustered.h`, `scene_forward_clustered{,_inc}.glsl` (`fellow_contact_local()`),
`scene_forward_lights_inc.glsl` (`light_process_omni()`, `light_process_spot()`) · Check: `benchmarks/tools/spot_vsm/`
(`--contact=1`) on lavapipe; the regression suite's new group `contact_local`; job m313a on the RTX

## Problem

Decision 0107 gave the sun screen-space contact shadows: what its shadow map's texels and bias lose where objects touch
(feet on the ground, a box on a floor). Omni and spot lights have none, and their shadows come from the atlas (1024
texels a spot light, a quarter of that an omni light's face) or from their virtual maps (decision 0459), both with a
bias: under the osteria's chandelier and candles the cups stand on the tables, the people sit on the benches, with light
under them. Unreal gives every light a contact shadow length. The gap analysis after milestone 307 put it third.

## Change

`rendering/fellow/post/contact_shadows/local_lights` (off). Every omni and spot light with shadows: in the opaque colour
pass, where its shadow leaves light, the shadow is multiplied (with the light's shadow opacity) by decision 0107's march
towards the light — `contact_shadows/steps` steps over `contact_shadows/length` (cut to 0.9 of the distance to the
light), in clip space from the fragment's view-space position, each step compared with the depth pre-pass: a surface in
front of the march by more than a bias (1 cm + 0.2 % of the distance) and less than two steps' change of depth (at least
`contact_shadows/thickness`) shadows the fragment; the start dithered per pixel and frame. The depth buffer is the
opaque pass's attachment, so the march reads a copy of it made after the pre-pass (R32F, 8 MB at 1080p; only in frames
with an omni or spot light). Needs the depth pre-pass, no MSAA, one view; transparent surfaces have none (they are not
in the pre-pass). The march has no side effects (decision 0463: an atomic in the opaque pass costs its early depth test).

## Measurements

Lavapipe, the regression suite's scenes with the option (512 × 288, against their goldens): `soft_lights` 479 pixels
darker (61 by more than 8 levels: under the boxes and the red ball on the floor), `spot_shadows` 360 (the fence's and the
poles' feet), `lights` 1. The lab at 960 × 540 (`spot_vsm.gd --contact=1`, the atlas): the fence's slats each with a
dark foot, the ball's contact with the floor darker, the poles' bases; no lit face darkened by itself.

RTX 5070 Ti Laptop (job m313a), the osteria inside at 1080p (its chandelier, four candles, the fire: two of them with
shadows), the GPU's mean over 600 frames, four runs interleaved (the first of each arm compiling its pipelines left
out): through the atlas 8.44-9.50 ms → with the contact shadows 9.32-10.04 (+0.6 ms on average); through the virtual
maps (decision 0463) 11.33-12.32 → 11.63-12.87 (+0.6). The job's frames (inside by day and night, from the door at
night, without and with; fetched after the laptop came back): no artifact — no lit face darkened, no halo; what differs
most is not the option's (the table candles' flicker, its phases random each run, and the fire); at the people's feet
under the chandelier the change is barely visible at 1080p — its own soft shadow is already dark there.

## Decision

KEEP as an option (off): it changes the image. The cost is the march's 8 depth fetches for every pixel a shadowed
local light reaches and leaves lit — about 0.6 ms in the osteria. Open: a light's own contact length (Unreal's per light)
instead of the sun's setting for all.
