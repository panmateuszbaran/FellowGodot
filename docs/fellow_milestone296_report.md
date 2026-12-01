# FellowEngine — milestone 296 report (SDFGI the same on every driver; GI covers on the RTX's reference)

Status: **FINAL** (2026-12-01). Branch `fellow/geometry`. Decision 0440; 0437 and 0438 amended. The cloud (lavapipe)
and the RTX 5070 Ti laptop (jobs m296a-c; from job m296b the GPU used lightly — the owner had turned the laptop's
cooling down).

* **GI covers on the RTX's own reference** (decision 0437, job m296a: GI Arcade at 1280 × 720, 600 frames a camera,
  against the path tracer's sixteen bounces). The screen gather with the curtains voxelized: the gallery −0.67 stops,
  the shutters −0.76; with the curtains left out of SDFGI +0.76 / +0.90; **under covers −0.15 / −0.25** (the error
  0.69 → 0.28 and 0.77 → 0.30; all four cameras 0.40 / 0.48 / 0.16). SDFGI alone: −0.45 / −0.43 voxelized, +0.16 /
  +0.09 under covers. The covers are the best of the three ways to have thin cloth in SDFGI. Their GPU time was not
  measured (job m296a's timing failed on an argument; left out afterwards for the cooling).
* **SDFGI's state dumped and loaded** (`rendering/fellow/debug/sdfgi_dump_frame`, `sdfgi_dump_frames`,
  `sdfgi_load_frame`; `benchmarks/tools/sdfgi_dump_compare.py`): every texture and buffer of SDFGI's loop written after
  one probe update, compared cascade by cascade between two GPUs, or loaded so that the next update of both starts from
  the same data (bit for bit on lavapipe from its own dump).
* **Why lavapipe's SDFGI was darker than the RTX's** (decision 0440). The RTX's GI Lab with the current build put the
  split in SDFGI's *first* bounce (−0.04 on lavapipe, +0.97 on the RTX against one path-traced bounce), not in its
  feedback as decision 0438 had read it. The dumps: the same solid cells, albedo, facing and sun; where both light a
  cell, the same light — but the walls facing the sun unlit on lavapipe (+x faces lit 193 of 3009 there, 1568 on the
  RTX), and unlit cells' anisotropy (0 / 0) stored as 1 on lavapipe, 0 on the RTX. Without its shadow march lavapipe
  lights them; a CPU replica of the march over the dumped field answers as the RTX with exact filtering and as lavapipe
  with the filtered value rounded to 8 bits. SDFGI's distance field is an 8-bit texture its marches read filtered and
  stop within a thousandth of a cell of a surface; Vulkan lets a driver filter it at 8 bits, and lavapipe does: a sun
  ray's first sample beside a sunlit wall rounds to a hit.
* **`rendering/fellow/sdfgi/precise`** (on; read at start-up): the distance field in `R16_UNORM` where the device can
  store and filter it, an unlit cell's anisotropy 0. Lavapipe's SDFGI is now the RTX's: GI Lab's room within 0.1 stops
  (SDFGI against sixteen bounces +0.78 / the RTX +0.72; its first bounce +0.97 / +0.97; the screen gather +0.07 /
  −0.01; before, lavapipe −0.72, −0.04, −0.88), GI Arcade within 0.16 (the gather voxelized −0.51 / −0.67 in the
  gallery, under covers −0.04 / −0.15; before −1.57, −0.58). Decision 0438's rule — interiors' absolute numbers only
  from the RTX — is withdrawn. Figure `docs/showcase/sdfgi_precise_m296.jpg`: GI Lab's room, SDFGI's first bounce.
* **What it shows about stock SDFGI**: on every driver its first bounce in GI Lab's room is about twice the path
  tracer's (+0.97 stops), its sixteen bounces +0.7-0.8 too bright; FellowEngine's screen gather is within 0.1.
* **Decision 0436's repro on the RTX** (job m296a): `showcase/tools/lost_gpu_repro.gd` five times at 1280 × 720, 600
  frames: no lost GPU — the small scene does not reproduce the showcase's. The validation layer is not installed on the
  laptop (no Vulkan SDK, no explicit layers registered), so its run there checked nothing.

## Checks

* The regression suite on lavapipe, the editor build and the release template: with the dumps alone 52 of 52 exact;
  with `sdfgi/precise` 48 exact and the four SDFGI pictures changed as meant (the gallery's sunlit walls in SDFGI's
  cells), looked at and blessed; the template's pictures the editor build's (`gi_cover` within its 1-level tolerance).
* GI Lab and GI Arcade against the path tracer on lavapipe with and without the setting, and on the RTX (above).
* The RTX with `sdfgi/precise` (job m296c): its images +0.005 to +0.024 stops from job m296a's (0.03 off a block on
  average); its SDFGI state at update 200 lavapipe's within 0.008 stops (the cells' light equal).
* The settings' class reference regenerated (`doc/tools/fellow_settings_docs.py`, 407 settings; `xmllint` valid).

## Next

1. Stock SDFGI's first bounce twice the path tracer's in a room, now measurable in the cloud: where its probes' light
   differs from what the screen gather's rays see (the dumps, GI Lab's room).
2. On the RTX when the cooling allows: the covers' GPU time; the showcase's brazier view under a validation layer
   (one to be installed with the owner's consent, or built portable into the FellowGodot folder), then Nsight Aftermath
   (decision 0436).
