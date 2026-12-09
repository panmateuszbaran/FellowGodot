# FellowEngine — where it stands after milestone 355

Status: assessment, 2026-12-09 (a follow-up to `fellow_gap_analysis_m334.md`). Milestones 335-355: two nights on the
RTX (335-336, 342-343, 354) and the rest in the cloud on lavapipe and the CPU.

## 1. The milestones

| milestone | decision | what changed | checked |
|---|---|---|---|
| 335 | 0490 KEEP (option) | the dynamic buffers' device memory made at startup | RTX: the reference switch 93-157 → 24-27 ms with 512 MiB |
| 336 | 0491, 0492 REJECTED; 0493 MEASURED | a player's first run measured (the gas's pipelines in parallel and the waited-for pipelines first tried, not kept) | RTX: 85-94 s to the first frame on a fresh driver, 2.4 s with the shader baker and a warm driver |
| 337 | 0494 KEEP | a running game an agent drives (`fellow_agent.py live`, `play`, an MCP server) | lavapipe, the selftest |
| 338 | 0495 KEEP | a frame that presents nothing draws nothing | lavapipe: a minimized game 990 → 38 ms a frame |
| 339 | 0496 REJECTED | the surfaces' speculative ubershaders held back | lavapipe |
| 340-341 | 0497 KEEP (option, the showcase), 0498 REJECTED | a gather ray's hit lit cell by cell; the first bounce indoors, four ways tried | lavapipe against the path tracer; RTX: 0.02-0.05 ms |
| 342 | 0499 KEEP | a prototyping kit: Świetliki 914 → 302 lines (Three.js: 445) | lavapipe, play steps |
| 343 | 0500 KEEP (option) | a draw without a compiled pipeline left out | RTX, cold: the first frame 93-131 → 24-42 s |
| 344 | 0501 KEEP | a shader compiled variant by variant on a cache miss | lavapipe 25-30 → 13-15 s; RTX (354): 1-2 % |
| 345-349 | 0502-0506 KEEP | the kit's views, enemies round walls, sound from code, a play recorded as a video, 2D | lavapipe, play steps |
| 350 | 0507 KEEP | a frame's shadow cycles in one mapping of the instance buffer | lavapipe: 17 → 1 buffers; RTX (354): no change in the demo |
| 351 | 0508 KEEP (option) | decision 0500 on the Mobile renderer | lavapipe: the first frame 2.1-4.9 → 0.3 s |
| 352-353 | 0509, 0510 KEEP | characters pushed by rigid bodies, and by characters | courses on both engines, Linux and Windows the same |
| 354 | 0511 KEEP | the heightfields' and SDFGI regions' passes in the frame's mapping | RTX: the reference switch 148-153 → 27 ms without the reserve, which the showcase drops |
| 355 | 0512 KEEP | the kit's crowds and boulders | play steps |

## 2. The scores again (judgment, as in m307-m334)

| area | m334 | now | why |
|---|---|---|---|
| frame pacing | small | **small** | the reference switch, the last named hitch, gone without reserved memory (0511); the demo's frames within 30 ms |
| a player's first start | (in frame pacing) | **medium-large** | measured for the first time (0493): with the shader baker and a warm driver 2.4 s; on a driver that never saw the game 93-147 s to the first frame, 24-43 s with 0500's option (draws left out). What is left: every pass's pipelines made for each new surface at its first frame, their variants compiled to read their vertex input masks |
| tools for agents and prototyping | large (as "tools") | **medium** | a running game driven step by step, asserts, screenshots and videos; a kit in 3D and 2D with four example games; a game from code in a third of the lines. Not yet: a web export to share (Emscripten), avoidance for crowds |
| characters | medium | medium | they now meet the world physically — steps, pushing, being knocked, shoving each other (0311, 0312, 0509, 0510) — on both physics engines; the hair and the people's textures as before |
| GI | small-medium | small-medium | the first bounce indoors tried four ways (0498), none kept |
| many shadowed lights, vegetation, geometric detail, content | as in m334 | as in m334 | not worked on |

## 3. Learned on the way

* **A fix's premise is checked where the fix is meant to work.** Decision 0507 did what it said on its own scene (17
  buffers → 1) and nothing for the hitch it was written for: the showcase's buffers came from the particle colliders'
  heightfields. One diagnostic run naming the pass behind each new mapping (job m354d) found it; the guess had stood
  since milestone 335.
* **Two cores do not show what 24 threads do.** Decision 0501 halved Świetliki's first frame on lavapipe's two threads
  and gave 1-2 % on the RTX's 24, where the workers compile everything at once and the render thread's remaining work
  was a group enabled after the shaders were valid — then the same variants again for the vertex input masks.
* **A kinematic body hides its own physics.** Stock's recovery moved a character out of a boulder at no speed of its
  own: shoved 2.8 m, its velocity 0. The numbers looked like a push; the momentum went nowhere.
* **Physics is the same on both platforms.** The character courses' results on the Windows release template matched
  the Linux editor build lane for lane — enough to measure physics changes in the cloud and trust them on a player's
  machine.

## 4. Next

1. The first start on a fresh driver: the pipelines of passes a surface's first frame does not draw made later, or
   their vertex input masks without compiling the variant.
2. Avoidance for the kit's crowds (`NavigationAgent3D`); a web export of a prototype (Emscripten, when it may be
   downloaded).
3. The areas not worked on since m293: vegetation near the camera, the people's hair groomed as strands, many shadowed
   lights' look.
