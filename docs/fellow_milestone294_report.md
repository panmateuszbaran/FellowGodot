# FellowEngine — milestone 294 report (thin cloth in SDFGI)

Status: **FINAL** (2026-11-30). Branch `fellow/geometry`. Decision 0437. The cloud only (lavapipe; the owner: without
the GPU today).

Milestones 292 and 293 left GI's next step at thin cloth: GI Arcade's folded curtains voxelized in SDFGI's 0.2 m cells
as solid blocks that fill the colonnade's openings (the gallery behind them 0.7 stops too dark on the RTX), left out
altogether 0.76 too bright — and no cell can tell a curtain from a 10 cm wall.

* **`FellowGICover3D`** (`modules/fellow_world`, decision 0437): a box around the cloth, its Z the thin axis, whose
  mid-plane carries a 64 × 64 coverage mask made from the meshes it holds (their triangles rasterized along Z at 4 × 4
  samples a texel). The cloth stays in SDFGI's cells, whose light is the cloth's; a ray of SDFGI's probes, of its cells'
  direct light or of the screen gather that ends on a cell inside the box takes that light for the share the mask
  covers where the ray crosses the plane and goes on past the cloth for the rest. Up to 64 covers, through five a ray;
  without one every pass is as before. The editor draws its box and mid-plane with size handles; the FellowEngine menu
  adds one.
* **The path tracer on lavapipe.** Mesa's CPU driver has `VK_KHR_ray_query`: decision 0308's reference runs in the
  cloud (GI Arcade at 320 × 180, 240 frames a camera: 30 minutes). Against it (bias / error in stops, figure
  `docs/showcase/gi_arcade_covers_m294.jpg`):

  | | curtains voxelized | curtains out of SDFGI | under covers |
  |---|---:|---:|---:|
  | the gallery (the gather) | −1.57 / 1.57 | +0.15 / 0.42 | −0.58 / 0.64 |
  | the shutters (the gather) | −1.80 / 1.80 | +0.28 / 0.56 | −0.77 / 0.77 |
  | all four cameras, the gather | −0.89 / 0.89 | +0.10 / 0.27 | −0.36 / 0.38 |
  | all four cameras, SDFGI alone | −0.95 / 0.96 | +0.04 / 0.27 | −0.42 / 0.45 |

  A first design — the cloth out of SDFGI's cells, every ray across the plane attenuated, the cloth adding no light of
  its own — left the gallery at −0.94 and the shutters at −1.26: the cloth a black hole where it covers.
* **Not settled**: on lavapipe at 320 × 180 the curtains left out come closest to the reference, where the RTX's at
  1280 × 720 put the truth half-way between them and the curtains voxelized. The covers land 58 % of the way (in stops),
  the RTX's truth at 47 %. The RTX's reference for the three arms is the check to make next.
* `benchmarks/project/scenes/gi_arcade.gd --arcade_cover=1`: each curtain under a cover.

## Checks

* The regression suite on lavapipe, the editor and the release template: 49 of 49 exact, the template identical to the
  editor build (no cover in it: every pass as before).
* The class reference: `xmllint` and `make_rst.py --dry-run` without warnings.

## Next

1. The RTX: GI Arcade's reference at 1280 × 720 with the curtains voxelized, out and under covers; the covers' GPU time.
2. The rooftops showcase's awnings and banners under covers, looked at there.
3. Decision 0436's lost GPU (the validation layer on the RTX).
