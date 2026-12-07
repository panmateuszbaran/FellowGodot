# FellowEngine — milestone 338 report (a frame that presents nothing draws nothing)

Status: **FINAL** (2026-12-07). Branch `fellow/geometry`. Decision 0495. lavapipe in the cloud container (2 vCPUs), no
GPU.

## What

Milestone 337 found it with its play test: `RenderingServer.render_loop_enabled = false` did not stop drawing. The
main loop draws a frame it does not present — the render loop disabled, every window minimized — while the
RenderingDevice has resources freed in the frames in flight to process, and Godot's `draw(false)` draws every viewport
then, only not presenting. A UI with rounded `StyleBoxFlat`s redrawn every frame frees their polygons' buffers every
frame: Świetliki's lantern bar, and any health bar, loading bar or animated rounded panel. A minimized game with one
kept its whole rendering cost.

`rendering/fellow/frame/skip_unpresented_viewports` (on): such a frame runs its updates and the RenderingDevice's frame
(the frees processed), without drawing viewports, simulating GPU particles or rendering probes. Presented frames and
`RenderingServer.force_draw(false)` are unchanged.

## Measured

| Świetliki playing, a frame on lavapipe at 1280x720 | stock | on |
|---|---|---|
| drawn and presented | 1021 ms | 1036 ms |
| the render loop disabled | 990 ms | 38 ms |

## Checks

* The image regression suite with the editor build and the release template: 71 of 71 as their goldens, every
  template's picture as the editor's, no error (36 min on lavapipe).
* The agent toolkit's output is UTF-8 on Windows (milestone 337's MCP server failed there on an em dash; jobs m337a and
  m337b on the RTX laptop, headless: live, play and the MCP server, 10 of 10).

## Next

1. A first start that answers (milestone 336's next step 1): draws that do not wait for their ubershaders, the
   speculative compilations at low priority — measurable on lavapipe, where the first picture of a small game takes
   8-26 s of pipeline compilation (milestone 337).
2. Sharing a prototype as a link (a web export).
