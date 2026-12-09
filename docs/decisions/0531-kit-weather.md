# 0531 — the kit's weather: rain, snow and the tracks in it

Status: **KEEP** (tools) · Branch `fellow/geometry` · Code: `tools/fellow_agent/proto/proto.gd` (`P.weather()`,
`P.environment("overcast")`, the car's and the ball's trackers, `RENDER_MOVING`), `proto/feet.gd` (new),
`proto/character.gd`, `proto/enemy.gd` · Check: a walk, a car and a ball through the kit's snow on three renderers; the
selftest

## Problem

The prototyping kit had wind for its grass, but no weather. A game written with the kit that wanted rain or snow had
to set up FellowRain3D, FellowWind3D and FellowLightning3D itself, and its people, cars and balls left no tracks in
the snow.

Building the check showed a second problem, an engine one. FellowRain3D's shelter is a heightfield of the scene seen
from above, drawn again when the rain moves it with the camera (every 5 m). It draws whatever stands there at that
moment. A car under it was taken for a roof:
* a bare, dry rectangle stayed in the snow where the car had stood when the heightfield was drawn;
* the snow tracker under the car would not press, because the scene's top there was the car's roof.

People (under 70 cm across) and wires are already left out by the shelter's 35 cm erosion (decision 0128). A car or
a boulder is not.

## Change

* **`P.weather(parent, preset, wind_yaw)`** puts a Node3D "Weather" under the parent, holding "Rain" (FellowRain3D),
  "Wind" (FellowWind3D) and, in a storm, "Lightning". The presets:

  | preset | falling | rain or snow strength | wetness | puddles | snow cover | wind (m/s) | lightning |
  |---|---|---|---|---|---|---|---|
  | `rain` | rain | 0.7 | 1 | 0.5 | — | 4 | — |
  | `drizzle` | rain | 0.25 | 0.6 | 0.15 | — | 2 | — |
  | `storm` | rain | 1.0 | 1 | 0.8 | — | 11 | 6 strikes a minute |
  | `snow` | snow | 0.6 | — | — | 1 | 1.5 | — |
  | `blizzard` | snow | 1.0 | — | — | 1 | 12 | — |
  | `wind` | nothing | — | — | — | — | 7 | — |

  Its shelter's `heightfield_mask` leaves out render layers 20 and 19, set as the rain enters the tree, when its
  heightfield exists.
* **`P.RENDER_MOVING`** (render layer 20) holds the kit's moving things' meshes. P.Character, P.Enemy, P.car and P.ball
  move to it the meshes they have that are still on the default layer 1. Meshes the first-person camera has moved to
  its own layer 19 are left alone, and that layer is masked out too. Cameras and lights see every layer, so nothing
  else changes.
* **Footprints: `proto/feet.gd`**, a "Feet" node on P.Character and P.Enemy. It has two FellowSnowTracker3D (radius
  7 cm, length 14 cm), top level, put down in turn every 70 cm the body walks, 12 cm either side and turned the way the
  body faces. A foot is lifted, pressing nothing, for one frame before it is put down, so there is no groove from print
  to print. The feet are put down where the body first is, not where it was made, so `place()` leaves no stray pair at
  the origin.
* **Grooves.** P.car has a tracker at each wheel (radius 12 cm). P.ball has one at its centre (0.6 of its radius,
  touching while its centre is within its radius plus 15 cm of the ground).
* **`P.environment(..., "overcast")`**: a grey sky without a sun disc, a dim, soft sun at 62 degrees, haze, and SDFGI
  on Forward+ (a fill of the sky's colour elsewhere, as for the other presets).

## Measurements

The cloud container, lavapipe, 960x540, the kit's projects played with `fellow_agent.py play`.

* **A walk** (2.2 s across 8 cm of snow, a turn): alternating footprints from where the walk started to the person.
  The stray pair at the origin that the first version pressed before `place()` is gone. The table's shelter stays bare
  beneath it.
* **A car and a ball.** The car drove for 2 s (6 m) and the ball rolled 5 m: four wheel grooves (two lines, the front
  wheels in the rear ones' tracks) and the ball's groove.
  * Without the kit's mask, with the shelter drawn as by default, a bare rectangle of 1 827 pixels was left where the
    car stood when the heightfield was drawn.
  * With the mask, no bare rectangle.
  * Redrawing the heightfield every frame shows no difference for the walk: the 35 cm erosion already leaves people
    out.
* **Renderers.** Mobile shows the snow cover and the grooves (milestone 373). Compatibility shows the flakes alone, as
  its warning says.
* **The selftest passes.** The kit's file list now includes `feet.gd`, and the five examples play as before.

## Decision

KEEP. The shelter's capture of moving things is FellowRain3D's own behaviour. A game outside the kit should mask its
vehicles' and large movers' layers the same way (`get_occlusion().heightfield_mask`, documented). An option that leaves
out every body that moves would need the scene cull to know which bodies move. That is not done here.
