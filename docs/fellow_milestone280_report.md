# FellowEngine — milestones 280-281 report (the strands in the depth buffer and in the fog)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decisions 0420, 0421. Run on lavapipe alone (no GPU).

* **Milestone 280 (decision 0420).** The strands wrote no depth: smoke, glass and particles behind the hair were drawn
  over it, and TAA took the background's motion through the hair. After the composite a full-screen triangle over the
  strands' rectangle writes the nearest strand's depth where they cover half a pixel or more. `hair_check.gd --pane=1`
  (a transparent red pane behind the head): the hair before it brown as the ribbons', no longer red; the thin edges show
  what was behind them before the transparent pass (a blue fringe against the red pane: no order-independent
  transparency). Without the pane the pictures within 0.01-0.13 levels of milestone 279's. Figure
  `docs/showcase/hair_strands_depth_m280.jpg`.
* **Milestone 281 (decision 0421).** The strands' light is fogged at each segment end as the scene shader fogs a
  surface: the environment's fog (exponential or depth, height, sun scatter, aerial perspective) and the volumetric fog.
  `hair_check.gd --fog=0.4` and `--volumetric_fog=0.3`: within 0.3-2.4 levels of the ribbons' means (the strands' own
  light unfogged had been about 97 where the ribbons' was 173). Figure `docs/showcase/hair_strands_fog_m281.jpg`.
* The regression suite: 49 of 49 exact after each (no scene of it has strands with fog or transparency behind them).
* Next: the GPU's time of the strands (milestones 278-281) on the RTX, then whether they become the default.
