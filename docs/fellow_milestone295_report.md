# FellowEngine — milestone 295 report (cloud GI checked against the RTX; two invalid Vulkan uses in SDFGI)

Status: **FINAL** (2026-11-30). Branch `fellow/geometry`. Decisions 0438, 0439; 0437 amended. The cloud (lavapipe);
the RTX laptop's earlier captures read from its disk, its GPU not used (the owner: without the GPU today).

* **Thin covers in the regression suite.** `base/gi_cover`: four folded curtains under `FellowGICover3D`s between the
  columns of a gallery open to the sun, SDFGI on; the scene checks each cover's mask (0.58 of its box, the curtain's own
  area) and fails on an error. A new group, `sdfgi_gather`: the screen gather, first in the suite, on `weather_gi` and
  `gi_cover`. Covers taken away move 37 % of the scene's pixels by more than 2 levels.
* **A scene that is not exact.** About one run in five drew `gi_cover` 1 level off in up to 1.1 % of its pixels, in both
  builds, both groups, with the autotune on or off; lavapipe on one thread draws it the same every run (10 of 10) but not
  as its default threads do — with covers and without: some pass's result depends on the order its invocations run.
  Not a missing barrier (synchronization validation: none), not uninitialized memory (malloc's fill patterns neither
  fix nor move it), not compile timing (draws waiting for their pipelines vary too). With the curtains in the stone's colour 12 of
  12 runs are the same: likely stock SDFGI's voxelization, which stores a cell's albedo from whichever fragment comes last
  where the curtains share cells with their columns. `gi_cover` has a 1-level tolerance; every other scene stays exact.
* **lavapipe against the RTX for GI** (decision 0438). Milestone 294's numbers on lavapipe put the truth for GI Arcade's
  gallery almost at "curtains left out of SDFGI", the RTX's half-way. lavapipe's ray queries fetch hit positions and
  honour the instances' facing flag (`gi_arcade.gd --arcade_curtains_pair=1`: the traced sun shadows the same); 640 × 360
  and 600 frames change nothing. Read against each other, **the two path-traced references agree** (0.02-0.09 stops off a
  block); **the engine's pictures do not**: outdoors within 0.1, but inside — GI Arcade's gallery and shutters, GI Lab's
  room — lavapipe is 0.7-1.1 stops darker. Bounce by bounce (GI Lab): the first bounce nearly agrees (lavapipe −0.13,
  the RTX +0.03 against one bounce); SDFGI with its bounces is −0.74 on lavapipe and +0.73 on the RTX against sixteen —
  the split milestone 179 found for stock SDFGI. The rule now: cloud GI numbers for the first bounce, outdoors and
  between arms; interiors' absolute numbers from the RTX.
* **Two invalid Vulkan uses in stock SDFGI** (decision 0439), found by the Khronos validation layer with
  `showcase/tools/lost_gpu_repro.gd` (decision 0436's ingredients in a small scene; the showcase itself does not fit the
  cloud's 7 GB on lavapipe, with or without the layer). Synchronization validation: no hazard. Core validation: SDFGI's
  probe pass compiled its 2D sky variant while the sky's reflections are a 2D array (`GI::init()` defined
  `USE_OCTMAP_ARRAY`; the shader tests `USE_RADIANCE_OCTMAP_ARRAY`), and its probe occlusion was viewed as
  `R4G4B4A4_UNORM_PACK16`, which lavapipe does not support. Fixed (the right define; a swizzled `B4G4R4A4` view where
  R4G4B4A4 cannot be sampled). The suite's four SDFGI pictures 1 level off in under 1 % of their pixels, blessed; GI
  Lab's numbers unchanged — not the platforms' split.
* **FellowGICover3D**: a class icon; the editor check covers it (its gizmo, its size handle dragged and undone, four
  warning cases, a quad's mask at 1/6 of the default face). The editor check under xvfb on lavapipe: no failure
  (milestone 294's headless run could not bake proxies or impostors).
* **The showcase's cloth** needs no covers: its awnings, banners and laundry are flat `FellowCloth3D` sheets, which
  SDFGI's cells hold about right (covers are for folded cloth with gaps; a cover's mask reads `MeshInstance3D`s only).

## Checks

* The regression suite on lavapipe, the editor and the release template, after decision 0439: 52 scenes, 51 exact and
  `sdfgi_gather/gi_cover` 1 level off (within its tolerance), the template's pictures the editor build's (1551 s).
* The repro under core and synchronization validation: no error after the fixes (figure
  `docs/showcase/lost_gpu_repro_m295.jpg`).
* The editor check (xvfb, lavapipe): `EDITOR_CHECK_OK`.
* The class reference unchanged (no bound API added).

## Next

1. The RTX (when the owner allows the GPU): `lost_gpu_repro.gd` and the showcase's brazier view under the validation
   layer, then Nsight Aftermath (decision 0436); GI Arcade's three arms against its reference at 1280 × 720 (0437);
   SDFGI's bounce split with the current build (0438).
2. SDFGI's bounce feedback on the two drivers: its probe textures read back at one frame and compared (0438).
