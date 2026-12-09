# 0534 — the kit's fires

Status: **KEEP** (tools) · Branch `fellow/geometry` · Code: `tools/fellow_agent/proto/proto.gd` (`P.fire()`) · Check: four
fires played on Forward+ and Mobile; the selftest

## Problem

FellowEngine's simulated fire (FellowGasVolume3D with a FellowGasEmitter3D) is one of its showpieces. It is lit by its
own light and heard through synthesised sound, and from milestone 375 it is drawn on Mobile too. A game made with the
prototyping kit had to set up the volume and its emitter itself: the box's size and resolution, the emitter's radius,
fuel, smoke and temperature, and the prewarm. A wrong guess gives a thin jet or nothing at all.

## Change

`P.fire(parent, position, preset)` puts a FellowGasVolume3D named "Fire" standing on `position`, with its emitter
"Emitter", already burning (60 prewarm steps). The presets:

| preset | box (m) | cells | emitter radius (m) | fuel | smoke | temperature (K) |
|---|---|---|---|---|---|---|
| `campfire` | 1.6 × 2.5 × 1.6 | 32 | 0.35 | 1.4 | 0.4 | 900 |
| `torch` | 0.6 × 1.2 × 0.6 | 24 | 0.09 | 1.4 | 0.2 | 900 |
| `bonfire` | 3 × 6 × 3 | 48 | 0.7 | 2.5 | 1.0 | 950 |
| `smoke` | 1.5 × 5 × 1.5 | 32 | 0.3 | 0 | 1.5 | 420 |

The `smoke` preset is a smouldering heap: warm, buoyant smoke with no flame and no light. The fire light and the sound
are the volume's own, unchanged. `emitting = false` on the emitter puts the fire out. Compatibility neither simulates
nor draws gas, and the node's warning says so.

## Measurements

The cloud container, lavapipe, 960x540, a dusk scene with one fire of each preset, played with `fellow_agent.py play`
(45 s on the two CPUs, most of it the four simulations).

* The first campfire (a 1.2 × 3 m box, 0.22 m emitter, fuel 2) burned as a thin jet nearly as tall as its box.
* With a wider emitter and less fuel it is a knee-to-hip-high fire about 1.1 m tall, lighting the ground orange round
  it. The table holds those values.
* The bonfire is a column of flame topped with smoke. The torch is a small flame for the top of a pole. The smoke
  preset is a grey column with no glow.
* **Mobile** draws the same four (milestone 375), without the smoke's shadow on the ground.
* The play steps pass on both renderers with no error. **The selftest passes**, 65 of 65.

## Decision

KEEP. These are looks, not measurements of fire: a game that wants another fire changes the volume and the emitter it
gets back.
