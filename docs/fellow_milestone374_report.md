# FellowEngine — milestone 374 report (the kit's weather: rain, snow and the tracks in it)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0531 (tools). The cloud container; no GPU.

## What

* **One builder for the weather.** A game made with the prototyping kit gets FellowEngine's weather with one line,
  `P.weather(self, "rain")`. The presets are drizzle, storm (with lightning), snow, blizzard and wind. A new
  environment preset, `P.environment(self, "overcast")`, goes with them.
* **Tracks in the snow.** The kit's people and enemies leave footprints: `proto/feet.gd` puts two trackers down in
  turn as they walk. The kit's cars leave a groove from each wheel and its balls one from their centre.
* **Moving things are not roofs.** The rain's shelter is a heightfield drawn from above whenever it moves with the
  camera. Until now it took a car standing below it for a roof, which left a bare, dry rectangle in the snow where the
  car had been. The kit now draws its moving things on render layer 20 (`P.RENDER_MOVING`). The weather's shelter
  leaves that layer out, and also layer 19, where the first-person camera keeps its own body.

## Checks

* **A walk through the snow.** Alternating footprints run from the start, through a turn, to the person. The
  stray pair that the first version left at the origin, before `place()`, is gone.
* **A car and a ball.** Four wheel grooves in two lines and the ball's groove.
  * Without the kit's mask, a bare patch of 1 827 pixels stays where the car stood when the shelter was drawn.
  * With the mask there is none.
  * The mask makes no difference for people: they are thin enough that the shelter's 35 cm erosion already ignores
    them.
* **Renderers.** On Mobile the snow cover and the grooves show (milestone 373). On Compatibility only the flakes show,
  as its warning says.
* **The selftest passes**: 65 of 65, with `feet.gd` in the kit's file list.

## Notes

The shelter drawing whatever moves under it is FellowRain3D's own behaviour. The option and class docs now tell games
outside the kit to mask their vehicles' layers. Leaving out moving bodies automatically would need the scene cull to
know which bodies move.
