# 0626 — a stand-in for what is not compiled yet

Status: **KEEP** (`rendering/fellow/frame/skip_uncompiled_stand_in`, on; acts only with `frame/skip_uncompiled_draws`,
which is off) · Branch `fellow/geometry` · Code: `forward_clustered/render_forward_clustered.{h,cpp}`,
`forward_clustered/scene_shader_forward_clustered.{h,cpp}`, `shaders/forward_clustered/scene_forward_clustered.glsl`,
`renderer_rd/pipeline_hash_map_rd.h` · Check: pictures of the exported showcase's first seconds on the RTX (jobs
m470a-m470e); the regression suite.

## Problem

Decision 0500's option leaves out of the frame what is not compiled yet. A first start is then playable within
seconds, but nobody had looked at what it shows. Pictures of the exported showcase (job m470a): ten seconds after its
first frame an empty plain with a few heads of hair in the air; at 20 s windows, boots and shutters without walls or
people; the town whole only between 20 and 40 s. The order is the compiler's, and what is large does not come first.
The very first frame also showed black shapes: the depth pre-pass had drawn surfaces the colour pass then left out.

## Change

* **An uncompiled opaque surface is drawn with a stand-in**: its own shape, light grey. Its own material takes over
  once compiled. One shader serves everything, so a handful of pipelines (one per pass and vertex format) show the
  scene.
* **The stand-in compiles at once.** The first version used Godot's default material: its pipelines, asked for first
  and with nothing else submitted beside them, still took the driver 12.6-14.8 s, since a lit material's code holds
  every light, shadow and GI path. The stand-in is unshaded, and the scene shader adds the environment's ambient light
  and the directional lights to it, without shadows: 0.6-0.9 s.
* **Its pipelines come first.** They are asked for as the scene's surfaces are set up, for the colour pass with every
  feature the project uses and for its depth pre-pass. Each compiles on a thread of its own, since the worker pool's
  queue has no front to put it at, and nothing held (decision 0500) is submitted while one compiles.
* **Depth and colour agree.** The colour pass compares depths for equality. A surface it drew with the stand-in is
  drawn with it in the next frame's pre-pass, and a surface the wind moves gets its own colour only over its own
  depth. (Before that rule foliage was black for up to three seconds: jobs m470c, m470d.) A surface no colour pass has
  come to yet is left out of the pre-pass while pipelines compile: no more black shapes.
* **Left out as before:** transparent surfaces, and those the stand-in would draw in another shape: cut out by alpha,
  moved by their shader's own code (a terrain's heights, billboards), points, particles, unshaded and stencil
  materials. The Mobile renderer leaves out everything uncompiled, as before.
* An export with the option on in the project has the stand-in's shader baked with the engine's own.
* `RenderingServer.fellow_get_stats()` counts `pipeline_stand_in_draws`; `FELLOW_PIPELINES_DEBUG` prints the stand-ins'
  compile times.

## Measurements

Cold starts of the exported showcase, RTX 5070 Ti Laptop, 1920x1080 (job m470e), pictures at set times after the first
frame:

| after the first frame | left out (before) | with the stand-in |
|---|---|---|
| the first picture, the rooftops | sky | the square's shapes, overexposed while the exposure settles |
| 10 s, the rooftops | a plain, fire, heads of hair | the square with its buildings, fountain and people, grey |
| 16 s, the rooftops | a brazier and poles on the plain | as above, the first materials in |
| 25 s, the rooftops | the square without its paving | whole |
| 2-10 s, the valley | sky and a fire | houses, well, logs and the player, grey; no ground |
| 16 s, the valley | sky, windows, the lake | whole |

The time to the first frame and to the last pipeline did not change (job m470e, cold starts in the laptop's slow
state): first frame 13.5-15.4 s with the stand-in (three starts), 13.8 and 14.6 s without; everything compiled after
113.5-118.7 s against 118.0 and 118.4 s.

The valley's ground is missing until its own shader is compiled (about 15 s): the terrain's heights are applied by its
material's code, so the stand-in cannot draw it.

The regression suite with the release template, on a build with decisions 0626 to 0628: 339 of 340 scenes identical;
`gi_cover` 1 level off on 0.08 % of its pixels in one of its two builds, SDFGI's known variation.

## Decision

Keep, on with the option. `skip_uncompiled_draws` itself stays off by default: without it a game's first frame comes
late but whole, as in Godot.
