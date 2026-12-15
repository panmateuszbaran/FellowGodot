# 0589 — FellowHair3D's strands on the Compatibility renderer: the ribbons with the strands' coverage, blended

Status: **KEEP** (the node's `render_mode`, as on the other renderers) · Branch `fellow/geometry` · Code:
`modules/fellow_fluid/fellow_hair_3d.{h,cpp}` (the blended variant of the ribbons' shader, when it is used, the warning)
· Check: `hair_strands` in the regression suite's `compatibility` and `compatibility_linear_blending` groups

## Problem

`FellowHair3D.render_mode = RENDER_MODE_STRANDS` (decision 0418) draws the strands with FellowEngine's compute strand
rasterizer: lines of their true width, their coverage summed in each pixel. Forward+ and Mobile have it; Compatibility
has no compute shaders. There the node drew its ribbons (decision 0248), with a configuration warning.

The ribbons are made for TAA. A ribbon is at least a pixel wide, and a thinner strand's coverage becomes its alpha,
dithered by alpha hashing. Compatibility has no TAA, so the dither stays as noise. The suite's `hair_strands` was 1.26
levels from Forward+ with every Compatibility option: sparse, grainy hair where Forward+ draws smooth, dense hair.

The ribbons were also not as wide as meant on Compatibility. Their pixel size divides by the projection's y scale, which
is negative where the picture is drawn flipped. Compatibility always draws it flipped, so `max(width, pixel)` kept the
true width, and the ribbons were drawn under a pixel wide. Forward+ in the suite has the same sign, so its ribbons
(`hair`) were drawn the same way.

## Change

No option: the node's render mode asks for the strands, as on the other renderers.

* **On Compatibility with Render Mode Strands**, the ribbons' material is a blended variant of the shader. The ribbons
  mode, Forward+'s and Mobile's are unchanged, bit for bit.
  * The pixel's size uses the projection's y scale's absolute value.
  * Each ribbon is drawn a few pixels wide about its strand's line. Each pixel gets the coverage decision 0587's blades
    get, the rasterizer's own: the strand's true width, box-filtered over at least 1.2 pixels along the screen's minor
    axis, its area kept, times the tips' fade.
  * The pixels are blended over the scene (`blend_mix`, no depth write) in place of the alpha hash. With
    `shading/compatibility_linear_blending` (decision 0588) they are blended in linear light, as the rasterizer's
    optical depths sum.
  * Light, colour and occlusion are the ribbons' material's, as the rasterizer's are. The ribbons still cast the
    shadows.
* Changing the render mode switches the shader.
* The configuration warning for Compatibility is gone. The one for MSAA and XR on the other renderers stays.

**Not changed:** the ribbons mode's pixel size, though its sign makes the ribbons thinner than decision 0248 meant
wherever the picture is flipped. With the absolute value, Forward+'s `hair` changes in 3 % of its pixels: wider ribbons,
more dithered, which only TAA resolves. Whether to change the ribbons everywhere is left for a milestone with TAA in
its check.

## Measurements

`hair_strands` against Forward+'s golden (lavapipe), 512 × 288, levels mean (pixels more than 16 levels off):

| Compatibility | before (dithered ribbons) | **after** |
|---|---:|---:|
| every option | 1.262 (3 244) | **0.603** (790) |
| every option and `compatibility_linear_blending` | 1.262 | **0.424** (241) |
| stock | 10.548 (40 041) | **9.817** (38 230) |

The hair is smooth and dense where Forward+'s is, with the same light. Stock Compatibility's figure is its known
brightness of a sunlit scene with shadows (decision 0552). `hair` (the ribbons mode) is unchanged on every renderer, and
so is Forward+'s `hair_strands`.

No GPU here, so the cost is counted, not measured: the ribbons are drawn 1.5 × their width plus 2.5 pixels wide, a few
times as many fragments as before, each blended.

The suite: 280 of 281 scenes (2 new: `hair_strands` in the `compatibility` and `compatibility_linear_blending` groups)
identical to their goldens and `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every other
picture unchanged, `hair` (the ribbons mode) on every renderer included; the release template's pictures identical to
the editor build's; no errors; 87 minutes.

## Decision

KEEP.
