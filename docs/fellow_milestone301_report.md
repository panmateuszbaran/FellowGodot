# FellowEngine — milestone 301 report (what a sized omni light costs, and two ways to cut it measured)

Status: **FINAL** (2026-12-03). Branch `fellow/geometry`. Decisions 0450 and 0451; decision 0449 amended. In the cloud
(lavapipe) and on the RTX 5070 Ti laptop (jobs m301a-m301h: the osteria inside at 1080p, 54 runs of 3-10 s).

* **A sized omni light costs 0.8-0.9 ms.** The osteria's chandelier given its size (0.84 m: soft shadows from it, the
  hams', the hood's, the people's) takes the inside view from 8.77 to 9.58 ms a frame on the RTX at 1080p (three runs
  each, interleaved). Decision 0436 is fixed (milestone 298): 41 runs of the inside view with the chandelier sized this
  milestone, none lost. The shadow pass draws the same (2 013 against 2 016 draws a frame): the cost is the shading,
  Godot's PCSS — a blocker search of 12 taps and a filter of 12 at the showcase's quality — where a point light's 8
  filter taps are mostly skipped by the positional pyramid's early-outs (decision 0005).
* **Half the filter's taps under TAA: −0.06 ms** (decision 0450, `shadows/positional_soft_half_taps_temporal`, kept as an
  option, off). As decision 0410 does for the sun, the even or the odd taps by the frame; 9.58 → 9.51 ms, every run with
  it under every run without; the penumbrae the same to the eye, magnified four times a little grainier.
* **The pyramid's early-outs for the PCSS: exact, but slower** (decision 0451, rejected, removed). Before the blocker
  search — no blocker; the umbra — and after it — every filter tap alike — from the boxes of the atlas the taps can
  read (for an omni light, the paraboloid's image of the taps' cone of directions: a cap of the sphere maps to a disk).
  The same image off and on, but in a test scene the filter still ran in 74 % of the calls (92 % without): stock's
  search compares the atlas with the receiver's unbiased depth, so a receiver the light sees at a slant finds its own
  surface as blockers, and the boxes hold that surface closer than the biased receiver. On the RTX +0.27 ms (slower in
  every one of four interleaved rounds).
* **SDFGI's probes' visibility, FellowEngine's own** (decision 0449, amended): the distance field marched from the point
  towards each of its eight probes, a probe behind a solid weighed as the environment's occlusion weighs it. GI Lab's
  room 0.41 → 0.34 stops off a pixel, as the environment's occlusion (0.35); GI Arcade 0.33 → 0.36 (the march sees the
  gallery's curtains as solid, as SDFGI's cells do). Removed. The floor by the window wall, the largest error left, is
  not visibility: the probes 1.6 m up see the window, the floor at the wall's foot does not — parallax, which only a
  trace from the point (the screen gather, decision 0308) removes.

## Checks

* The image regression suite: 52 of 52 exact with decision 0450 (off by default); with the new `soft_lights` scene in
  `base` and `stock`, 54 (below).
* Decision 0450: a sized omni and spot light under TAA on lavapipe (on against off: at most 11 levels, 0.26 % of pixels
  over 2); the osteria on the RTX — GPU time, seven runs per arm over two jobs; frames with every frame drawn and the
  fire hidden, two runs off and one on, the penumbrae compared at four times.
* Decision 0451: a test scene of two sized omni lights and a sized spot light on lavapipe, off against on with and
  without TAA (0 pixels), its diagnostics' shares (`debug/scene_shader_experiments` 8); `soft_lights` the same with it
  on, off and with FellowEngine off; the osteria on the RTX, four arms interleaved four times.
* `climb_look.gd --passes=1` printed only the frame's markers on the RTX (the release template and the editor build
  alike): the passes were not timed separately; the shadow pass's draws (`--shadow_info=1`) were.

## Next

1. The sized chandelier is the owner's look to choose: 0.8-0.9 ms at 1080p for soft shadows in the osteria, stable now
   (`rooftops_osteria.gd`'s `chandelier_size`, 0: a point).
2. Decision 0447's check cheaper: the probes' insideness written once per probe in place of eight reads of the distance
   field per pixel.
3. From milestone 293's list: local lights' shadows the virtual way (the osteria's fire and lamps, the square at night),
   which would also give sized lights' penumbrae a cheaper footing than a per-pixel blocker search.
