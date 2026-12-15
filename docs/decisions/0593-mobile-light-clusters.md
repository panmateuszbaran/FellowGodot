# 0593 — the Mobile renderer lights every pixel from Forward+'s light clusters

Status: **KEEP** (`lights/mobile_clusters`, off, start-up) · Branch `fellow/geometry` · Code:
* `servers/rendering/renderer_rd/forward_mobile/render_forward_mobile.{h,cpp}`: the clusters built each frame, the
  lights added as the light buffers are filled, the buffer and its layout in the render pass's uniform set;
* `servers/rendering/renderer_rd/shaders/forward_mobile/scene_forward_mobile{,_inc}.glsl`: the cluster loops
  (`FELLOW_MOBILE_CLUSTERS`);
* `servers/rendering/fellow_settings.{h,cpp}`.

Check: the regression suite's `mobile_clusters` group.

## Problem

The gap analysis after milestone 434 measured the Mobile renderer against Forward+ for the first time since milestone
385. With its volumetric fog option, its mean outside the GI scenes was 2.88 levels, five times Compatibility's. Two
scenes made most of it:
* `many_lights`: 61.9 levels, a street of 128 omni and 32 spot lights over a road and two façades of one mesh each;
* `many_lights_fog`: 38.4 levels, the same street in volumetric fog.

Mobile lights an object with at most 8 omni and 8 spot lights. Its cull chooses them by their distance to the object's
centre and packs their indices in the instance's data. A long road or façade gets the 8 lights nearest its middle, so
most of the street stays dark. This is stock Compatibility's limit, which decision 0571's grid removed there. Forward+
reads every light from its clusters: the screen's tiles × 32 depth slices, a bit for each light whose range reaches
them.

Mobile renders through the RenderingDevice, so it has Forward+'s cluster builder (`ClusterBuilderRD`, raster and
compute passes). It never built clusters.

## Change

`rendering/fellow/lights/mobile_clusters` (off, read at start-up). With it:
* **The clusters.** Each frame Mobile builds them as Forward+ does:
  * it begins them before filling the light buffers;
  * it adds each omni, spot and area light as `LightStorage::update_light_buffers()` places it
    (`setup_added_light()`, which Mobile now overrides), so a light's cluster index is its buffer index;
  * it bakes them before any draw.

  The render buffers keep the builder, and set it up again when their size changes; the shared shaders are made once.
  The depth slices are stock's 32 linear ones.
* **The shader.** A define, `FELLOW_MOBILE_CLUSTERS`, adds the cluster buffer and its layout to the render pass's set
  (bindings 36 and 37). In a colour pass the omni and spot loops walk the pixel's cluster, its depth slice's range and
  bit masks, as Forward+'s do:
  * the light's cull mask against the instance's layers;
  * a baked light skipped on a lightmapped object;
  * then `light_process_omni()` and `light_process_spot()` as before (shadows, projectors, soft shadows).

  The object's own lists stay for passes without clusters: a reflection probe's faces, several views, vertex lighting.
  The layout's second word is 0 there.
* Up to 256 lights of each kind, Mobile's light buffers.

The volumetric fog keeps its own single cluster (decision 0546). Its froxels already walk every light that reaches the
fog. Off, the shader is stock's after preprocessing and nothing is built.

## Measurements

Every base scene on Mobile (lavapipe, full precision, its volumetric fog on) against Forward+'s goldens, levels mean
(pixels more than 16 levels off):

| scene | before | with this option |
|---|---:|---:|
| `many_lights` | 61.948 (126 434) | **1.072** (0) |
| `many_lights_fog` | 38.404 (118 230) | **0.920** (0) |

* **The other 59 scenes are identical** with and without the option: none has more than 8 lights of a kind on an object,
  and their lights come out in the same order.
* **Mobile's mean without the GI scenes** goes from 2.88 to 1.16; 48 of the 61 scenes are within 2 levels (46 before).
* **`many_lights`**: the road and the façades are lit along their whole length, as on Forward+.

The suite's new `mobile_clusters` group has `many_lights`, `many_lights_fog`, `lights` and `shadowed_street`.

No GPU here, so the cost is counted, not measured. Each frame the cluster builder's passes run: a raster pass of the
lights' shapes over the cluster grid and a store pass. On a phone this is the main cost to measure. Each lit pixel walks
its cluster's masks; an object no longer has to fit 8 lights.

The suite: 297 of 298 scenes (4 new: the `mobile_clusters` group) identical to their goldens and `gi_cover` 1 level off
in 0.08 % of its pixels (SDFGI's known variation); every other picture unchanged, the Mobile groups included; the
release template's pictures identical to the editor build's; no errors; 106 minutes.

## Decision

KEEP, off by default: it adds the cluster passes to every frame, which a phone has to pay. A scene with more lights on
an object than 8 of a kind needs it to look as it does on Forward+.
