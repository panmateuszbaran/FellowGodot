# FellowEngine — milestone 264 report (casters under a texel left off the shadow map's level)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decision 0406.

Milestone 263's statistics took the virtual shadow map's static layers apart: on the square by day 1.4 of the 2.1
pages whose static layer is drawn a frame are coarse ones (half-metre texels, 64 m pages), each drawing every static
caster over it — 152 of the frame's 198 static draws — because a small caster had settled (a landed bird, a set-down
prop: 0.2 a frame) or changed (0.1).

* **Casters under a texel left off a level** (`shadows/virtual/min_caster_texels`, 1): a caster whose box across the
  light spans less than a texel of a level is not drawn on that level, and its changes do not draw that level's pages
  again. Its shadow there was under a texel.
* RTX, two runs each: static draws 198 → 101 a frame on the square, 197 → 109 in the demo, 311 → 172 in the orbit; the
  shadow passes 0.11-0.23 ms less within every round (2 texels saves no more). Pictures of the square and the cart at
  the floor of two runs (the brazier's fire and smoke, the chimneys' smoke and the fountain's spray differ between any
  two runs).
* lavapipe: the lab's views with 3 000 scattered boxes and the swinging ball the same pixels at 0, 1 and 2 texels.
* The regression suite 48/48 exact (the map off).

The map against the cascades alone on the hay cart's fast orbit, after milestones 263-264: the shadow passes 2.03-2.23
against 1.86-2.09 ms — nearly even; the opaque pass's soft shadows still 0.6 ms dearer there than the cascades' PCSS.
