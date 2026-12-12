# 0565 — reflection probes' ambient light on the Compatibility renderer

Status: **KEEP** (`shading/compatibility_probe_ambient`, off, start-up) · Branch `fellow/geometry` · Code:
`drivers/gles3/shaders/scene.glsl`, `drivers/gles3/rasterizer_scene_gles3.cpp` (the define),
`servers/rendering/fellow_settings.{h,cpp}` · Check: the regression suite's `compatibility_probe_ambient` group,
`compatibility_all`

## Problem

Decisions 0563 and 0564 left `probe_room` 7 levels from Forward+. Inside the probe's box the walls and the floor were
dark; without the sun they were black.

A constant probe ambient colour (`ambient_mode` color, mid grey) changed nothing: Compatibility's walls stayed (74, 41,
21) against Forward+'s (130, 114, 103). Stock's Compatibility renderer without any FellowEngine option does the same.
Reading the probe from a lower mip level changed nothing either. So the probe's content was not at fault; how its
ambient light is blended was.

In stock's `reflection_process()` an exterior probe mixes its ambient light with `ambient`, the scene's ambient light,
by the probe's blend. The scene shader calls that function before it computes the ambient light. `ambient` is still
black there, so wherever the blend is below 1 the probe's ambient light fades to black:
* near the box's faces, within its blend distance (1 m by default);
* exactly where a room's walls and floor are, when the box is fitted to the room.

Forward+ and Mobile weigh each probe's light by its share of its blend. They then fill what the probes leave with the
environment's ambient light, once both are known.

## Change

`rendering/fellow/shading/compatibility_probe_ambient` (off, read at start-up; the scene shader's
`FELLOW_PROBE_AMBIENT`). With it on:
* **Each probe's ambient light** (its environment or its colour) counts with the share of its blend that earlier
  probes left, `max(0, blend - accumulated)`, as on Forward+. It is not mixed with `ambient`.
* **After the environment's ambient light is computed,** the probes' light is laid over it by their weight:
  `ambient × (1 - weight) + probes`.

Off, the shader is stock's.

## Measurements

Compatibility on llvmpipe against Forward+'s goldens on lavapipe, levels mean (pixels more than 16 levels off), with
every other Compatibility option on:

| scene | without | **with** |
|---|---:|---:|
| `probe_room` | 6.954 (37 266) | **1.924** (5 727) |
| `lights` | 1.841 (5 725) | 1.857 (**802**) |

* **`probe_room`.** The dark rectangle on the floor and the dark wall are gone.
* **`lights`.** The mean barely moves, but six in seven of its pixels more than 16 levels off are gone, probably the
  ground near the probe's faces.
* **The suite's groups.**
  * `compatibility_probe_ambient` holds `probe_room` and `lights`, with every Compatibility option.
  * `compatibility_all` has the option too: its `lights` was re-blessed (3.3 levels from its golden before).
* **The whole suite:** 177 scenes (`compatibility_probe_ambient`'s 2 new, `compatibility_all`'s `lights` re-blessed),
  176 identical; `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation); the release template's
  pictures identical to the editor build's; no errors; 63 minutes in two parts on the container's two cores.
* **Cost.** Not measured: there is no GPU here. One `max` and a multiply-add per probe; none elsewhere.

## Decision

KEEP, off as the other Compatibility options are. It is a fault of stock's Compatibility renderer, and the fix is the
other renderers' formula.

Limits:
* The probes' ambient light is no longer scaled by the environment's sky contribution and ambient energy, as on
  Forward+.
* An interior probe's ambient light is blended by its blend too, as on Forward+. Stock replaced the ambient light inside
  its box outright.
