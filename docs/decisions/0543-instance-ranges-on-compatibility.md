# 0543 — MultiMesh instance ranges on Compatibility, in the vertex shader

Status: **KEEP** · Branch `fellow/geometry` · Code:
* `drivers/gles3/rasterizer_scene_gles3.{h,cpp}`: `_fill_render_list()` leaves out a MultiMesh wholly out of its
  range; `_render_list_template()` sets each instanced draw's range;
* `drivers/gles3/shaders/scene.glsl`: the vertex shader applies it;
* `servers/rendering/fellow_settings.h`: `Fellow::instance_ranges()`;
* `modules/fellow_world/fellow_terrain_3d.cpp`: the blades still need a rendering device; warnings;
* `fellow_hlod_3d.cpp`: its warning.

Check: the foliage and HLOD scenes on Compatibility against Forward+, an impostor baked there, the `geometry` and
`impostors` scenes in the Compatibility group, the regression suite.

## Problem

Decision 0541 (milestone 384) brought MultiMesh instance ranges (decision 0122) to Mobile through its vertex shader. The
Compatibility renderer, the web's and the weakest GPUs', still drew every instance, so decision 0540's fallback stayed
there:
* `FellowTerrain3D`'s foliage drew no impostors;
* `FellowHLOD3D` merged every mesh per cell, and drew no impostors.

Compatibility's vertex shader reads each instance's transform as Mobile's does, so the same test fits.

## Change

* **The range** is set per draw as two uniforms of the instancing variants:
  * `fellow_instance_range`: the mesh's box centre, and the shrinking's distance (decision 0172);
  * `fellow_instance_range_ends`: the squared start and end.

  They are set only in the camera's passes (colour, depth pre-pass, motion vectors), not the shadows' or a bake's, as
  on Forward+. Every instanced draw sets them, zeros when it has no range: a GL program keeps a uniform's last value.
* **The test** is Mobile's (decision 0541), in the GLSL ES vertex shader:
  * the instance's box centre is measured from the main camera (`main_cam_inv_view_matrix`, already in Compatibility's
    scene data);
  * out of the range the vertex is moved outside the view and its depth range;
  * within the last metres before the end the instance shrinks about its origin.

  Without a range, the instance's transform is multiplied in as before, so stock's arithmetic is unchanged.
* **Whole MultiMeshes left out.** As on Mobile, a MultiMesh whose box lies wholly out of its range is not put in the
  camera's lists.
* **`Fellow::instance_ranges()`** is now true on Compatibility while FellowEngine's geometry is on.
  * The terrain's foliage impostors and the HLOD's instanced proxies and impostors work there.
  * The HLOD's impostors are baked at run time, and the baker draws their normals as on Mobile: Compatibility has no
    normal buffer either.
* **The terrain's grass blades** need the strand rasterizer, which needs a rendering device. They stay off on
  Compatibility, and the configuration warning there remains.

## Measurements

On llvmpipe (Compatibility) against lavapipe (Forward+), 640 × 360.

**The terrain's foliage** (decision 0541's scene: boxes handing over at 18 m to blue impostor quads, shrinking out
before 45 m):

| Compatibility | levels from Forward+, mean | pixels more than 16 levels off |
|---|---:|---:|
| without ranges (decision 0540: meshes to the range) | 6.896 | 11 773 |
| this change | **0.648** | **605** |

**An HLOD** (600 meshes, instanced proxies from 12 m, impostors from 30 m):
* Compatibility builds its instanced proxy and bakes the impostors.
* The picture changes from the fallback's in the far rows only: 0.265 levels, 1 209 pixels.
* Both are about 18 levels from Forward+'s, which is Compatibility's own lighting of the ground.

**The impostor baked on Compatibility**, against the same bake on Forward+:
* the albedo atlas is 0.123 levels apart (at most 1);
* the normal atlas, within the coverage, is 0.615 levels apart, with 32 pixels more than 16 off (at the edges).

**The node check** (decision 0540's): on Compatibility the HLOD builds 1 instanced proxy (64 members) instead of a
merged one, and the terrain makes its 2 720 impostor instances. `fellow_agent.py check`:
* the HLOD's warning is gone on Compatibility;
* a kind with grass blades still warns there.

**The suite.**
* `geometry` and `impostors` are in the Compatibility group now, blessed and drawn the same on a second run.
* The whole suite: 97 scenes, all identical; 26 minutes.

**The cost is not measured** (no GPU): two uniforms per instanced draw; per vertex of a drawn ranged MultiMesh, a
transform of a point and a comparison.

## Decision

KEEP. The instance ranges, the impostors and the HLOD's instancing are now on all three renderers. The dithered
hand-overs are still Forward+'s alone.
