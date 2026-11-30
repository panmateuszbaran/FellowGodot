# FellowEngine — milestone 290 report (the showcase looked at on the RTX: the gown, the brazier, the osteria; a crash)

Status: **FINAL** (2026-11-30). Branch `fellow/geometry`. Decisions 0430, 0431, 0432. The RTX 5070 Ti laptop at 1080p
(jobs m290a-q) and lavapipe.

With the GPU back, the showcase was looked at by day and at night, and over seconds rather than single frames. Three
things read badly; fixing the third found a crash.

* **Giulia's gown** (decision 0430; figure `docs/showcase/giulia_gown_m290.jpg`). MakeHuman fitted the gown's weights
  from the legs under it — each side to its own leg, as trousers — so walking it parted over the leading leg (the thigh
  and the boot through it), and its hanging sleeves rode the forearms out at the hips. `FellowPerson` now rewrites the
  gown's skin buffer once per mesh (`RenderingServer.mesh_surface_update_skin_region`): below the hips each side
  follows its thigh, the middle blended over 12 cm, the shins more towards the hem, the drapes hanging partly from the
  chest. Lavapipe and the RTX, the walk from the front and the side: closed in every phase (a share of the hips' in the
  skirt let the thigh through again). 150 ms once, at load.
* **The brazier** (decision 0431; figure `docs/showcase/brazier_m290.jpg`). Followed for 16-44 s, its flames grow as
  the logs catch into a two-to-three-metre column of pale flame, by day under a large white cloud — its usual state
  (decision 0413 had judged it from three frames). Eleven variants on the RTX: the smoke's density takes the cloud; the
  flames' height is the fuel (the emitter's and the logs'); with less fuel the flames were blobs a few cells across,
  often lying sideways — the gas box was 3 × 5.5 × 3 m at 56 cells (9.8 cm). Now 2.2 × 3.2 × 2.2 m (5.7 cm cells), the
  emitter's fuel 1.2, the logs' flame 0.5, the smoke's density 1 and dissipation 0.5, the turbulence 2, the fire light
  1.6: half-metre flames that lick, a faint plume, the same GPU time (9.6-10.2 ms night frames either way).
* **The osteria's chandelier** and **a crash** (decision 0432; figure `docs/showcase/osteria_m290.jpg`). One omni light
  for the chandelier's six candles, at the ring's centre inside the four rods that hold it, threw dark wedges and bands
  over the walls. Giving it the ring's size (soft shadows) crashed the editor build when every frame was drawn:
  `LocalVector::operator[]` out of bounds. The Windows build has no symbols; relinked with a linker map
  (`linkflags=/MAP`, a minute), the crash's addresses named `_fellow_persistent_check()`: decision 0022's persistent
  instance data keeps a list of the entries written in each frame, sized to the buffer on the assumption that a surface
  is written at most once a frame — but an instance paired with a soft-shadowed light is made again, its surfaces
  written once more, and the osteria's first drawn frame paired all of them. An overflowing list now makes the regions
  catching up from it take every valid entry. The soft shadows cost 1-2 ms there; the chandelier instead casts no
  shadow (the same look where it mattered, 8.50 ms).

## Also found

* **The brazier in the rain** (weather 4): in 5 of 20 runs of `climb_look.gd --view=brazier --weather=4` the GPU was
  lost (in `nvoglv64.dll`) or the run hung, always just after its first saved frame (4 s) — with the old brazier (1 of
  5) as with the new (4 of 15), every time in runs drawing only the saved frames; the last eight runs (four drawing every
  frame, four only the saved ones) all passed. Not pinned down; the next thing to look at.
* `climb_look.gd`'s image runs wait for a vsync'd present: with the laptop's display asleep one hung for 12 minutes.
  The jobs now pass `--disable-vsync`.
* Thin dark arcs on the osteria's back and right walls, with or without the chandelier's shadow (not looked into).

## Checks

* The regression suite on lavapipe (the persistent data's fix; the editor and the release template): 49 of 49 exact,
  the template identical to the editor build.
* The showcase's scripts load and run (`person_look.gd`, `climb_look.gd`'s programs on the RTX).

## Next

1. The rain's lost GPU (above).
2. Milestone 291: the screen gather's contact detail (decision 0433), measured against the path tracer.
