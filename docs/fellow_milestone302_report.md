# FellowEngine — milestone 302 report (SDFGI's embedded probes' check a third of its cost)

Status: **FINAL** (2026-12-03). Branch `fellow/geometry`. Decision 0452. In the cloud (lavapipe) and on the RTX 5070 Ti
laptop (job m302a, 10 minutes: twelve timed runs at 1080p).

* **Decision 0447's check moved to the probes.** The GI pass read SDFGI's distance field at each of a pixel's eight
  probes to weigh one inside a solid as an occluded one — eight trilinear reads of a 3D texture at every pixel, though
  every pixel between the same eight probes reads the same eight texels. SDFGI's probe pass, which runs once per probe
  of every cascade every frame after the distance field is updated, now reads the field at its probe with the gather's
  own coordinate (the same float, through the push constant's former padding) and writes the probe's weight — 0.01
  inside a solid, 1 outside — to a small array texture, a layer a cascade; the gather reads one texel per probe.
* **The cost on the RTX at 1080p:** GI Lab's GI pass 0.278 ms against 0.256 without the check (it was 0.330 against
  0.258, job m300a), GI Arcade's 0.385 against 0.353 (it was 0.416 against 0.330): 0.02-0.03 ms instead of 0.07-0.09.
  The probe pass is unchanged (0.077 and 0.085 ms).
* **The same pictures**, but one block of 5 × 3 pixels in the regression suite's `weather_gi` one level brighter
  (blessed): the old read indexed the cascades' array of distance field textures by each pixel's cascade without
  `nonuniformEXT`, which Vulkan leaves undefined where a subgroup spans two cascades; the weights are layers of one
  texture.

## Checks

* The image regression suite with the release template: 54 of 54 as their goldens (`gi_cover` within its known one level,
  milestone 295), the release template as the editor build.
* The RTX: GI Arcade and GI Lab at 1080p, the check on and off (`sdfgi/skip_embedded_probes`, read at start-up), three
  runs each, interleaved, after a heat soak, per pass.
* A first build bound the weights at the probe pass's binding 15, which the thin covers (decision 0437) already use: the
  shader's reflection refused it (every SDFGI scene's GI gone, 504 errors); now binding 17.

## Next

1. The sized chandelier is the owner's look to choose (milestone 301: 0.8-0.9 ms at 1080p).
2. From milestone 293's list: local lights' shadows the virtual way (the osteria's fire and lamps, the square at
   night); the strands' bins (0.5 ms) before they become the hair's default.
