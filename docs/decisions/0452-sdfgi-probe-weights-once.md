# 0452 — SDFGI's embedded probes' weights written once per probe

Status: **KEEP** (part of `rendering/fellow/sdfgi/skip_embedded_probes`, decision 0447; no setting of its own) · Branch
`fellow/geometry` · Code: `servers/rendering/renderer_rd/shaders/environment/sdfgi_integrate.glsl` (MODE_PROCESS),
`servers/rendering/renderer_rd/shaders/environment/gi.glsl` (`sdfvoxel_gi_process()`),
`servers/rendering/renderer_rd/environment/gi.{h,cpp}` · Check: the regression suite (its SDFGI scenes `weather_gi` and
`gi_cover`, with and without the screen gather); GI Arcade and GI Lab at 1080p on the RTX 5070 Ti laptop, the embedded
probes skipped and not, three runs each, interleaved, per pass (job m302a; job m300a measured decision 0447 so)

## Problem

Decision 0447 weighs a probe inside a solid as an occluded probe: the GI pass read SDFGI's distance field at each of a
pixel's eight probes — eight trilinear reads of a 3D texture at every pixel, the same eight texels for every pixel
between the same probes — 0.07-0.09 ms of the GI pass at 1080p on the RTX (job m300a: GI Lab 0.258 → 0.330 ms, GI
Arcade 0.330 → 0.416).

## Change

SDFGI's probe pass (`sdfgi_integrate.glsl`, MODE_PROCESS) runs once per probe of every cascade every frame, after the
cascades' voxels and distance field are updated and before the GI pass. It now reads the distance field at its probe —
with the gather's own coordinate, the probe's index times `probe_to_uvw`, passed in the push constant's former padding
so that it is the same float — and writes the gather's weight for the probe (0.01 inside a solid, 1 outside) to an R32F
array texture of the probes, one layer a cascade (`fellow_probe_weight`; 1 until the pass first runs). The gather reads
that texel (a probe index past the cascade's edge, which the normal bias can give, clamped: the distance field read
there was clamped to the edge too). With `sdfgi/skip_embedded_probes` off the pass writes nothing and the gather reads
nothing (the define is absent).

## Measurements

Lavapipe, the regression suite: every scene as its golden but one block of 5 × 3 pixels of `base/weather_gi`, one level
brighter, on the back wall beside the cube (blessed); `sdfgi_gather/weather_gi` and both `gi_cover`s as before. The
gather had indexed the distance field's array of cascade textures (`sdf_cascades[cascade]`) by each pixel's own cascade
without `nonuniformEXT`, which Vulkan leaves undefined where a subgroup's pixels lie in two cascades (lavapipe likely
reads one lane's cascade for all); the weights are one array texture with a layer a cascade, read per pixel.

The RTX, 1080p, GPU time a frame and the GI pass (`Render GI + Render Directional/SpotLight Shadows (Parallel)`),
three runs each, interleaved:

| | embedded probes not skipped | skipped (0447 as it was, job m300a) | skipped (0452, job m302a) |
|---|---|---|---|
| GI Lab, frame | 1.613 / 1.607 ms | 1.680 | 1.625 |
| GI Lab, GI pass | 0.258 / 0.256 | 0.330 (+0.072) | 0.278 (+0.022) |
| GI Arcade, frame | 1.827 / 1.948 | 1.947 | 1.976 |
| GI Arcade, GI pass | 0.330 / 0.353 | 0.416 (+0.086) | 0.385 (+0.032) |

(the first figure of a "not skipped" cell from job m300a, the second from job m302a: the laptop ran GI Arcade warmer
this time.) The probe pass the same (GI Lab 0.077 ms both ways, GI Arcade 0.085-0.087). Decision 0447's check now
costs 0.02-0.03 ms of the GI pass instead of 0.07-0.09.

## Decision

KEEP: the same weights (the pictures the same but where the earlier read was undefined) for a third of the cost.
