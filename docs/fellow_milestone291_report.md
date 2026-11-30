# FellowEngine — milestone 291 report (the screen gather's contact detail, measured and rejected)

Status: **FINAL** (2026-11-30). Branch `fellow/geometry`. Decision 0433. The RTX 5070 Ti laptop (jobs m291a-d) and
lavapipe.

The gap analyses since milestone 269 put the screen gather's contact detail first among GI's next steps: its probes'
rays start off their surface (SDFGI's normal bias and half a cell, about 0.3 m) and the pixels interpolate the probes at
their tiles' corners, so nothing nearer occludes their light. Lumen fills the same gap with short screen traces and a
short-range ambient occlusion.

* **Tried**: `rendering/fellow/sdfgi/screen_gather_contact` (strength; off) and `screen_gather_contact_reach` (0.3 m) —
  in the gather's resolve each pixel's light times the hemisphere the depth buffer leaves open within the reach,
  horizon-based (GTAO's integral, two slices a pixel, six samples each way), its occluders fading out towards the reach.
  Off it multiplies by 1: the regression suite 49 of 49 exact.
* **Measured** against the path tracer (decision 0308's method: GI Lab, GI Arcade, Sponza, Bistro inside and out, 22
  cameras, the 16-bounce reference): the gather alone 0.35 stops off a pixel (bias −0.16); with the contact detail
  0.37 (−0.20), at 0.5 m 0.38; with SSAO 0.37, with SSIL 0.38, with both as the rooftops showcase sets them 0.38. It
  darkens everywhere and is closer only where the gather was too bright; it costs 0.6 ms at 1080p on Sponza.
* **Rejected** (left in, off). The gather's errors are broad: outdoor shade half a stop to a stop too dark (Bistro's
  street, GI Arcade's gallery and shutters), and the one-bounce comparison of milestone 292 shows most of it is in its
  first bounce there, not in contact occlusion.
* The rooftops showcase without its SSAO and SSIL (over its gather): the same to the eye in five views, 0.3-0.4 ms less
  GPU on the square by day — left as it is, the owner's look; noted in decision 0433.
* Tools: `--set=env.*` arms of `run_benchmarks.py` merged into one capture session (`--merge`) share its reference.

## Next

Milestone 292: the gather's first bounce in outdoor shade.
