# 0541 — MultiMesh instance ranges on Mobile, in the vertex shader

Status: **KEEP** · Branch `fellow/geometry` · Code:
* `servers/rendering/renderer_rd/forward_mobile/render_forward_mobile.{h,cpp}`: `_fill_render_list()` leaves out a
  MultiMesh wholly out of its range; `_fill_instance_data()` writes the records;
* `shaders/forward_mobile/scene_forward_mobile{,_inc}.glsl`: the vertex shader applies them;
* `servers/rendering/fellow_settings.{h,cpp}`: `Fellow::instance_ranges()`, two counters;
* `modules/fellow_world/fellow_impostor_baker.cpp`: normals baked without a normal buffer;
* `fellow_hlod_3d.cpp`, `fellow_terrain_3d.cpp`: configuration warnings.

Check: the `impostors` scene (new) and `geometry` on Mobile against Forward+; two scenes and a bake (below); the
regression suite.

## Problem

Decision 0540 (milestone 383) found that only Forward+ applies a MultiMesh's per-instance ranges
(`RenderingServer.fellow_instance_set_instance_range()`, decision 0122), through its GPU culling of the instances
(decision 0034). On Mobile the nodes that hand instances over by range therefore fall back:
* `FellowTerrain3D`'s foliage draws no impostors: its meshes run on to the range, and each cell ends whole at the range
  plus one cell;
* `FellowHLOD3D` merges every mesh per cell instead of instancing the repeated ones, and draws no impostors.

Mobile is the renderer for weaker GPUs, and these are the scenes where it needs impostors most. Decision 0540 named
the proper fix: porting Forward+'s culling to Mobile. That is about 500 lines of compute and compaction, indirect draws
and the barriers around them, in a renderer that merges its passes.

## Change

A range is a test per instance. Mobile's vertex shader already reads each instance's transform, so it can make the
test itself.

* **The record.** `_fill_instance_data()` handles the camera's lists (opaque and transparent; not the shadows', as on
  Forward+). For each element of a 3D MultiMesh with a range it uses one more slot in the list's instance buffer,
  after the elements. The slot holds:
  * the mesh's box centre;
  * the shrinking's distance (decision 0172);
  * the range's squared ends.

  The element's `InstanceData.padding.x`, which stock does not use, holds the slot's index + 1. It is now zeroed for
  every element; before, it was left unset.
* **The test.** It is compiled under `sc_multimesh()`, so other shaders are unchanged. When the element has a record,
  the vertex shader:
  * places the instance's box centre in the world (the node's and the instance's transforms);
  * measures its distance from the main camera, as Forward+'s culling does;
  * outside the range, moves the vertex outside the view and its depth range, so that its triangles are clipped;
  * within the shrinking's distance before the range's end, scales the instance about its origin, as Forward+'s
    compaction does.
* **Whole MultiMeshes left out.** `_fill_render_list()` checks each MultiMesh's box against its range in the camera's
  passes. A box that lies wholly before the range's start, or wholly beyond its end, holds no instance to draw. Such a
  MultiMesh is not drawn at all, so its vertices are not run only to be clipped. A foliage cell beyond the impostor
  distance therefore costs its meshes nothing, and one near the camera costs nothing in impostors.
* **No dithered fades.** Mobile has no dithered fades (decisions 0256 and 0257). Each range ends at its own ends,
  without the margins, which is where Forward+'s two fades cross. The meshes are drawn up to the impostor distance and
  the impostors from it, so each instance is drawn once.
* **`Fellow::instance_ranges()`** is true for Forward+ with MultiMesh culling, and for Mobile, while FellowEngine's
  geometry is on.
  * Mobile gets back the terrain's impostors and the HLOD's instanced proxies and impostors.
  * Compatibility keeps decision 0540's fallback.
  * The configuration warnings now name Forward+ or Mobile.
* **The impostor baker's normals.** Mobile draws no normal buffer, so `Viewport.DEBUG_DRAW_NORMAL_BUFFER` drew one
  flat colour per view, and impostors baked on Mobile were lit as flat discs. On Mobile the baker now draws the
  subject a second time, on a render layer of its own, for the normal view. That copy uses an unshaded material that
  writes the view-space normal as Forward+'s normal buffer does. It is drawn into a linear HDR viewport, so the values
  arrive as they are. The material's normal map is not in it.
* **Counters.** `RenderingServer.fellow_get_stats()` gains `geometry_mobile_range_draws` (MultiMeshes drawn with a
  range record) and `geometry_mobile_range_skips` (MultiMeshes left out).

## Measurements

All on lavapipe (the cloud's CPU). Forward+'s pictures are identical before and after, to the bit.

**The terrain's foliage.** One kind, 0.5 m green boxes on 128 m of flat terrain. It hands over at 18 m to a stand-in
impostor (a blue quad), with a 2 m dithered band on each side, and shrinks out over the last 6 m of its 45 m range. The
picture is 640 × 360; the values are against Forward+'s picture.

| Mobile | levels, mean | pixels more than 16 levels off |
|---|---:|---:|
| milestone 383 (decision 0540: no impostors) | 6.791 | 11 773 |
| this change | **0.512** | **605** |

The remaining pixels are the band, where Forward+ dithers and Mobile switches. In a frame, 31 of the kind's MultiMeshes
are drawn with a record and 19 are left out whole.

**An HLOD.** A `FellowHLOD3D` over 600 spheres and boxes: instanced proxies from 12 m, impostors from 30 m. The values
are against Forward+'s picture.

| Mobile | levels, mean | pixels more than 16 levels off |
|---|---:|---:|
| milestone 383 (merged proxies, no impostors) | 0.736 | 1 110 |
| ranges, impostors baked with the normal buffer's view | 1.214 | 3 143 |
| this change (normals baked) | **0.458** | **2** |

**A bake.** A sphere's impostor, 4 × 4 views of 64 px, baked on Mobile against the same bake on Forward+:

| atlas | levels, mean | largest difference |
|---|---:|---:|
| albedo | 0.331 | 2 |
| normals, before | 48.6 | 252 |
| normals, after | **0.236** | **2** |

**The node check** (decision 0540's). On Mobile the HLOD builds 1 instanced proxy (64 members) and the terrain makes
2 720 impostor instances, as Forward+ does. Compatibility still merges, with no impostors. `fellow_agent.py check`:
the HLOD's configuration warning is gone on Mobile (1 → 0) and stays on Compatibility (1).

**The suite.**
* `impostors` (new: the foliage scene's kind on a sunlit terrain) is blessed for Forward+ and Mobile. Mobile against
  Forward+: 0.941 levels, 378 pixels (the band).
* `geometry` is now in the Mobile group: 0.856 levels and 1 pixel from Forward+. This is the same picture Mobile drew
  when its proxies' instances were all drawn (milestone 382): the proxies are the meshes they replace.
* The whole suite: 93 scenes, 92 identical, `sdfgi_gather/gi_cover` 1 level off in 0.1 % of its pixels, within its known
  tolerance; 23 minutes.

**The cost is not measured.** Measuring it needs a GPU, which is not used by the owner's decision.
* For a drawn MultiMesh with a range, every instance's vertices run. The shader adds two reads (the same for the whole
  draw), a transform of a point and a comparison per vertex.
* Other MultiMeshes add one read and a branch per vertex. Other meshes add nothing.
* Against decision 0540's fallback, the vertex work is no larger: the meshes were drawn to the range there too, but
  every instance was also rasterised as a mesh.

## Decision

KEEP.

What was rejected:
* **Porting Forward+'s culling.** It would also save the vertex work of instances out of range. But it needs compute
  dispatches, a compaction and indirect draws between Mobile's merged passes, for a test that fits in the vertex
  shader. Leaving out whole MultiMeshes saves the largest part of that work.
* **The record in the element's own free fields** (`padding`, the `.w` of the compressed box). They hold four values,
  and the mesh's centre and the shrinking need more. Half floats would round a range's ends by up to half a metre at a
  kilometre.
* **A storage buffer of its own.** It would cost a binding in Mobile's render pass set, which mobile GPUs limit. The
  instance buffer is bound already.
