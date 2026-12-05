# FellowEngine — milestone 325 report (a screen's blur textures kept)

Status: **FINAL** (2026-12-05). Branch `fellow/geometry`. Decision 0477.

Decision 0472 lets a SubViewport's picture light a room through an AreaLight3D (a screen), copying it into the area light
atlas and making its place's blurred mipmaps again before each view's 3D render — with stock's code, written for an atlas
made once, which creates a blur texture for every mipmap level (a view and a framebuffer for the first), blurs through
them and frees them: seven or eight textures made and freed a screen each frame.

* **Decision 0477** (under `rendering/fellow/area_light_atlas/dynamic_textures`): the blur textures and the first's
  framebuffer kept in the texture's atlas entry and used again the next frame; freed when the atlas is made again or the
  texture leaves it.

## Checks

* Lavapipe (`benchmarks/tools/light_function/light_function.gd --light=area`, a SubViewport and an AnimatedTexture
  switching patterns): frames 50, 61, 62, 80 the same pixels as the build before.
* The new `benchmarks/tools/light_function/screen_perf.gd` (screens round a floor): the same video memory, steady over
  300 frames; its CPU times on lavapipe vary more between runs than between the two ways (the cloud's two cores shared
  with the CPU rasterizer) — the RTX's are the ones to read.
* The image regression suite with the release template: 71 of 71 as their goldens (`gi_cover` within its known one
  level).

* RTX (job m325a, `screen_perf.gd` at 1080p, four runs a build interleaved): eight screens of 256 × 144 the render
  thread 0.662 → 0.667 ms and the GPU 1.674 → 1.670 ms (no difference); sixteen of 512 × 288 1.578 → 1.475 ms and
  2.906 → 2.940 ms; stock (the screens' first pictures) 0.081 and 1.539 ms. The same pixels from both builds. A screen
  costs the render thread 0.07-0.09 ms a frame (recording its copy and its levels' blurs), not the textures' making.

## Next

1. The screens' copies and blurs recorded together, if a scene of many screens needs it.
2. The local maps' shadow passes (2.0 ms over the atlas in the osteria).
3. A sun's light function in the Mobile renderer; VoxelGI's.
