# FellowEngine — milestone 413 report (omni and spot lights in Compatibility's volumetric fog)

Status: **FINAL** (2026-12-13). Branch `fellow/geometry`. Decision 0570. The cloud container and the laptop's RTX 5070
Ti (Windows, NVIDIA's OpenGL 3.3).

## What

Milestone 411 put the environment's volumetric fog on the Compatibility renderer, lit by the directional lights only.
On Forward+ the omni and spot lights light it too, each with its fog energy, its shadow and its projector (an IES
profile or a FellowLightFunction3D). Without them a lamp in the fog throws no cone: `ies_fog`, two IES spot lights in
fog over a floor, stayed 7.6 levels from Forward+.

They are in it now, under the same option (`rendering/fellow/post/volumetric_fog/compatibility`):
* **The density pass reads the omni and spot lights** from the scene's own light blocks, the buffers the opaque pass
  reads. Each light gets Forward+'s terms:
  * its range's attenuation;
  * a spot light's cone;
  * its projector, at the base level as Forward+'s fog reads it;
  * the phase (Henyey–Greenstein);
  * its fog energy.
* **A light with a shadow this frame gets a pass of its own** (the first sixteen). Compatibility binds a positional
  light's shadow one texture at a time, a cube map for an omni light and a 2D map for a spot light. Each pass reads the
  atlas, adds the light's in-scattering times its shadow and writes the other atlas, before the filter.

`_setup_lights` marks each light in its block's padding, which the scene shader does not read: its fog energy, whether
its shadow is in the fog through its own pass, and the shadow's index. Area lights are not in the fog yet.

## Measurements

**Pictures** (Compatibility with every option against Forward+'s golden):

| scene | milestone 411 | **with the lights** |
|---|---:|---:|
| `ies_fog` (cloud) | 7.621 (19 134 pixels over 16) | **0.865** (30) |
| `ies_fog` (RTX, against its own Forward+) | 7.68 (19 217) | **0.94** (30) |

The two IES profiles' plumes stand in the fog as on Forward+. The fog in front of the cube is lit by it as there. The
rest is in the plumes' tops and the cube's edges.

**The RTX:** the 79 Compatibility pictures of the suite within 1.81 levels of the cloud's, as with milestone 412's
build; `ies_fog` 0.15 levels from the cloud's. No errors.

**Cost on the RTX** at 1920x1080 (FellowBench, every Compatibility option on, 3-4 runs after a 60 s heat soak, GPU
time):

| lab | the fog off | milestone 412's fog | **with its lights** |
|---|---:|---:|---:|
| `lights` (240 omni and spot lights) | 0.698 | 0.816 | 1.080 |
| `blend` (no positional lights) | 1.372 | 1.795 | 1.800 |

* Milliseconds, the mean of 4 runs; `lights`' spread 5-7 % from run to run (it runs at 1,000 frames a second),
  `blend`'s under 0.5 % but for milestone 412's fog (5 %).
* In `lights` the fog's lights cost 0.26 ms: the blocks' 32 omni and 32 spot lights summed in the density pass, and a
  pass over the atlas for each shadowed one among them (up to 16).
* `lights` on Compatibility stays dark with them: stock draws only the 32 lights of each kind its cull finds first
  (milestone 412). Its fog now glows where those are.

**The suite in the cloud:** 180 scenes, 179 identical to their goldens (`compatibility_fog/ies_fog` re-blessed) and
`gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); the release template's pictures identical to
the editor build's; no errors; 65 minutes.

## Next

* **Many lights on Compatibility** (milestone 412's finding). A scene with more than 32 lights of a kind loses the
  rest, the first the cull finds kept rather than the nearest, and an object gets 8 at most.
* **Area lights in the fog**, on Compatibility as on Forward+.
* **Defaults (the owner's call):** whether the Compatibility options should be on by default.
