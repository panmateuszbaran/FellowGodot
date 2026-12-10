# FellowEngine — milestone 386 report (MultiMesh instance ranges on Compatibility)

Status: **FINAL** (2026-12-10). Branch `fellow/geometry`. Decision 0543. The cloud container; no GPU.

## What

Milestone 384 put the MultiMesh instance ranges into Mobile's vertex shader. This milestone does the same for the
Compatibility renderer, the one the web and the weakest GPUs use. Its vertex shader reads each instance's transform as
Mobile's does, so the same test fits:
* **Each instanced draw** gets the mesh's box centre, the shrinking distance and the range's squared ends as two
  uniforms. They are set in the camera's passes only, as on Forward+, and zeroed when a draw has no range, because a
  GL program keeps a uniform's last value.
* **The vertex shader** measures each instance from the main camera. Out of range it moves the instance out of the
  view; near the end it shrinks it.
* **Whole MultiMeshes** whose box lies wholly out of range are left out of the camera's lists.

With that, the terrain's foliage impostors and the HLOD's instanced proxies and impostors work on all three
renderers:
* the HLOD bakes its impostors at run time on Compatibility, with milestone 384's normals;
* the terrain's grass blades stay on Forward+ and Mobile, since the strand rasterizer needs a rendering device.
  Compatibility warns about them.

## Checks

On llvmpipe (Compatibility) against lavapipe (Forward+).

| scene on Compatibility, against Forward+ | without ranges | after |
|---|---|---|
| foliage handing over to impostors at 18 m | 6.896 levels, 11 773 px | **0.648 levels, 605 px** |

"px" counts the pixels more than 16 levels off.

* **The HLOD scene** builds its instanced proxy and draws its impostors on Compatibility. The far rows change from
  the fallback's: 0.265 levels.
* **An impostor baked on Compatibility** against Forward+'s bake:
  * albedo: 0.123 levels apart;
  * normals: 0.615 levels apart within the coverage.
* **The node check:** on Compatibility the HLOD builds an instanced proxy (64 members) and the terrain makes its
  2 720 impostor instances. The HLOD's warning is gone; the blades' warning remains.
* **The suite.**
  * `geometry` and `impostors` are in the Compatibility group, and each draws the same picture on a second run.
  * The whole suite passes: 97 scenes, all identical; 26 minutes.

## Next

* Dithered hand-overs on Mobile and Compatibility: each instance switches at its distance there, not over Forward+'s
  band.
* An example game that uses the kit's weather and fire.
* Volumetric fog on Mobile.
