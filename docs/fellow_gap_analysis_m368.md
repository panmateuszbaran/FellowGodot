# FellowEngine — where it stands after milestone 368

Status: assessment, 2026-12-09 (a follow-up to `fellow_gap_analysis_m355.md`). Milestones 356-368 all ran in the cloud,
on lavapipe, llvmpipe and the CPU; there was no RTX session.

## 1. The milestones

| milestone | decision | what changed | checked |
|---|---|---|---|
| 356 | 0513 KEEP (tools) | the kit's crowds step aside (NavigationServer3D's avoidance) | touching pairs 0.10-0.13 → 0 |
| 357 | 0514 KEEP | `CharacterBody3D.pushed(by, impulse, position)` | courses on both physics engines |
| 358 | 0515 KEEP | `FellowFoliagePusher3D`: plants pushed aside | lavapipe; +5-7 % CPU with eight balls |
| 359 | 0516 KEEP (fix) | a light function freed with its light | the editor check's 18 errors → 1 |
| 360-362 | 0517-0519 KEEP (tools) | the kit drives: `P.car()`, roads, rivals that drive themselves | play steps |
| 361 | 0518 KEEP (tools) | the kit's people stagger when pushed | play steps |
| 363 | 0520 KEEP | trampled plants (a compute kernel, a world-anchored texture) | lavapipe; a 3-minute soak |
| 364 | 0521 KEEP | the wind on Mobile (shared includes) | lavapipe; Forward+'s scenes identical |
| 365 | 0522 KEEP | the wind on Compatibility (`FellowCompatibilityWind`); Mobile's and Compatibility's wind shadows fixed | llvmpipe |
| 366 | 0523 KEEP | the wind's sheen on Mobile and Compatibility | +3.3-3.5 % brightness, as Forward+'s 3.4 % |
| 367 | 0524 KEEP (tools, a fix) | the kit on Mobile and Compatibility; Mobile's weather block written in a draw list fixed; `debug/mobile_full_precision` | the five examples' play steps drawn on three renderers |
| 368 | 0525 KEEP | trampling on Compatibility without compute | llvmpipe, as Forward+'s |

## 2. The scores again (judgment, as in m307-m355)

| area | m355 | now | why |
|---|---|---|---|
| vegetation near the camera | not worked on | **small-medium** | plants part round what moves through them and lie trampled behind it, sway in gusts with a sheen — on all three renderers. Not yet: the cost on the RTX (Wind Lab's pushers) or a phone; the terrain's grass blades bend only on Forward+ (FellowStrands are compute) |
| the three renderers alike | (not scored) | **medium** | the wind, pushers, trampling and sheen are the same everywhere. But Compatibility draws 23-31 % brighter than Forward+ in the kit's scenes (its direct light; Forward+ with FellowEngine off is as bright as with it on, so the difference is between stock's renderers). On lavapipe Mobile's half-precision shaders lose the sun in some materials; the diagnostic `debug/mobile_full_precision` turns that off. It is unknown whether a GPU does the same. |
| tools for agents and prototyping | medium | **small-medium** | the kit's games play on the web's renderer and phones' (checked drawn); cars, crowds, people who stagger. Not yet: a web export to share (Emscripten not available here) |
| a player's first start | medium-large | medium-large | not worked on (it needs the RTX) |
| characters | medium | medium | `pushed` and the stagger give them weight; hair and textures as before |
| frame pacing, GI, many shadowed lights, content | as in m355 | as in m355 | not worked on |

## 3. Learned on the way

* **A renderer's shortcut can undo a feature.** Mobile and Compatibility draw the shadows of a back-face-culled opaque
  material that does not write `VERTEX` with a shared default material. Wind materials counted as such, so their
  shadows stood still: a pushed bush was darkened by the shadow of where it stood. Forward+ had handled this since
  decision 0125. Looking at the picture found it; a statistic would not have.
* **One check per renderer is not a check of the renderer.** Mobile's wind passed its own scene (decision 0521), but the
  first kit example with grass and a transparent material raised "Updating buffers is forbidden during creation of a
  draw list" four times a frame. Playing real games on each renderer found it (decision 0524).
* **lavapipe is not a GPU in precision either.** The same Mobile frame is right in full precision and loses the sun in
  half precision. The material shape matters (Burley, GGX and sky light together), which suggests a compiler issue
  rather than overflow. Until it is checked on a GPU, Mobile pictures on lavapipe need the full-precision switch.
* **GL's compiler rounds what SPIR-V does not.** Wind materials without a wind differ from before by one level in
  0.2 % of pixels on Compatibility, even with the whole wind computation behind a uniform branch. Mobile's SPIR-V on
  lavapipe stayed exact. "Identical without the node" holds per scene there, not per material.

## 4. Next

1. On the RTX: the first start on a fresh driver (m355's next, still open); Mobile's half precision (does the sun go
   missing?); the pushers' and trampling's cost (Wind Lab `--wind_pushers`).
2. In the cloud: the terrain's grass blades on Mobile (FellowStrands: a compute rasterizer over Forward+'s buffers, a
   port of its own); MultiMesh culling by the wind's reach on Mobile and Compatibility.
3. Areas not worked on since m293: groomed hair, the look of many shadowed lights.
