# FellowEngine — milestone 272 report (micro-shadows)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decision 0414.

* **Micro-shadows** (`rendering/fellow/shading/micro_shadows`, off by default; the showcase on): the directional
  lights' light at a pixel times saturate(|N.L| + 2 AO² − 1), AO the material's own (before SSAO) — Naughty Dog's
  micro-shadowing (The Technical Art of Uncharted 4, SIGGRAPH 2016). A normal map casts no shadows: the joints between
  the showcase's ashlar blocks and the gaps between its setts stayed lit under a grazing sun or moon wherever their
  normals faced it. Now they go dark there; where AO is 1 nothing changes.
* RTX: the opaque pass on the square 3.48 ms without, 3.48-3.55 ms with. Pictures (`docs/showcase/micro_shadows_m272.jpg`):
  by day the façades' joints and a house's face under the grazing sun darker (2.51 levels on average against 0.20
  between two runs without), the setts by the hay cart (1.44 against 0.03), the osteria's door at night (1.46 against
  0.32: its joints no longer bright lines under the moon).
* The directional lights only so far.
* The regression suite 48/48 exact (the setting off).
