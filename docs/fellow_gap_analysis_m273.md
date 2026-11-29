# FellowEngine — where it stands after milestone 273

Status: assessment, 2026-11-29 (a follow-up to `fellow_gap_analysis_m239.md`). The owner, the evening before: work
through the night on the laptop's RTX, until nine at least. Milestones 259-277 were done that night; every number
below is from the RTX 5070 Ti Laptop at 1920 × 1080 unless it says lavapipe.

## 1. The night's milestones

| milestone | decision | what changed | measured |
|---|---|---|---|
| 259 | 0400 KEEP | the virtual shadow map's sun shadows soft from the sun's angular size: a blocker search on a coarser level (shared by pixel quads), a parallel light's penumbra from the blockers' height, the filter on the level that fits it — sharp at contact, wider farther up | the opaque pass +0.85 ms over the sharp map (the cascades' PCSS costs about as much) |
| 260 | 0401 KEEP | the near band: five levels kept resident around the camera, so the cascades are not drawn while the camera turns either | a 90°/s orbit: GPU 12.82-14.08 → 11.90-12.63 ms |
| 261 | 0402 REJECT | two shaders over the people's painted hair shell (strand highlights, a frayed outline) | both worse than the band they replaced |
| 262 | 0403 KEEP | transparent surfaces (glass, water, blended hair) ask for their shadow pages too | a moving caster's shadow on glass whose light column is out of sight: whole instead of missing; +0.06 ms |
| 263 | 0404 REJECT, 0405 KEEP | the map's drawn pages taken apart (new statistics); pages no pixel asks for any more hold the static casters alone | the orbit 404 → 169 pages a frame, the shadow passes −0.2 to −0.4 ms; the demo −0.1 to −0.2 ms |
| 264 | 0406 KEEP | a caster whose shadow is under a texel of a level is left off that level (a settled bird no longer redraws the 64 m coarse pages) | static draws halved, the shadow passes −0.11 to −0.23 ms |
| 265 | 0407 KEEP | gas volumes no view's ray reaches (read back from the gas trace) stepped one tick in N; the osteria's fire, unseen behind its walls from the square, had cost 0.7-1.0 ms | the gas steps 2.2-2.9 → 1.4-2.1 ms; the square's wall-clock frame 13.2-13.7 → 12.1-12.9 ms |
| 266 | 0408 KEEP | the showcase: the chimneys' smoke (dark two-lobed puffs in the bell tower's shade) lit by more of the sky; the brazier's and the chimneys' pressure solve one V-cycle (two thirds of the gas steps' time) | the square's gas steps 2.07-2.09 → 1.47-1.52 ms |
| 267 | 0409 KEEP (option, the showcase on) | the smoke's ambient light from below at least the sunlit ground's, scattered on inside the smoke: shaded smoke no longer a dark silhouette | the chimneys need twice the sky's light instead of six |
| 268 | 0410 KEEP | under TAA/FSR the soft shadows' filter takes every other tap (the rotation fills in the rest); every other search tap tried and rejected (grainier) | the opaque pass −0.2 ms on the square, −0.35 ms in the orbit |
| 269 | 0411 REJECT | the clouds' fine steps longer deep in a cloud; the night's work measured at once; larger shadow-map pools at 1440p | the clouds' pass the same; the pools no measurable change |
| 270 | 0412 KEEP | a view turned back to, cut to or walked into: the dynamic casters the camera has just begun to see ask for their pages in the frame; a static-only page is whole for the soft shadows unless a dynamic caster is over it | the showcase's first frame back: the woman's and the banners' shadows there (they were missing since 260/263); 0.8-3 more pages a frame |
| 271 | 0413 REJECT | the night's leak at exit found (the crowd's group dictionaries in cycles, holding the osteria's shelter places) and fixed; the brazier's fuel and soot tried | the night, the rain, the day end clean; the brazier unchanged |
| 272 | 0414 KEEP (option, the showcase on) | micro-shadows: a material's AO shadows grazing directional light (Uncharted 4's) | the ashlar joints and setts' gaps dark under a grazing sun or moon; the opaque pass the same |
| 273 | 0414 | micro-shadows from the omni and spot lights too | the lamps' light on the stone at night as the moon's; the opaque pass the same |
| 274 | 0415 REJECT | the off-screen dynamic casters' pages predicted too | 12 more pages a frame in the orbit, nothing seen; taken out |
| 275 | — | the moon's flecks on the stone looked into; the showcase's scripts checked; ten minutes of the weather and five of the night played | the flecks diffuse (the art's); no errors |
| 276 | 0416 KEEP | the map's per-frame hash maps reserved and moved, not copied | the same result; within the runs' spread |
| 277 | 0417 KEEP | the Mobile renderer: subsurface transmittance left undefined | the showcase's people compile and draw under Mobile again (a fault older than the night) |

Every milestone: a decision record, the regression suite 48/48 exact (on each rendering change's build), the
changelog, the options; pushed to `fellow/geometry`.

## 2. The frame now (the square by day, 60 people, every FellowEngine feature the showcase uses)

About 12.5-12.7 ms of wall clock a frame (79-80 fps; 13.2-13.7 ms at the start of the night). The largest GPU passes:
the opaque pass 3.45 ms, the shadows 1.5-1.7 ms, the gas steps about 1.5 ms (the brazier in view most of it), the depth
pre-pass with SDFGI 1.4 ms, the clouds 1.2 ms. `climb_look.gd` now prints the wall clock's frame: the viewport's GPU time
alone misses the gas steps, which run before the view's passes.

### The night's work at once

The binary of milestone 262 (before 263-268) against the night's last, with the same showcase (its gas with two
V-cycles for the old one, as it had), three rounds alternating — the wall clock's frame:

| view | milestone 262 | now | |
|---|---|---|---|
| the square by day | 12.84-13.86 ms | 11.66-12.58 ms | −1.1 to −1.3 ms |
| the hay cart, still | 13.21-14.07 ms | 12.29-13.03 ms | −0.9 to −1.0 ms |
| the hay cart's orbit, 90°/s | 15.69-15.94 ms | 14.25-14.47 ms | −1.3 to −1.5 ms |
| inside the osteria | 11.88-11.92 ms | 10.98-11.15 ms | −0.8 to −0.9 ms |
| the demo | 12.30-12.70 ms | 10.36-11.46 ms | −1.2 to −1.9 ms |

### Also measured (no change made)

* 1440p: the square 17.4 ms, the orbit 19.7 ms of wall clock (the laptop's screen held a 4K window to about that). The
  virtual shadow map's pool (4 096 texels a side, 1 024 pages) is full in the orbit there (5.6 pages allocated a frame
  instead of 1.3); 6 144 and 8 192 make no measurable difference to the frame at 1080p or 1440p (two rounds each: the
  runs' spread, ±1 ms, is larger) — the default stays.
* The clouds: 1.21-1.29 ms on the square, 0.35-0.40 ms without the realism (decision 0324's finer octaves and steps),
  0.18-0.20 ms without the detail.

## 3. The scores again (judgment, as in m230 and m239)

| area | m239 | now | why |
|---|---|---|---|
| sun shadows | medium | **small** | virtual shadow maps with a texel per pixel at every distance, soft from the sun's size and sharp at contact, no cascades drawn while still or turning, transparent surfaces included; Unreal's marks pages on the GPU in the frame that shades them and draws Nanite geometry into them, which this map (pages read back, passes built on the CPU) cannot match on a fast camera — there the cascades alone are still about 0.5 ms cheaper (the shadow passes nearly even, the opaque pass 0.4 ms); since 270 the CPU asks for the pages of the dynamic casters the camera has just begun to see, in the frame |
| many shadowed lights | medium | medium | unchanged (cached faces, a budget); no virtual shadow maps for local lights |
| GI | medium | medium | unchanged since 256 (SDFGI follows the scene's changes) |
| characters as seen | medium | medium | the hair's shading tried and rejected (261): strands need to be rendered, or authored cards |
| geometric detail | medium (on paper) | medium | unchanged |
| materials | medium-small | medium-small | micro-shadows (272-273): the relief's AO shadows grazing light, as Naughty Dog's |
| tools, platforms, content | large | large | the Mobile renderer draws the showcase's people again (277); the Compatibility renderer not the showcase (its façade shader is high-end only) |

## 4. Seen on the way (not done)

* (Done in 266-267: the right-hand chimney's dark two-lobed plumes.)
* The brazier's smoke is a large white cloud over the square, and its fire costs about 0.5 ms whenever it is in view.
* At night the rough stone facades by the osteria catch the moon on their bumps as white flecks (the same with the
  cascades) — the moon's strength or the stone's normal maps. Micro-shadows (272) darken the joints between them, not
  the flecks on the bumps' tops; milestone 275: they are diffuse (no specular at all leaves them), the relief's tops
  turned to the low moon — the art's to soften.
* A dynamic caster out of view whose shadow is in it (a person behind the camera, a banner above the frame) still has
  its shadow a few frames late on a view turned back to (decision 0412 predicts the casters in view; 0415, milestone
  274, tried the ones out of it: 12 more pages a frame in the orbit for nothing seen, rejected).

## 5. Next

1. Local lights' shadows the virtual way (the osteria's lamps and fire, the square at night): the same page machinery
   for spot and omni lights.
2. GI: the screen gather's contact detail (short screen-space traces before the distance fields), reflections.
3. The art passes above; the gas's sky light from the atmosphere's own irradiance rather than six radiance samples.
