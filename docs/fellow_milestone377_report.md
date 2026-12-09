# FellowEngine — milestone 377 report (the kit's fires)

Status: **FINAL** (2026-12-09). Branch `fellow/geometry`. Decision 0534 (tools). The cloud container; no GPU.

## What

With milestone 375 FellowEngine's simulated fire also draws on Mobile, the renderer most prototypes for phones use.
The kit now sets one up in a line: `P.fire(self, position, "campfire")`. It returns a FellowGasVolume3D with its
emitter, already burning, lit by its own flickering light and heard. The presets are campfire, torch, bonfire and
smoke (a smouldering heap: smoke without flame or light). `get_node("Emitter").emitting = false` puts it out.

## Checks

* **Four fires in a dusk scene**, one of each preset, played on Forward+ and Mobile. The presets were tuned by looking.
  The first campfire was a thin jet as tall as its box; a wider emitter with less fuel gives a fire about 1.1 m tall.
  Mobile draws the same, without the smoke's shadow on the ground.
* **The play steps pass** on both renderers, with no error.
* **The selftest passes**, 65 of 65.
