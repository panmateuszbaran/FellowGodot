# FellowEngine — milestone 306 report (positional soft shadows without the receiver's own blockers)

Status: **FINAL** (2026-12-03). Branch `fellow/geometry`. Decision 0457. In the cloud only (lavapipe; the GPU not in use).

* **Why a sized omni light's soft shadows run their filter everywhere.** Godot's PCSS blocker search compares each tap
  with the receiver's depth unbiased; an omni light's depth is the distance from the light, so a surface the light sees
  at a slant finds its own texels a few steps away as blockers. In a test scene the filter ran in 76 % of the PCSS calls,
  mostly to compare lit surfaces with themselves — and lit faces came out with a speckle of self-shadowing.
* **The receiver's plane tells its own surface from a blocker** (decision 0457, `shadows/positional_receiver_plane`, on):
  the receiver's geometric normal from the pixel's position derivatives; each search tap compared with the plane along
  its direction too; where every blocker found is the receiver itself, lit without the filter. Otherwise stock's blocker
  average, penumbra and filter. The filter now runs in 20 % of the calls; 1 550 pixels of the test scene changed, at most
  12 levels, all of them lit faces losing their speckle. Spot lights (their depth perspective, their search biased)
  unchanged.
* **Tried and rejected:** the plane in the blocker average and the filter too. Closer to a 64-light reference on average
  (0.28 against 0.41 levels), but contact shadows came out wider and lighter than the reference: stock's self-blockers
  had been pulling the penumbra in near contacts.

## Checks

* Lavapipe: a sized omni light over a floor, a ramp, a wall, boxes and a pole, against 64 shadowed lights through its
  ball; the PCSS diagnostics (the share of calls that run the filter); the same with a sized spot light, aimed down and
  across.
* The image regression suite with the release template: 56 of 56 as their goldens (`gi_cover` within its known one
  level); `soft_lights` changed before blessing (804 pixels over 2 levels, at most 28: lit faces smoother; blessed in
  `base` and `sun_disk` after a look); `sphere_off` (now with this off too) still matches `stock_soft` exactly.
* Not measured: the GPU time (job m306a is ready: the osteria at 1080p, the chandelier a point, sized, and sized with this
  off; and its frames with decisions 0453-0457).

## Next

1. Job m306a on the RTX when the GPU may be used.
2. From milestone 293's list: local lights' shadows the virtual way.
