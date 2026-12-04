# FellowEngine — milestone 318 report (IES profiles in the editor)

Status: **FINAL** (2026-12-04). Branch `fellow/geometry`. Decision 0470. In the cloud (lavapipe); no GPU for now.

Milestones 315-317 made IES profiles work on surfaces, in the fog and in the GI. This one makes them easy to use and
hard to get wrong.

* **Ready-made lights**: the 3D toolbar's FellowEngine menu adds an *IES Downlight* (an omni light with a built-in
  downlight's profile) and an *IES Spot Light* (pointing down, its profile made for its 40-degree cone); their
  `FellowIESTexture` takes a manufacturer's `.ies` for its Profile.
* **Warnings**: an OmniLight3D or SpotLight3D whose projector's `FellowIESTexture` is made for the other kind of light,
  or for another spot angle (the profile stretched), says so, and the warning follows the texture as it is edited.
  Stock's "Projector texture only works with shadows active." is given only with FellowEngine off (decision 0467 made
  projectors work without shadows).

## Checks

* The editor check (`benchmarks/tools/editor_check/`): passes, with the two setups (no warning, undone) and five new
  warning cases.
* An idle editor with `idle/IESLights.tscn` open: 1 frame drawn in 10 seconds.
* The setups' lights rendered with their built-in profiles: the downlight's scallop and little uplight on a wall, the
  spot's pool and soft field.
* The image regression suite with the release template: 66 of 66 as their goldens.

## Next

1. On the RTX when it may be used: milestone 314's two decisions in the osteria, the profiled lights' cost (surfaces,
   fog, GI).
2. The local maps' shadow passes (0.6 ms more than the atlas's in the osteria).
3. Areas not worked on since m293: GI's thin geometry and small rooms, hair as strands by default, vegetation near the
   camera.
