# FellowEngine — milestone 384 report (MultiMesh instance ranges on Mobile)

Status: **FINAL** (2026-12-10). Branch `fellow/geometry`. Decision 0541. The cloud container; no GPU.

## What

Milestone 383 (decision 0540) found that only Forward+ applies a MultiMesh's per-instance ranges, the distances over
which each instance is drawn. It applies them by culling the instances on the GPU. On Mobile two nodes had to fall
back:
* `FellowTerrain3D`'s foliage drew no impostors;
* `FellowHLOD3D` merged its meshes instead of instancing them, and drew no impostors.

This milestone brings the ranges to Mobile.

### The ranges in the vertex shader

The range is a test per instance, and Mobile's vertex shader already reads each instance's transform.
* **The record.** For a MultiMesh with a range, the renderer writes a record into one more slot of the camera list's
  instance buffer. The record holds the mesh's box centre, the shrinking distance and the range's squared ends. The
  draw finds the slot through a field stock leaves unused.
* **The test.** The vertex shader measures each instance's box centre from the main camera, as Forward+ does. Outside
  the range it moves the vertex out of the view, so the triangles are clipped. Over the last metres before the end it
  shrinks the instance, as Forward+ does (decision 0172).
* **Whole MultiMeshes left out.** A MultiMesh whose box lies wholly out of its range is not drawn at all, so a foliage
  cell beyond the impostor distance costs its meshes nothing. In the foliage scene below, 19 of a frame's 50 ranged
  MultiMeshes are left out this way.
* **No dithered band.** Mobile has no dithered fades. Each instance switches where Forward+'s two fades cross, so it
  is drawn once, as a mesh or as an impostor.

The terrain's impostors and the HLOD's instanced proxies and impostors are back on Mobile. Compatibility keeps
milestone 383's fallback, and the configuration warnings now name Forward+ or Mobile.

### Impostors baked on Mobile

Impostors are baked from two views of each direction: the albedo, and the normals. The normals come from Forward+'s
normal buffer, which Mobile does not draw, so on Mobile every view's normals were one flat colour. An HLOD's impostors
were lit as flat, darker discs. On Mobile the baker now draws the mesh again for the normal view, with a material that
writes the view-space normal, into a linear HDR viewport. A sphere's bake on Mobile against Forward+'s:
* albedo: 0.331 levels apart;
* normals: 48.6 → **0.236** levels apart.

The material's normal map is not in it.

## Checks

On lavapipe. Forward+'s pictures are identical before and after.

| scene, Mobile against Forward+ | before (milestone 383) | after |
|---|---|---|
| a foliage kind handing over to impostors at 18 m, shrinking out before 45 m | 6.791 levels, 11 773 px | **0.512 levels, 605 px** (the band, dithered on Forward+) |
| an HLOD of 600 meshes, proxies from 12 m, impostors from 30 m | 0.736 levels, 1 110 px | **0.458 levels, 2 px** |

"px" counts the pixels more than 16 levels off. In the HLOD scene the ranges alone, with impostors still baked from
the missing normal buffer, gave 1.214 levels and 3 143 px.

* **The node check** (milestone 383's): on Mobile the HLOD builds its instanced proxy again (64 members), and the
  terrain makes its 2 720 impostor instances, as on Forward+. The HLOD's configuration warning is gone on Mobile and
  stays on Compatibility.
* **The suite.**
  * A new scene, `impostors`: the foliage kind on a sunlit terrain, in the base and Mobile groups. Mobile is 0.941
    levels and 378 px from Forward+, all in the band.
  * `geometry` (an HLOD town and a MultiMesh of 4 000) is now in the Mobile group too.
  * The whole suite passes: 93 scenes, 92 identical, `sdfgi_gather/gi_cover` 1 level off in 0.1 % of its pixels, within
    its known tolerance; 23 minutes.
* **The cost is not measured.** That needs a GPU, which is not used by the owner's decision.
  * A drawn MultiMesh with a range runs every instance's vertices, with a few operations more per vertex.
  * Other MultiMeshes pay one read and a branch per vertex; other meshes pay nothing.

## Next

* The terrain's grass blades on Mobile: the strand rasterizer already draws there (milestone 382), and the meshes'
  range now works.
* Dithered fades on Mobile (decisions 0256 and 0257), for the HLOD's members and the impostors' band.
* Volumetric fog on Mobile: the largest gap left in milestone 383's survey.
