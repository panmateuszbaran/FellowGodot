# FellowEngine — milestone 297 report (SDFGI's probes at the scale of Godot's sky light)

Status: **FINAL** (2026-12-01). Branch `fellow/geometry`. Decision 0441. The cloud only (lavapipe, which decision 0440
made the RTX's within 0.1-0.16 stops for GI); no GPU, as the owner asked.

* **Why stock SDFGI is too bright in a room.** Its probes project their rays' light onto spherical harmonics with
  4 / ray count — the coefficients over π — and the store that turns them into the irradiance every reader samples
  multiplies them by 4 where π is right: every probe 27 % (0.35 stops) too bright. The fog's ambient, read from the same
  coefficients, was already right. Under the sky alone (`--sun_sky_only=1`, new in the benchmark project) SDFGI lit
  the open ground 0.29-0.42 stops above Godot's own sky ambient.
* **`rendering/fellow/sdfgi/exact_probe_light`** (on; read at start-up): π. The sky alone within 0.07 of Godot's sky
  ambient; GI Lab's room against sixteen path-traced bounces +0.78 → +0.34 stops (+0.11 with the environment's SDFGI
  occlusion), SDFGI's first bounce +0.97 → +0.65 against one; the screen gather within 0.1 as before.
  GI Arcade's gallery, dark from its voxelized curtains (decision 0437), loses the excess that had hidden it: SDFGI
  alone −0.29 → −0.64 stops, the gather −0.51 → −0.60; under covers SDFGI alone −0.16, the gather −0.13. Figure
  `docs/showcase/sdfgi_probe_light_m297.jpg`.
* **What remains is leaks**: rows of probes inside the room's sunlit roof slab and front wall (their rays start inside
  and read the wall's sunlit cells) and probes in the window seeing outdoors, interpolated into the room. Leaving the
  embedded probes out (tried) took 0.07-0.10 more; the environment's occlusion takes 0.17-0.25.

## Checks

* The regression suite on lavapipe, the editor build and the release template: 48 of 52 exact, the four SDFGI pictures
  a little darker as meant, looked at and blessed; the template's pictures the editor build's.
* GI Lab (room, sky alone) and GI Arcade against the path tracer and Godot's sky ambient, stock and π (above).
* The settings' class reference regenerated (`doc/tools/fellow_settings_docs.py`).

## Next

1. SDFGI's remaining leaks in rooms (probes in walls and windows), now that its scale is right.
2. On the RTX when the owner allows: the covers' GPU time; decision 0436 under a validation layer.
