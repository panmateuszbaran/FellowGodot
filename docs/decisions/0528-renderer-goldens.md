# 0528 — Mobile's and Compatibility's goldens

Status: **KEEP** (tools) · Branch `fellow/geometry` · Code: `tools/fellow_regression/suite.json` (the `mobile` and
`compatibility` groups), `goldens/mobile/`, `goldens/compatibility/` · Check: the suite

## Problem

Decision 0526's sweep (`regression.py renderers`) checks the other renderers for errors and lets a person look; it has
no goldens. Only one scene, the meadow, was an exact check on Mobile and on Compatibility (decisions 0521-0522), so a
change to the shared scene code — the lights' include, the materials' shader, the scene data, Mobile's render pass set —
would pass the suite as long as Forward+ drew the same. lavapipe and llvmpipe are deterministic: the other renderers'
pictures can be exact checks too.

## Change

* `mobile`: `lights`, `materials`, `water` and `light_function` beside `meadow`, in full precision
  (`debug/mobile_full_precision`, decision 0524). The meadow's golden was blessed again in full precision: at most 7
  levels in 7 446 of its 147 456 pixels against the half-precision one, half precision's rounding.
* `compatibility`: `lights` and `materials` beside `meadow`.
* The goldens were looked at: the lights' colours and shadows, the materials' spheres, the water's waves, the sun's
  light function through the window; Compatibility brighter, as decision 0524 measured.

## Measurements

The two groups take 87 s on the cloud's two CPUs (49 s more than the two meadows alone). No engine errors.

## Decision

KEEP.
