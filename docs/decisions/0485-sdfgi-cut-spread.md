# 0485 — A camera cut's SDFGI voxelization spread over frames, one cascade a frame

Status: **KEEP as an option** (`rendering/fellow/sdfgi/voxelized_cascades_per_frame`, 0: stock's; the showcase uses 1)
· Branch `fellow/geometry` · Code: `environment/gi.{h,cpp}` (`SDFGI::update()`), `servers/rendering/fellow_gi_follow.h`,
`servers/rendering/fellow_settings.cpp` (the setting; `fellow_get_stats()["sdfgi_cascades_deferred"]`) · Check: the
rooftops' demo played through on the RTX with `showcase/tools/demo_perf.gd` (jobs m333b-m333f); GI Lab's cameras one
after another on lavapipe; the regression suite

## Problem

Milestone 333's frame-pacing audit: `showcase/tools/demo_perf.gd` plays the rooftops' demo (its thirteen shots,
`--demo --demo_quit`) at 1080p without vsync and records every frame — the GPU's time, the render thread's, the wall
clock's, the pipelines compiled, the camera's cuts and, with `--passes=1`, each pass's time. On the RTX (an RTX 5070
Ti Laptop GPU) the demo's median frame is 9.6-10.2 ms, but every camera cut has one frame of 25-35 ms two frames
after it (17 cuts a run): `Render SDFGI` 6-12 ms and `SDFGI Occlusion` 2.6-5.5 ms in that one frame. A cut moves
SDFGI's cascades at once — the finest too far to scroll (voxelized whole), the coarser by slabs — and Godot voxelizes
all of them, with each one's distance field (its jump flood over the whole cascade) and occlusion, in the frame.

## Change

`sdfgi/voxelized_cascades_per_frame` (0: all, stock's): at most this many cascades are voxelized in a frame, whole or
by a scroll's slabs. When more want to move, those left waiting the frame before go first, then the finest; the others
keep their place — their volume and their light stay consistent with each other — and move in a later frame, from
their old place by the whole distance. A cascade left waiting is taken the next frame before any other, so that none
waits for ever while the camera moves fast (the finest and a coarser one alternating). A cut's four cascades then move
over four frames, the finest first; walking, a coarse cascade's scroll waits a frame when a finer one scrolls in the
same frame. `RenderingServer.fellow_get_stats()["sdfgi_cascades_deferred"]` counts the cascades left for later.

Tried first: only the cascades voxelized whole (moved too far to scroll) counted. Job m333d: the cuts' worst frames
30 → 28 ms — at most cuts only the finest cascade moves too far; the coarser cascades' slabs cost as much (the jump
flood and the occlusion run over the whole cascade whatever the slab).

## Measurements

RTX, the rooftops' demo at 1080p, the template of job m333f, two runs of each value alternating (about 8000 frames a
run; the wall clock between frames, from the 61st):

| | 0 (stock) | 1 | 2 |
|---|---|---|---|
| median frame | 10.23, 9.62 ms | 9.63, 9.64 | 9.68, 9.65 |
| p99 | 17.82, 15.71 | 16.06, 15.58 | 15.85, 15.94 |
| p99.9 | 42.51, 31.16 | 23.28, 21.63 | 26.42, 25.34 |
| frames over 25 ms | 27, 16 | 7, 5 | 10, 9 |
| frames over 33.3 ms | 18, 6 | 3, 4 | 4, 3 |
| the GPU's worst frame of the eight after each cut, the median over the cuts after the reference shot's | 29.2, 27.6 ms | 16.5, 16.9 | 21.0, 20.5 |
| cascades left for a later frame | 0 | 137-141 | 45 |

With the passes' timestamps, the frames after each cut (`Render SDFGI` / `SDFGI Occlusion`, ms): stock's one frame of
8.4-12.2 / 2.6-5.2 (the run's first cut 12.2 / 4.0, the house's 11.8 / 5.1, the roof's 11.3 / 2.9) becomes three to five
frames of 1.4-5.1 / 0-2.0 (2.2, 2.9, 3.6, 1.9, 2.2; 1.6, 2.4, 2.8, 2.8 / 1.4; 2.4 / 1.4, 3.7, 3.9, 1.7).

The worst frames left are not SDFGI's: the reference shot's first two frames (60-83 ms: its new pipelines drawn with
the ubershader, decision 0486) and one frame of the wide climb's shot in some runs (43-50 ms, the same cause).

The picture: after a cut the coarser cascades take their new place one to three frames late; SDFGI's probes converge
over several frames anyway (`sdfgi_frames_to_converge`). The frames saved 1, 2, 3, 5 and 10 frames after each cut
(`--cut_images`) show no step in the light. Lavapipe, FellowBench's GI Lab, its four cameras one after another (each a
cut: 24-30 cascades left for a later frame in a run with 1), captured 3 and 12 frames after each cut with 0 and 1: the
same light within 0.001 stops on average, no pixel 0.1 stops apart (the views' own light still converging between the
two: the room 0.045 → 0.082).

The image regression suite with the release template (the setting 0): 71 of 71 as their goldens (`gi_cover` within its
known one level).

## Decision

KEEP as an option (0 by default: stock's frames). 1 for a game with camera cuts or teleports — the cuts' spikes gone
for the coarse cascades' light a few frames late; 2 halves them. The showcase uses 1 since milestone 333.
