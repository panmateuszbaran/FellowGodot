# FellowEngine — milestone 256 report (virtual shadows on the RTX; SDFGI follows the scene)

Status: **FINAL** (2026-11-28). Branch `fellow/geometry`. Decisions 0396, 0397.

The owner: where are we short of Unreal Engine and of AAA? Milestone 255 gave the sun virtual shadow maps; this one
measures them on the RTX (the owner: use the GPU if needed), fixes what that showed, and takes the next step of the
plan: GI at night — the light of the windows and the fire bounced.

* **Virtual shadow maps on the RTX** (decision 0396). Milestone 255's map drew a page whole whenever a dynamic caster
  was over it: on the square by day with its people walking 147 of its 170 pages were drawn every frame (shadow draws
  1918 → 7566 a frame, GPU 9.2 → 10.8-10.9 ms). Each page now keeps its static casters' layer apart (a second pool, as
  Unreal does): the static layer is drawn when the page is allocated or a static caster over it changed, the page read
  is its static layer copied with only the dynamic casters drawn over it. Shadow draws 1920 → 2381 a frame; GPU
  9.20-9.28 → 8.81-8.98 ms (the opaque pass 2.80 → 2.39 ms: a pixel's 9 texels of one page in place of the cascades'
  soft filter; the shadow passes 1.45 → 2.03 ms), the render thread +0.6 ms. The demo's run and climb: the same GPU
  time, p95 9.6 → 10.3 ms (a cut allocates hundreds of pages at once), the render thread +0.8 ms.
* **SDFGI follows the scene** (decision 0397, `sdfgi/follow_changes`, off). Stock SDFGI voxelizes a cascade when the
  camera places or scrolls it and never again, so at night the houses' windows, lit after the cascades were made, light
  nothing (and the day's bounce stays on the walls). The scene cull now logs the boxes of the static GI geometry that
  changed — moved, added, removed, its material changed, or a material's parameter values changed in place (which
  stock tells no one: the windows' lamp share, an emission's energy) — once the change has stayed put for 30 frames,
  and each view's SDFGI voxelizes the cascades they touch again, one every 8 frames, its probes keeping their history.
  An instance changing too often goes quiet for 30 s; particles and instances under a metre (birds) are left out; changes older than a
  cascade are ignored (no refresh at startup).
* Checked on lavapipe: an emissive-windows lab (the ground in front of windows lit 30 frames after the start: 10.4
  levels off, 46.8 on, 48.2 with the windows lit from the start); the rooftops' square at night (`--lite=1`): the lit
  windows and arches warm the facades and the ground round them, and the day's bounce kept on the walls is gone
  (`docs/showcase/sdfgi_follow_m256.jpg`: off, on, the difference ×4).

* On the RTX: the first version voxelized about five cascades a second through a nightfall (p95 10.6 → 14 ms) — the
  square's birds, each landing logged (found with `--verbose`, which prints each change's instance id). Without them:
  8 cascades as the scene comes up, 4 when the night has fallen, none otherwise; the frame times within the laptop's
  noise, off and on.

![SDFGI following the night: off, on, the difference](showcase/sdfgi_follow_m256.jpg)

Next: the clouds (the owner: they look poor), then the cascades dropped where the virtual shadow map covers the view,
then hair.
