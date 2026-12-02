# FellowEngine — milestone 299 report (SDFGI's probes inside walls left out; a frame's writes made visible to the next)

Status: **FINAL** (2026-12-02). Branch `fellow/geometry`. Decisions 0447-0448. In the cloud only (lavapipe), as the
owner asked: no GPU this milestone.

* **SDFGI: probes inside solids left out of the gather — `rendering/fellow/sdfgi/skip_embedded_probes`** (decision
  0447, on). SDFGI places a probe every 8 cells whatever the scene, some inside walls, ceilings and the ground. Their
  rays start the probe bias (1.1 cells) out, which is out of a thin solid on both sides, so such a probe sees the room
  and the sunlit outside at once; the gather weighed it in on the floor and the ceiling along the walls. It now weighs
  as an occluded probe (×0.01). Against the path tracer: GI Lab's room 0.54 → 0.41 stops off a pixel (bias +0.33 →
  +0.27; the environment's occlusion, for comparison, 0.34), its first bounce 0.77 → 0.65; GI Arcade 0.39 → 0.33 (its
  too dark gallery and shutter room brighter, −0.34 → −0.26): every view of both scenes as good or better. Two other
  ideas measured and dropped: tracing an embedded probe's rays from where they leave the solid (0.43; the bias already
  takes most rays out of thin walls) and starting a probe's rays no further out than its nearest surface (no better:
  the leak is the embedded probes, not those beside a wall). What remains is mostly near-field occlusion — floors under
  tables and in corners that the path tracer leaves near black get light from probes 1.6 m away — which is SSAO's and
  the screen gather's part.
* **A frame's writes made visible to the next frame — `rendering/fellow/frame/graph_frame_barriers`** (decision 0448,
  on; milestone 298's "Next" 3). Godot's render graph forgets a resource's writers at each new graph, and a use with the
  usage the resource already has gets only the earlier graph's stages: no memory dependency between frames, which
  nothing else orders. `graph_dump_check.py --from` found it in the RTX's dump (the depth buffer loaded by the next
  frame's first draw list, the tonemapper's output written again) and in Fire Lab's frames on lavapipe (the depth
  pre-pass); with the change none (one more in Fire Lab either way was the log's: a report from another thread printed
  into the middle of a barrier's line). About ten uses a frame get it (Fire Lab 9, Slice Lab 12), merged into barriers
  the levels have anyway (as many barriers emitted with it as without); the pictures unchanged. The validation layer's
  submit-time checks report nothing either way.

## Checks

* GI Lab (both views of the room) and GI Arcade (four views) against the path tracer on lavapipe, 320 × 180, with
  `benchmarks/tools/gi_reference_compare.py` and log-ratio maps; the change's own setting off reproduces milestone
  297's numbers exactly.
* Four consecutive frames of Fire Lab and Slice Lab dumped (`debug/graph_dump`) and replayed with
  `graph_dump_check.py --from 0 --graph 3 --stages`, the frame barriers off and on; both scenes run again under the
  Khronos validation layer's synchronization validation (submit-time checks on), off and on: no hazard reported.
* The regression suite on lavapipe, the editor build and the release template: 48 of 52 scenes exact; the four
  changed are decision 0447's (weather_gi and gi_cover, with SDFGI's probes and with the screen gather: the walls'
  bottoms by the ground darker, the gallery's back wall brighter), looked at and blessed; the template's pictures the
  editor build's (gi_cover's within its known level).
* The settings' class reference regenerated (`doc/tools/fellow_settings_docs.py`, 421 settings).

## Next

1. Time decision 0447's eight extra reads in the GI pass on the RTX (the occlusion reads as many), and GI Lab's room
   there.
2. SDFGI's near-field occlusion with probes: the screen gather (decision 0308) as the default where it pays, or
   contact occlusion from the distance field.
3. The sized chandelier back in the showcase once its other views run without loss (milestone 298's Next 1).
