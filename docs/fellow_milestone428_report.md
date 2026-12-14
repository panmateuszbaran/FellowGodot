# FellowEngine — milestone 428 report (FellowWeathering3D on Compatibility)

Status: **FINAL** (2026-12-14). Branch `fellow/geometry`. Decision 0586. The cloud container; no GPU.

## What

`FellowWeathering3D` weathers a scene from its shape: a patina, streaks hanging from the ledges, damp at the walls'
foot. It finds the ledges in a stack of heightfields around the camera, drawn into the layers of one depth array.
Forward+ and Mobile draw it; the Compatibility renderer drew nothing, and the suite's `weathering` house stayed clean:
2.34 levels from Forward+ with every Compatibility option.

**The change (decision 0586).** The node weathers on Compatibility as on the other renderers. No option is needed:
without the node, nothing changes.
* The node gives its state to the Compatibility renderer's weather block, as the rain does.
* The renderer keeps the array of depth layers. A GLES3 heightfield can now be drawn into a layer of another texture,
  so each of the node's heightfields is drawn into its layer.
* The scene shader compiles the shared weathering code as a specialization of the weather's. It applies it before the
  wetting, for the instances in the cull mask, where the material leaves a texture unit for the layers.

## Measurements

| `weathering`, every Compatibility option | before | **after** |
|---|---:|---:|
| levels from Forward+ | 2.34 | **0.74** |

The streaks and the damp are drawn where Forward+ draws them. The other scenes are unchanged, the rain's and snow's
included. Stock Compatibility weathers too.

**Cost:** not measured, no GPU. The layers take 64 MB at the node's defaults, as on the other renderers. A weathered
surface's fragments run Forward+'s code.

**The suite:** 271 of 272 scenes (2 new: `weathering` in the `compatibility` group and the `compatibility_weathering`
group) identical to their goldens and `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); every
other picture unchanged; the release template's pictures identical to the editor build's (`gi_cover` the same 1 level in
0.07 %); no errors; 82 minutes.

## Next

* **Grass blades on Compatibility** (`blades`, 3.5).
* **FellowGasVolume3D on Compatibility** (`fire`, 1.9): smoke and fire are drawn on Forward+ and Mobile only.
