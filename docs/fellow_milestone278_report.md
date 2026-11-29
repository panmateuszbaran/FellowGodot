# FellowEngine — milestone 278 report (a strand rasterizer for the hair)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decision 0418. Run on the cloud's CPU Vulkan driver
(lavapipe) alone: no GPU this milestone.

* Asked whether FellowEngine has a strand renderer for grass or hair: it had none — `FellowHair3D` draws its strands as
  camera-facing ribbons whose sub-pixel coverage is dithered for TAA to resolve, and the grass is mesh clumps.
* New: `FellowHair3D.render_mode` `RENDER_MODE_STRANDS` — a compute rasterizer (`FellowStrands`,
  `servers/rendering/renderer_rd/effects/fellow_strands.*`): every segment of every strand drawn as a line of its true
  width, its coverage in each pixel added up as optical depth (integer atomics: exact from run to run), its light
  averaged with the nearest strands weighing most, composited over the opaque surfaces before the gas volumes and the
  transparent pass. Lit as the ribbons' material by every directional light of the scene shader's buffer (their shadow
  maps or the virtual shadow map's pages, the hair's deep opacity) and the environment's ambient light and sky; motion
  vectors written about the strands (TAA takes a 3 × 3 neighbour's); segments by the hair's size on the screen (4-24);
  the accumulation over the hair's screen rectangle only. The ribbons cast the shadows. Ribbons stay the default.
* `hair_check.gd --render_mode=strands` (lavapipe, 960 × 540, TAA): the checks pass; the ribbons' speckle and holes
  become strands with their coverage, the mean level within 2-20 of the ribbons'. Three fixes found by looking: the
  light first came from "the first directional light" (the check's fill light: a third too dark); the shadow map read
  1 cm towards the light (the hair's inside fully lit, grey); one light per segment (highlights in steps). Figure
  `docs/showcase/hair_strands_m278.jpg`.
* `hair_lod_check.gd --render_mode=strands`: lavapipe's whole frame 15-38 % shorter than with the ribbons at every
  distance (relative only: it rasterizes on the CPU).
* The regression suite: 49 of 49 exact (the new scene `hair_strands` blessed first, then exact against it).
* Not yet: omni and spot lights on the strands; the GPU's time (the RTX: both modes, a head close up and a crowd); the
  showcase's people's traced hair (`fellow_person.gd`'s `strand_hair`, off since milestone 244) with the strands.
