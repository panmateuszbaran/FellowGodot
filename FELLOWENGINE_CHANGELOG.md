# FellowEngine changelog

FellowEngine is a fork of Godot 4.7.2-stable. Its work is on the Forward+ renderer (and, from milestone 15, on
skeletal animation, physics and new nodes for smoke, fire, burning, water, rain, wind and far objects), measured on an
RTX 5070 Ti Laptop GPU at 1920x1080 against stock Godot 4.7.2. Every change sits behind a project setting under
`rendering/fellow/`, or in a node that does nothing unless a scene contains it; the settings are documented in
[docs/FELLOWENGINE_OPTIONS.md](docs/FELLOWENGINE_OPTIONS.md) and each decision in [docs/decisions/](docs/decisions/).
"Exact" below means the same pixels (or physics state) as without the change: bit for bit on lavapipe (a CPU Vulkan
driver), bit for bit or at the run-to-run floor on the RTX. Percentages against stock are frame time unless noted.
Godot's own changelog (the upstream 4.7.2 changes) is [CHANGELOG.md](CHANGELOG.md).

## Milestone 471 — a first start in its own colours, and moving (2026-12-23)

- With `skip_uncompiled_draws` on, a material whose lit shader is not compiled yet is drawn with its own code and a
  plain light (decision 0627; part of `skip_uncompiled_stand_in`). The showcase's square on the RTX has its textures 4 s
  after a cold start's first frame and its people their clothes after 10; terrains are there from the first second.
  Shadows and other lights come with the lit shaders, 14-40 s.
- The game moves from its first frame (decision 0628): the second came 5 s after the first, the main thread waiting
  for tasks queued behind 24 compiling workers. It now runs them itself: 0.2 s. This one acts in every game.

## Milestone 470 — a first start shows its scene (2026-12-23)

- With `skip_uncompiled_draws` on, what is not compiled yet is drawn in grey, not left out (decision 0626;
  `skip_uncompiled_stand_in`, on). A cold start of the showcase on the RTX showed hair, boots and windows in the air
  for its first 20 s; now the square stands from the second frame with its buildings and people in grey, and each
  material replaces the grey once it is compiled. Terrains and alpha-cut foliage still appear when they are compiled.
- No more black shapes in such a start's first frame.

## Milestone 469 — a first start's first frame (2026-12-23)

- With `skip_uncompiled_draws` on, the showcase's cold first frame on the RTX comes after 8.6 s instead of 14.9
  (medians of five; decisions 0624, 0625). The effects' compute pipelines, 135 of them, are compiled by the worker
  threads together instead of one after another on the render thread, and the 2D renderer no longer waits for a free
  worker to compile its one pipeline. The frames are the same; without the option neither change acts.
  (Corrected: the second frame then took 6-7 s, so the game moved no sooner; milestone 471 fixed that.)

## Milestone 468 — a player's first start: quitting, and the shaders scripts make (2026-12-23)

- Quitting while pipelines compile (decision 0622): the game no longer compiles what is queued before it ends, and no
  longer hangs. The showcase on the RTX, quit in its first start: 5 of 13 runs never ended and the others took about
  110 s, 35 s of them play; now 43-49 s, 35 of 35. The hang is stock Godot's: its thread pool waits for ever at the exit
  when low-priority tasks are queued. New check: `benchmarks/tools/quit_check/`.
- Recorded shaders (decision 0623): `rendering/fellow/pipelines/record` also keeps the shaders made in scripts, and the
  next export with the shader baker bakes them. The showcase's cold start compiles 9 shader variants instead of 160.
- Recorded pipelines replayed at load no longer fail for shader variants not enabled yet (their materials could stay
  undrawn), and no longer stand in front of what the first frame needs.
- `FELLOW_PIPELINES_DEBUG` also names the pipelines the render thread compiles itself, with their times.

## Milestone 467 — motion warping from the editor (2026-12-20)

- `FellowMotionWarp3D.target_nodes` and `facing_nodes` (decision 0621): a window's target or facing is a node's in the
  scene, followed each step — a marker moved in the editor, a foe that moves. The FellowEngine menu's "Add Motion
  Warping" adds a body that climbs onto a marker beside a wall: move them, play. The node no longer acts in the editor
  (a clip previewed there had moved the edited body 1.98 m). The editor check now plays the setup as a game.

## Milestone 466 — the rooftops' vault: its planted hand measured (2026-12-19)

- `showcase/tools/vault_contact_check.gd` (decision 0620, MEASURED): the vaulting hand is 0.6-1.0 m from its place on
  the top while it should be planted, at walls of 0.7 to 1.3 m: the body is lifted so its capsule clears the top, and
  the clip itself (keyed for a 1 m wall) does not reach its wall. Warping the vault onto the hand, as the mantles, put
  the hand on the top but the legs through the wall: the clip must be keyed again first. The engine is unchanged.

## Milestone 465 — motion warping's facings, and clips that turn (2026-12-18)

- `FellowMotionWarp3D.set_target_facing()` (decision 0619): a window sets the way the body faces at its end as well as
  where it stands — the turn beyond the clip's own spread over the window, exact on the step that ends it (a vault
  square to its wall, a sit facing out). A clip that turns now goes where its root goes: its way is placed in its own
  frame, not turned a second time by the body's turn (a 45° turn had ended 0.59 m to the side). Seven new lanes in
  `motion_warp_check.gd`, all 14 within 0.001 mm and 0.0001° at 24 to 144 steps a second.

## Milestone 464 — the baked people's first start on the RTX (interrupted) (2026-12-18)

- A measurement, no change (jobs m464a, m464b; stopped when the owner asked for no more GPU work): the exported
  showcase with decision 0609's hook draws its first frame after 96.1 and 97.8 s from a cold start, as milestone 343's
  export without it (93-131 s): the surfaces' pipelines, not the people's shaders, hold the first frame with the
  showcase's settings. Found: Godot's shader baker adds to each export every shader its export folder's list ever
  held, so a second export carried the first's. The clean comparison remains to be run.

## Milestone 463 — the health on the RTX after milestones 446-462 (2026-12-18)

- A measurement, no change (job m463a): Slice Lab's 30-minute soak at 1080p — 214 fps, 9 hitches (0.31 a minute),
  no growth in memory or objects, no engine error in play; the showcase's rooftops demo, five minutes, every frame —
  GPU 8.2 ms, the frame 10.9 ms (mean), no error.

## Milestone 462 — the showcase's player mantling, filmed on the RTX (2026-12-18)

- `showcase/tools/climb_look.gd --program=mantles` (`--mantle_heights=`, `--mantle_windows=0`): on the square, a wall
  of each height put up in turn, the player running at it and mantling onto it, filmed from the side. On the RTX (job
  m462a): the player dressed as a person onto walls of 1.1, 1.85 and 2.3 m with the clips' contact windows
  (milestones 458-459) and without them (`docs/showcase/mantles_rtx_m462.jpg`).

## Milestone 461 — the mantles filmed (2026-12-18)

- `showcase/tools/mantle_contact_check.gd --film=<dir>`: each lane's mantle filmed from the side, every frame from its
  start to a third of a second after its end, the pose's own blends off. With `--windows=0` against the default: the
  rooftops' mantles before and after milestones 458-459, side by side (`docs/showcase/mantles_film_m461.jpg`).

## Milestone 460 — the strands on the RTX (2026-12-18)

- Decision 0618 (a measurement): on the RTX 5070 Ti laptop the strands lit as fibres (decision 0614) cost 0.11 ms of
  GPU more than Kajiya-Kay's for four heads of 10 000 strands close up (3.19 against 3.07 ms; the ribbons 2.11), 0.03 ms
  as a group. The showcase's people with strands look as with their cards, Rosa's white bob darker: the strands stay
  off for the people.
- `strands_bench.gd --hair_modes=ribbons,strands,fibres`.

## Milestone 459 — the jump onto a high ledge slowed (2026-12-17)

- Decision 0617: a mantle clip warped to its hands' contact (decision 0616) plays its jump to the contact √k times as
  long where its rise is scaled up by k (at most twice): a higher jump takes longer, as a real one does. Onto 2.3 m the
  rooftops' jump rose at up to 4.2 m/s, from 6.9; the mantle 1.27 s, from 1.12. The hands still on the edge at the
  clip's contact.
- `mantle_contact_check.gd` reports the jump's own fastest rise and the mantle's time.

## Milestone 458 — the rooftops' mantles grip the edge at every height (2026-12-17)

- Decision 0616: `FellowTraversal3D` warps a mantle clip marked with its hands' contact (`hands_end`) by that window,
  as `FellowMotionWarp3D` does: by the contact the body is where the clip has it, measured back from the top; after it
  the clip's pull-up as it is. One scale over the whole clip had left the hands 0.4 to 0.6 m from the edge.
- The rooftops' low and high mantle clips are marked (0.14 s, 0.24 s). At the contact their hands are within 30 mm of
  the edge's height and 0.1 m of its holds, from 0.4 to 0.65 m; onto a 2.3 m ledge the jump to it is quicker (the
  body's fastest rise 5.2 → 6.9 m/s).
- New check `showcase/tools/mantle_contact_check.gd` (`--pictures=` films each lane at its contact).

## Milestone 457 — motion warping: one clip, any ledge (2026-12-17)

- Decision 0615: `FellowMotionWarp3D` (module `fellow_animation`), a node beside the character: it moves the body by
  the root motion of the clip an `AnimationPlayer` plays, and within windows marked on the clip (markers
  `<name>_start`, `<name>_end`) bends it so that the body reaches the target the game gives each window: a climb made
  for a 1.9 m ledge reaching ledges of 0.75, 1.5 and 2.5 m, the hands on the edge. The rise is scaled, the way across
  turned and scaled; a target that moves is followed.
- New check `benchmarks/project/bench/motion_warp_check.gd`: eight lanes, at 24 to 144 steps a second, every window's
  end on its target to the millimetre.

## Milestone 456 — FellowHair3D's rasterized strands lit as fibres (2026-12-17)

- Decision 0614: `FellowHair3D.shading` — `SHADING_KAJIYA_KAY` (the default, as before) or `SHADING_FIBRES`: the strand
  rasterizer lights strands as `BaseMaterial3D.hair` lights hair cards (decision 0607's lobes at `fibre_roughness`,
  Lambert's diffuse about the hair's shell normal out of the scalp). The fibres' functions moved into their own include
  (`fellow_hair_fibre_inc.glsl`), shared by the scene shaders and the rasterizer.
- The showcase's strands (still off) use it. Backlit, Giulia's strands 52 % → 90 % of her cards' light, with
  their sheen over the top; Marco's nearer; Rosa's white bob darker (its side away from the sun, as on the cards).
- New suite scene `hair_strands_fibres` (Forward+, Mobile).

## Milestone 455 — FellowHair3D's guides each their own colours (2026-12-17)

- Decision 0613: `FellowHair3D.guide_colors` (empty): each guide's root and tip colours, two a guide; each strand mixes
  its guides' as its position between them is. In the guides' texture after its two halves, for the ribbons and the
  strand rasterizer alike.
- The showcase's strands (still off) take them from the hair cards' texture near each guide
  (`FellowPerson.strand_card_colors`). One colour for the head had drawn Rosa's white crown mid-grey: her rasterized
  strands over it 47 % of the cards' light, 76 % with the cards' colours. What is left is the strands' light.
- New suite scenes `hair_guide_colors`, `hair_strands_guide_colors` (Forward+, Mobile, Compatibility).

## Milestone 454 — the people's eyes: wet at last, and a cornea that reflects (2026-12-17)

- Decision 0612, found: decision 0385's wet eyes never applied. The eyes' glTF material blends by alpha, as the hair's
  does, so from milestone 243 on they took the hair cards' branch of `FellowPerson._materials`: dull (roughness 0.8),
  no clear coat, no lids' occlusion, tinted with the hair's colour. The eyes are now matched first.
- The cornea, which the eyes' material cuts away, is drawn as its next pass and only reflects
  (`fellow_cornea.gdshader`: premultiplied alpha, alpha 0, roughness 0.03, reflectance 0.025): the catchlight of the
  sun on the iris, and the sky's sheen. The eyeball's clear coat is kept off the irises (a 128 × 128 mask), which it had
  given a second reflection under the cornea. `FellowPerson.eye_cornea` (on).
- Close up, a fifth to a third of each eye's pixels change; three of four people take a catchlight (+177 to +237).

## Milestone 453 — hair's back faces keep their front's normal (2026-12-17)

- Decision 0611: a material that writes `HAIR` keeps its normal on its back faces, where Godot turns a back face's
  normal towards the eye (all three renderers). The showcase's hair cards are drawn from both sides; at the hair's
  silhouette their back faces' flipped normals pointed into the head, away from the light, and drew a dark line round
  the hair close up. Rosa's outline at 0.83 m: pixels darker than 110 next to the sky 98 → 22, as with back faces
  culled.
- Rosa's bob loses its outline and a bright line by her cheek; Giulia's ponytail most of its black stripes. No cost.
- New suite scene `hair_back_faces` (Forward+, Mobile, Compatibility): two caps of hair cards seen from below.

## Milestone 452 — the colour under transparent texels in glTF files (2026-12-17)

- Decision 0610: the scene importer's `gltf/fix_alpha_border` (off), and `GLTFState.fix_alpha_border` at run time, fill
  the colour under the transparent texels of base colour images that their materials cut or blend by alpha. Each takes
  the alpha-weighted colour of the nearest opaque texels at any distance (push-pull). Exporters write black there, and
  filtering and mipmaps averaged it into the hair cards' edges: at a 64 × 64 level, 79 % of the partly transparent
  texels of Rosa's bob drew more than 20 % too dark (2 % filled), and the eyelashes' 96 % (0 %).
- The showcase's people are imported with it. Their hair's rims at a distance are lighter, and decision 0607's strand
  weight, which the black had raised, falls towards the model's 1 (Rosa's mean 1.46 → 1.09). Aldo's white blotch at the
  hairline and Giulia's pale patches fade.
- Found: the dark line round the hair close up comes from the double-sided cards' back faces, whose normals are flipped.
- New suite scene `alpha_fill`: a hair card read from a glTF file in memory, stock and filled, at four sizes.

## Milestone 451 — the people's materials baked into an export (2026-12-17)

- Decision 0609: Godot's shader baker asks each exported node's script for a static `_fellow_bake_materials()` and bakes
  the materials it returns. The showcase's crowd returns the people's materials, which are made at run time from their
  imported meshes' (`FellowPerson.bake_materials()`; `FellowPerson` is now a `@tool` script).
- An export of the people run from an empty shader cache on lavapipe: 150 variants (37.3 s) compiled in the first 30
  frames → 0.
- The baker's queued variant sources are held as UTF-8: the export with the hook had been killed at 6.2 GB.
- Found: baked shaders are keyed by the engine's commit, so the export template must be built from the editor's.

## Milestone 450 — the hair cards' fibres along their traced strands (2026-12-17)

- Decision 0608: the showcase's hair cards take their fibres' direction from the strands traced over them (the guides
  FellowHair3D grows from) in place of the flow map's, which flipped and mirrored between the cards' UV islands: under
  milestone 449's fibres, pale patches with the cards' edges for borders, and Giulia's brown hair bleached at a few
  metres. Vertices off their neighbours by more than 60°: 32-572 a hairstyle with the flow map, 2-22 traced.
- `FellowPerson.hair_traced_fibres` (on): each hair vertex's tangent turned along its nearest guides, on a copy of the
  mesh made once per hairstyle (105-494 ms); the flow map where a person has no guides file.
- `tools/fellow_characters/fibre_field_check.py`: both fields on a hairstyle's mesh.

## Milestone 449 — hair lit as its fibres reflect light (2026-12-17)

- Decision 0607: `BaseMaterial3D.hair` (off) and the spatial built-ins `HAIR`, `HAIR_TILT`: a light's reflection off
  hair as Marschner's three lobes — R off the fibres (a white band), TT through them (backlit hair glows), TRT off their
  far side (coloured) — pbrt-v3's far field averaged over the fibre's width, within 4 % of it; the fibres along the
  anisotropy's binormal, `ROUGHNESS` their longitudinal roughness, the albedo their colour. All three renderers, within
  a median 0.2-1.8 % of the model on lit cards.
- `hair_strand_contrast` (1): the painted strands' brightness against their surroundings carries the highlights.
- The showcase's hair cards use it (`FellowPerson.hair_fibres`, roughness 0.2): Rosa's white bob shows its strands,
  Aldo's black hair a sheen along them.
- New suite scene `hair_fibres` (base, mobile, compatibility).

## Milestone 448 — skin's scattering at its real size (2026-12-16)

- Decision 0606: `rendering/fellow/shading/sss_real_size` (off): Forward+'s subsurface scattering at its real size, its
  skin kernel in millimetres on the surface at each pixel's depth, times the material's strength (1 is skin). Stock
  blurred skin 3 to 5 times wider at the showcase's strength, and wider the farther away: a waxy look.
- On an albedo edge: red's spread 1.16 mm at 0.25 m and 1.80 mm at 0.8 m in stock; at real size 0.38 and 0.41 mm, the
  kernel's own.
- The showcase turns it on (skin at strength 1), and its ears' transmittance mask goes in the texture's alpha: Godot's
  skin transmittance reads only the alpha, so the whole face transmitted and its shadows glowed orange.
- New suite scene `sss_skin` (base) and group `sss_real_size`.

## Milestone 447 — mipmaps that keep alpha-tested coverage (2026-12-16)

- Decision 0605: `Image.preserve_alpha_coverage(alpha_cutoff)` and the texture importer's
  `mipmaps/preserve_alpha_coverage` (off): each mip level's alpha scaled so that an alpha cut draws as much of it as of
  the full-size texture. Averaged mipmaps thin out hair cards, eyebrows, grass and leaves at a distance.
- The showcase's eyebrow texture at its cut: 30 % of its coverage at 16 × 16 averaged, 99 % kept; strands on cards at
  12 m: 60 % averaged, 90 % kept.
- The showcase's eyebrows and eyelashes use it: at 3 m they no longer break into dashes.
- New suite scene `alpha_coverage`.

## Milestone 446 — skin's dual specular (2026-12-16)

- Decision 0604: `BaseMaterial3D.dual_specular` (off) and the spatial shader built-in `DUAL_SPECULAR` draw the specular
  reflection as two lobes, as Unreal Engine draws skin: 0.75 and 1.3 times the roughness, 85 % and 15 % by default.
  All three renderers.
- Checked against a CPU prediction on a lit sphere: the dual picture over the single one is right to a median 0.8 %
  (Forward+, Compatibility) and 1.3 % (Mobile).
- The showcase's skin uses it in place of the clearcoat oil of milestone 243, which Godot drew as a near mirror: the
  forehead's clipped hotspot becomes a broad sheen.
- New suite scene `dual_specular` (base, `mobile`, `compatibility`).

## Milestone 445 — Compatibility's reflection probes as Forward+'s (2026-12-16)

- Decision 0603: with `rendering/fellow/shading/compatibility_linear_probes`, Compatibility's reflection probes' levels
  are made and read as Forward+'s: one more level, each filtered for the roughness the scene reads it at with Forward+'s
  samples, and read at the square root of the roughness. Stock read a probe at the roughness itself: its reflections
  were far sharper than Forward+'s.
- `probe_room` 0.41 → 0.34 levels from Forward+ (pixels over 16 levels off 490 → 58); in `lights` the chrome sphere's
  worst pixel 241 → 104 levels off, the rough floor 0.3 levels too bright (the scene 0.10 → 0.15).
- 13 goldens of the Compatibility groups with the option re-blessed (`probe_room` and `lights`).

## Milestone 444 — Compatibility's sky radiance filtered as Forward+'s (2026-12-16)

- Decision 0602: with `rendering/fellow/shading/compatibility_sky_radiance`, Compatibility's sky radiance levels are
  filtered as Forward+ filters its layers: each for the roughness the scene reads it at, with Forward+'s samples.
  Stock filtered a 256 sky's levels for 0.69 times the roughness read there: glossy reflections of the sky were
  sharper, and brighter near the horizon.
- `glossy_horizon` 1.20 → 0.18 levels from Forward+; Compatibility's mean without the GI scenes 0.534 → 0.409, 36 of
  the 57 closer, `ripples` and `snow` up to 0.07 further.
- 70 goldens of the 24 Compatibility groups with the option re-blessed, 56 of them closer to Forward+.

## Milestone 443 — Compatibility's area light textures as Forward+'s (2026-12-16)

- Decision 0601: Compatibility's area light textures (`rendering/fellow/lights/compatibility_area_textures`) are blurred
  with the compute version's exact arithmetic: its edge clamp, which keeps a tap's parity, and its summing order. The
  smallest levels, which light a room from afar, came out a different colour: a room lit by a SubViewport's picture was
  greener than on Forward+.
- `screen_light` 2.02 → 0.04 levels from Forward+; Compatibility's mean without the GI scenes 0.569 → 0.534.
- The three `screen_light` goldens of the Compatibility groups re-blessed.

## Milestone 442 — Compatibility's decals in Forward+'s order (2026-12-16)

- Decision 0600: Compatibility's decals (`rendering/fellow/shading/compatibility_decals`) are applied farthest first,
  so the nearest is drawn on top, as on Forward+ and Mobile. Before, where two decals overlapped, the farther one was
  drawn on top.
- `decals` 0.73 → 0.36 levels from Forward+; Compatibility's mean without the GI scenes 0.575 → 0.569.
- The three `decals` goldens of the Compatibility groups re-blessed.

## Milestone 441 — Forward+'s glow on Mobile (2026-12-16)

- Decision 0599: `rendering/fellow/post/mobile_glow` (off, start-up). Mobile made its glow with a 4-tap chain blurred
  down and back up and a narrower halo. With the option it makes Forward+'s glow levels: each blurred from the one
  above by the compute glow's 9 × 9 gaussian, in one raster pass a level. Its tonemapper gathers them as Forward+'s
  does.
- `glow_levels` 0.61 → 0.00 levels from Forward+ and `background_color` 0.06 → 0.00, both pixel for pixel; `materials`
  0.33 → 0.25; Mobile's mean without the GI scenes 0.028 → 0.015.
- New suite group `mobile_glow`.

## Milestone 440 — Mobile's reflection probes as Forward+'s (2026-12-15)

- Decision 0598: `rendering/fellow/post/mobile_float_buffers` also puts Mobile's reflection probes in half floats and
  reads them at the scale they are drawn at. Mobile draws a probe's faces at the light's own scale but read the atlas
  times 2, as if it held half the light like its sky, so probes reflected twice as bright (clipped at 1.0 by the 10-bit
  atlas).
- `probe_room` 0.31 → 0.00 levels from Forward+, `lights` 0.08 → 0.00; Mobile's mean without the GI scenes 0.035 →
  0.028.
- `mobile_dfg/probe_room` and `mobile_dfg/lights` re-blessed.

## Milestone 439 — Mobile's decals and reflection probes from the clusters (2026-12-15)

- Decision 0597: `rendering/fellow/lights/mobile_clusters` also gives Mobile its decals and reflection probes from
  Forward+'s clusters, in Forward+'s order, in place of the 8 of each the cull pairs with an object. Where two decals
  overlap, Mobile drew a different one on top.
- `decals` 0.37 → 0.00 levels from Forward+; the other 60 base scenes unchanged; Mobile's mean without the GI scenes
  0.041 → 0.035.
- `decals`, `probe_room` and `interiors` added to the suite's `mobile_clusters` group.

## Milestone 438 — Forward+'s environment BRDF on Mobile (2026-12-15)

- Decision 0596: `rendering/fellow/shading/mobile_dfg` (off, start-up). Mobile scaled its reflections with Lazarov's
  analytic fit of the environment BRDF, too bright at grazing angles, and had no multiscatter compensation. With the
  option it integrates Forward+'s DFG table at start-up, reads it as Forward+ does, and applies Forward+'s energy
  compensation to the reflections and the lights' specular.
- `glossy_horizon` 2.97 → 0.00 levels from Forward+, `ripples` 2.00 → 0.00, `background_color` 1.09 → 0.06; 57 of the
  61 base scenes closer, 35 within 0.0005 levels; Mobile's mean without the GI scenes 0.48 → 0.04.
- New suite group `mobile_dfg`.

## Milestone 437 — area light textures on Mobile as on Forward+ (2026-12-15)

- Decision 0595: `rendering/fellow/post/mobile_gaussian_mips` (off, start-up). Mobile made the blurred mip levels of
  AreaLight3D's texture atlas (and of the screen texture) with a 13-tap raster downsample about a third as wide as
  Forward+'s compute blur, so an area light's picture lit a room too sharply and too saturated. With the option the
  raster pass uses the compute blur's kernel: 7 × 7 taps, its weights, its order and its edge clamp.
- `screen_light` 5.28 → 0.00 levels from Forward+: pixel for pixel Forward+'s picture.
- New suite group `mobile_gaussian_mips`.

## Milestone 436 — Mobile's light in half floats (2026-12-15)

- Decision 0594: `rendering/fellow/post/mobile_float_buffers` (off, start-up). Mobile drew its 3D scene into a 10-bit
  buffer holding the light times 0.5: light above 2.0 clipped (no glow from an emissive sun) and the darks banded. With
  the option its 3D buffers are half floats, as Forward+'s, while its render target and 2D stay as they are. The sky's
  radiance and half- and quarter-resolution textures are half floats too, read at their own scale.
- `glow_levels` 3.12 → 0.61 levels from Forward+, `shadowed_street` 2.35 → 0.05, `light_function` 2.16 → 0.03,
  `pos_cache` 2.18 → 0.02; 59 of the 61 base scenes closer; Mobile's mean without the GI scenes 1.16 → 0.58, as
  Compatibility's.
- New suite group `mobile_float_buffers`.

## Milestone 435 — every light in view on Mobile (2026-12-15)

- Decision 0593: `rendering/fellow/lights/mobile_clusters` (off, start-up). Mobile lit an object with at most 8 omni and
  8 spot lights, chosen by distance to its centre. With the option it builds Forward+'s light clusters each frame and
  lights each pixel with every light whose range reaches its cluster, as Forward+ does. Reflection probes' faces,
  several views and vertex lighting keep the objects' lists.
- `many_lights` 61.9 → 1.07 levels from Forward+, `many_lights_fog` 38.4 → 0.92; the other 59 base scenes unchanged;
  Mobile's mean without the GI scenes 2.88 → 1.16.
- New suite group `mobile_clusters`.

## Milestone 434 — the wind on Compatibility's grass blades (2026-12-15)

- Decision 0592: the terrain's grass blades on Compatibility bend in FellowWind3D's wind, and are pushed aside by
  FellowFoliagePusher3D and trampled, each tuft as one of the wind's plants. Compatibility's scene shader now applies
  the wind's bending to materials with `skip_vertex_transform` and `render_mode fellow_wind` too: their view-space
  vertex is taken back into the plant's space and displaced in view space. No option.
- New scene `blades_wind` (a 10 m/s wind) in `base`, `compatibility` and `compatibility_blades`: 1.51 levels from
  Forward+ with the blades still, 1.41 swaying (every Compatibility option); `blades` unchanged.

## Milestone 433 — the weather's noise from the ripple texture on Compatibility (2026-12-15)

- Decision 0591: `rendering/fellow/shading/compatibility_weather_noise` (off, start-up). Compatibility computed the
  weather's value noise and only lowered its contrast for the mip level, so far away the puddles' and snow patches'
  pattern stayed sharp where Forward+'s is blurred. With the option the noise is read from the ripple texture's alpha
  with its mip levels, as on Forward+, and the ripple pass is drawn once for weather without rain too.
- `snow_patches` 1.36 → 0.57 levels from Forward+; `snow`, `snow_tracks`, `ripples` slightly closer; none further; the
  mean without the GI scenes 0.575 → 0.560.
- New suite group `compatibility_weather_noise`.

## Milestone 432 — omni and spot normal bias per pixel on Compatibility (2026-12-15)

- Decision 0590: `rendering/fellow/shadows/compatibility_pixel_normal_bias` (off, start-up). Compatibility applied an
  omni or spot light's normal bias per vertex and interpolated the shadow coordinate. The offset grows with the distance
  to the light, so across a large triangle the shadows shifted. With the option the fragment stage computes the
  coordinate per pixel, as Forward+ does.
- `spot_shadows` 3.12 → 0.08 levels from Forward+ (with the normal bias at 0 the two renderers were already 0.08 apart),
  `soft_lights` 1.41 → 1.25; 7 base scenes closer, none further; the mean without the GI scenes 0.634 → 0.575.
- New suite group `compatibility_pixel_normal_bias`.

## Milestone 431 — FellowHair3D's strands on Compatibility (2026-12-15)

- Decision 0589: with Render Mode Strands, the Compatibility renderer, which has no strand rasterizer, draws the hair's
  ribbons with the strands' coverage instead of dithering them for TAA it does not have. Each ribbon is a few pixels
  wide; each pixel gets the strand's true width box-filtered as the rasterizer does, blended over the scene. The pixel
  size now uses the projection's y scale's absolute value, which is negative there. No option: the node's mode asks for
  it; its Compatibility warning is gone. The ribbons mode is unchanged.
- `hair_strands` 1.26 → 0.60 levels from Forward+ with every Compatibility option, 0.42 with linear blending (decision
  0588).
- `hair_strands` in the `compatibility` and `compatibility_linear_blending` groups.

## Milestone 430 — Compatibility's transparent pass blended in linear light (2026-12-15)

- Decision 0588: `rendering/fellow/shading/compatibility_linear_blending` (off, every frame). Compatibility blended each
  transparent draw's tone-mapped, sRGB-encoded colour into the encoded picture: a dark, thin draw darkened the
  background about 2.2 times as much as in light. With the option the picture before the pass is decoded and its tone
  mapping undone into a half-float target, the pass draws there in linear light, and the result is tone mapped and
  encoded back where the pass changed it. The inverse tone mappers are now shared with the HDR screen texture.
- `rain` 1.14 → 0.28 levels from Forward+ (its streaks), `blades` 1.37 → 1.02, `destruction` 0.40 → 0.34, `materials`
  1.23 → 1.18; 54 of 60 base scenes unchanged, none further.
- New suite group `compatibility_linear_blending`.

## Milestone 429 — the terrain's grass blades on Compatibility (2026-12-15)

- Decision 0587: a foliage kind's grass blades (`strand_range`) are drawn by the Compatibility renderer, which has no
  strand rasterizer. Each tuft is an instance of a mesh of ribbons about the blades decision 0422 makes, the same blades
  from the same hashes. Each pixel gets the rasterizer's coverage and is blended over the scene, lit with the strands'
  model. The meshes are hidden within the range by their instance ranges. No option: the kind's range asks for them.
  Not drawn there: the wind's sway, the pushers and the trampling.
- `blades` 3.48 → 1.37 levels from Forward+ with every Compatibility option. What is left is Compatibility's blending
  of transparent draws after the tone mapping, which darkens the ground under the blades about twice as much.
- New suite group `compatibility_blades`; `blades` in the `compatibility` group; `compatibility_multiscatter`'s golden
  draws the blades.

## Milestone 428 — FellowWeathering3D on Compatibility (2026-12-14)

- Decision 0586: the Compatibility renderer weathers as Forward+ and Mobile do. FellowWeathering3D hands it its state;
  the renderer keeps an array of depth layers that the node's heightfields are drawn into (a GLES3 heightfield can now
  be targeted at a layer of another texture); the scene shader compiles the shared weathering code as a specialization
  and applies it before the wetting, for the instances in the cull mask. No option: the node weathers where it is.
- `weathering` 2.34 → 0.74 levels from Forward+ with every Compatibility option; stock Compatibility weathers too; the
  other scenes unchanged. The node's Compatibility warning is gone.
- New suite group `compatibility_weathering`; `weathering` in the `compatibility` group.

## Milestone 427 — a sky's debanding noise in linear light on Compatibility (2026-12-14)

- Decision 0585: `rendering/fellow/shading/compatibility_sky_debanding` (off, start-up). Forward+ adds a sky's debanding
  noise (ProceduralSkyMaterial's and PhysicalSkyMaterial's `use_debanding`, on by default) before its tone mapper,
  where a dark sky amplifies it to several levels. Compatibility added the same noise after its encoding, at a level.
  With the option it is added in linear light before the exposure, the same noise at the same pixels.
- 36 of the 59 base scenes closer to Forward+, none further: `sky_gradient` 1.10 → 0.21 levels, `face` 1.28 → 0.45,
  `hair` 1.18 → 0.66, `interiors` 0.91 → 0.43; average without the GI scenes 0.84 → 0.74.
- New suite group `compatibility_sky_debanding`.

## Milestone 426 — Forward+'s glow on Compatibility (2026-12-14)

- Decision 0584: `rendering/fellow/post/compatibility_glow` (off, start-up). Compatibility blurred its sRGB-encoded
  picture once and screened the result in, whatever the environment's levels and blend mode. With the option it makes
  Forward+'s glow: a half-size chain of levels, each a 9-tap Gaussian of the one above, the first from the scene in
  linear light with its threshold, bloom and luminance cap. The levels the environment weighs are summed (bicubic or
  bilinear) and blended with its blend mode in linear light, with its glow map.
- `materials` 1.52 → 1.22 levels from Forward+ (2 369 → 834 pixels over 16), `background_color` 0.48 → 0.41; new scene
  `glow_levels` (soft light, levels 1, 2, 4 and 6, bloom, a glow map) 2.08 → 0.81.
- A build fix: the effect shaders' generated headers now depend on the parent folder's includes (`tonemap_inc.glsl`).
  Milestone 425's builds had kept the approximate curves in the post-processing and the light resolve. Decision 0583 is
  corrected: `shadowed_street` reaches 0.18 (0.77 measured), `materials` goes further (1.25 → 1.52), and four of its
  goldens are blessed again.
- New suite group `compatibility_glow`; `glow_levels` in the base group.

## Milestone 425 — the exact sRGB curves on Compatibility (2026-12-14)

- Decision 0583: `rendering/fellow/shading/compatibility_exact_srgb` (off, start-up). Compatibility's shaders converted
  between linear light and sRGB with fast approximations: the encoding turned colours darker than about 3 levels of 255
  black, the decoding gave 0.01 a quarter of its light. With the option they use the exact curves, as Forward+, Mobile
  and the GPU's sRGB formats do. That covers the scene, sky, post, copy and radiance filtering shaders, FellowEngine's
  passes, user shaders (`FELLOW_COMPATIBILITY_EXACT_SRGB`), FellowWater3D's and StandardMaterial3D's refraction, and
  VisualShader's sRGB nodes.
- `light_function` 1.58 → 0.59 levels from Forward+, `shadowed_street` 1.06 → 0.77, `ies_fog` 0.88 → 0.65; 10 base
  scenes closer, none further; average 2.47 → 2.43. The near-black backgrounds milestone 424 took further are back
  within 0.07 of where they were, or closer.
- New suite groups `compatibility_exact_srgb` and `compatibility_exact_srgb_hdr_screen`.

## Milestone 424 — a background colour as on the other renderers, on Compatibility (2026-12-14)

- Decision 0582: `rendering/fellow/shading/compatibility_background_color` (off, start-up). Compatibility cleared the
  screen with a background colour as it is: not exposed or tone mapped, taken as linear light under glow (a dark blue
  sky turned white), and reflected grey by linear reflection probes. With the option the colour goes through the sky
  pass as on Forward+ and Mobile: linearized, exposed and tone mapped with the scene, or kept linear for the
  post-processing and the probes, drawn over the environment's sky, its energy applied once without fog.
- `lightning` 2.45 → 0.20 levels from Forward+, `lights` 1.84 → 0.11, `meadow` 1.39 → 0.15, `sun_function` 0.75 →
  0.11; new scene `background_color` (glow, ACES, energy 1.5) 53 → 0.49. Four near-black backgrounds go further by up to
  0.46: the shaders' approximate sRGB encoding turns them black. Average 2.55 → 2.47.
- New suite group `compatibility_background_color`; `background_color` in the base group.

## Milestone 423 — Forward+'s shadow filter and biases on Compatibility (2026-12-14)

- Decision 0581: `rendering/fellow/shadows/compatibility_shadow_filter` (off, start-up). Compatibility filtered shadows
  with 1, 5 or 13 taps in a fixed cross, left omni lights' unfiltered, and biased a directional light's map so little
  far out that grass shadowed itself. With the option, shadows are filtered as on Forward+ and Mobile: a rotated Vogel
  disk of the soft shadow quality's sample count, as wide as its radius times the light's blur. Forward+'s biases come
  with it: a directional light's depth bias is added where its map is read and widened with the filter, and its normal
  bias loses its part along the light.
- `meadow` 4.15 → 1.39 levels from Forward+, `spot_shadows` 4.64 → 3.13, `hair` 2.33 → 1.19, `geometry` 1.84 → 0.77;
  of the 58 base scenes 28 closer, 2 further (`materials` by 0.10); average 2.72 → 2.55.
- Directional lights' angular distance (PCSS) tried and set aside: a sun-lit ground shadowed itself (2.28 → 4.92).
- New suite group `compatibility_shadow_filter`.

## Milestone 422 — soft shadows from a light's size on Compatibility (2026-12-14)

- Decision 0580: `rendering/fellow/shadows/compatibility_soft_shadows` (off, start-up). Compatibility ignored a light's
  size. Its omni and spot lights with a size (and a shadow blur) now cast soft shadows as on Forward+ and Mobile: a
  blocker search in the light's map, read as depths through a sampler object, a filter as wide as the penumbra found
  (PCSS) with the positional soft shadow quality's sample count, and Forward+'s receiver plane.
- `soft_lights` 2.17 → 1.41 levels from Forward+ (3 870 → 1 047 pixels over 16); lights without a size unchanged.
- New suite group `compatibility_soft_shadows`.

## Milestone 421 — Compatibility's scene materials in linear light (2026-12-14)

- Decision 0579: `rendering/fellow/shading/compatibility_linear_materials` (off, start-up). Compatibility ran a material's
  code on sRGB values and decoded `ALBEDO` and `EMISSION` after it. With the option, colour uniforms are linearized when
  uploaded, `source_color` textures decoded where sampled (StandardMaterial3D's triplanar function included), and the
  outputs taken as linear, as on Forward+ and Mobile. The shader preprocessor defines
  `FELLOW_COMPATIBILITY_LINEAR_MATERIALS` and `FELLOW_COMPATIBILITY_HDR_SCREEN` there, and FellowEngine's own shaders'
  conversions step aside; with milestone 420's option the screen texture holds linear light.
- `hair` 3.5 → 2.3 levels from Forward+, `hair_strands` 3.9 → 2.8, the terrains by 0.3, `interiors` 1.2 → 0.9; of the 58
  base scenes 19 closer, 22 further (`materials` 0.98 → 1.26, `rain` 1.13 → 1.26, the rest by 0.08 at most); average
  2.78 → 2.73.
- New suite group `compatibility_linear_materials`.

## Milestone 420 — Compatibility's screen texture before tone mapping (2026-12-13)

- Decision 0578: `rendering/fellow/shading/compatibility_hdr_screen` (off, start-up). Compatibility's screen texture
  held the picture as shown, tone-mapped in the draws; what a material took from it went through the tone mapping a
  second time. A full-screen pass now gives materials a half-float copy with the tone mapping undone (each of Godot's
  five tone mappers inverted), the exposure divided out and the sRGB encoding Compatibility takes colours in.
  StandardMaterial3D's refraction does its arithmetic in linear light with it.
- `water` 5.9 → 0.44 levels from Forward+ (6.8 before milestone 419), `refraction` (new) 1.4 → 0.26; an unshaded quad
  showing the screen vanishes into the picture with every tone mapper (7.7 levels with filmic, 9.0 with ACES before).
- New suite group `compatibility_hdr_screen`; `refraction` in `base`.

## Milestone 419 — Compatibility's environment BRDF: Forward+'s table (2026-12-13)

- Decision 0577, inside `rendering/fellow/shading/compatibility_multiscatter`. Decision 0564's table integrated
  height-correlated Smith visibility in 16 steps linear in NdotV; Forward+'s (`integrate_dfg.glsl`) integrates the
  separable Smith-Schlick term. A rough dielectric seen at a grazing angle came out up to 30 levels brighter on
  Compatibility. The table now holds Forward+'s lookup, its steps crowded towards grazing angles and smooth surfaces
  (by the square roots of roughness and NdotV): off by 0.0006 on average against 0.013.
- `glossy_horizon` (new: a black floor of roughness 0.25 to the horizon) 4.9 → 1.2 levels from Forward+; `water` 6.8 →
  5.9 (without its screen-space reflections 3.8 → 1.0); of the 53 base scenes 27 closer, 9 further by 0.12 at most.
- 48 Compatibility goldens with the option re-blessed; `glossy_horizon` in `base`, `compatibility_multiscatter` and
  `compatibility_linear_sky`.

## Milestone 418 — the rainbow on Compatibility, and over surfaces everywhere (2026-12-13)

- Decision 0575: FellowRain3D's rainbow on the Compatibility renderer. The opaque draws' base pass and the sky add the
  bows, as its fog is added, from the other renderers' table (moved to `servers/rendering/fellow_rainbow_table.cpp`),
  light and formula. With the stable bits the draws keep the bow's code once a rain node can show one, without light
  while there is no bow (the same pixels). The `rain` scene with every Compatibility option goes from 5.1 to 1.17
  levels from Forward+, the rest the drops.
- Decision 0576: Forward+ and Mobile read a surface's distance from the depth buffer's 0-1 where their matrix takes
  -1-1: every surface came out within 0.1 m of the camera and no bow showed over any. Corrected: half the bow at 150 m,
  as decision 0134 describes. `rain`'s goldens re-blessed (Forward+ 0.24 levels, the faint bows over the ground).
- `rain` in the suite's `compatibility_linear_sky` group (every option).

## Milestone 417 — Compatibility's sky shaders in linear light (2026-12-13)

- Decision 0574: `rendering/fellow/shading/compatibility_linear_sky` (off, start-up). Compatibility ran a sky shader's
  code on sRGB values (its colours uploaded as they are, its textures sampled as stored) and linearized the result, so
  ProceduralSkyMaterial's gradients were darker under the horizon and a panorama's energy washed it out. With the option
  a sky material's colours are linearized when uploaded, its `source_color` textures decoded where sampled (each
  sampling call wrapped when the shader is compiled), and `COLOR` taken as linear, as on Forward+ and Mobile.
- The sky alone goes from 3.9 to 1.0 levels from Forward+, a panorama sky from 27.0 to 0.8. Through the radiance
  cubemap, of the 50 base scenes 33 move closer to Forward+ and none further: 34 within 2 levels (14), 3.38 on average
  (4.71) with every Compatibility option on.
- New suite group `compatibility_linear_sky`; `sky_gradient` and `sky_panorama` in `base` and `compatibility_all`.

## Milestone 416 — Compatibility's volumetric fog lit by the light grid (2026-12-13)

- Decision 0573, part of the fog option with `rendering/fellow/lights/compatibility_light_grid`. The fog's density pass
  reads the grid as the scene shader does (each froxel's screen tile and depth bin), so every light in view lights the
  fog, not only the light blocks' 32 of each kind; shadowed lights keep their passes.
- The suite's new `many_lights_fog` (160 lights in fog): 756 pixels more than 16 levels from Forward+'s with the fog
  read from the blocks, none from the grid (0.59 → 0.44 levels mean).

## Milestone 415 — Compatibility's spot shadow bias as Forward+'s (2026-12-13)

- Decision 0572: `rendering/fellow/shadows/compatibility_spot_bias` (off, start-up). Compatibility applies a spot
  light's `shadow_bias` as Forward+ and Mobile do: added to the receiver's depth where the map is read, the map drawn
  without a bias. Stock pushes the casters away while drawing the map by an offset that shrinks with distance, so a
  surface lit head-on ten metres from the light shadowed itself in bands (milestone 414's finding in the Lights Lab).
- The suite's new `shadowed_street` goes from 1.32 to 0.81 levels from Forward+ (pixels more than 16 levels off: 578 →
  4), `spot_shadows` from 5.02 to 4.64 (the rings on its ball gone).
- New suite group `compatibility_spot_bias`; `shadowed_street` in `base` and `compatibility_all`.

## Milestone 414 — the light grid on Compatibility: every light in view (2026-12-13)

- Decision 0571: `rendering/fellow/lights/compatibility_light_grid` (off, start-up). Stock Compatibility draws at most
  32 omni and 32 spot lights a frame (the first its cull finds) and 8 of each on an object (the nearest its centre), so
  a street of a hundred lamps is nearly black there. With the option it draws them all, as Forward+ does:
  - the lights without a shadow this frame (up to 1,024) are read per pixel from two textures, their data and a grid of
    the screen's tiles with depth bins;
  - the light blocks hold the nearest 32 of each kind;
  - a light with a shadow lights every object its range reaches.
- The suite's new `many_lights` (160 lights along a street) goes from 62.9 to 0.18 levels from Forward+. The suite's
  scenes with few lights are unchanged, but `lights`, whose reflection probe now draws shadowed lights without the
  camera's shadow index (1.86 → 1.79).
- On the RTX: FellowBench's Lights Lab (240 lights) 2.1-2.5 levels from Forward+ at 720p (34-99 without the grid),
  2.74 ms of GPU time at 1080p against Forward+'s 2.32; a scene with a few lights 0.07 ms.
- New suite groups `compatibility_grid` and `compatibility_grid_units`; `many_lights` in `base` and `compatibility_all`.

## Milestone 413 — omni and spot lights in Compatibility's volumetric fog (2026-12-13)

- Decision 0570, part of `rendering/fellow/post/volumetric_fog/compatibility`. Milestone 411's fog on Compatibility is
  now lit by the omni and spot lights too, as on Forward+: each light's fog energy, range, cone, projector (an IES
  profile or a light function) and shadow.
  - The density pass reads the lights from the scene's own light blocks.
  - A light with a shadow this frame (the first sixteen) is added in a pass of its own over the fog's atlas, with its
    shadow's texture: Compatibility binds positional shadows one at a time.
- `ies_fog` (two IES spot lights in fog) goes from 7.6 to 0.87 levels from Forward+ (the RTX: 7.7 to 0.94).
- Cost on the RTX at 1080p: 0.26 ms in FellowBench's `lights` (240 lights), nothing in a scene without positional
  lights.
- Area lights are not in the fog yet.

## Milestone 412 — Compatibility on the RTX; its specializations as 64-bit constants (2026-12-13)

- The Compatibility options of milestones 391-411 checked on a real GPU for the first time: the laptop's RTX 5070 Ti,
  NVIDIA's OpenGL 3.3, a Windows build.
- Decision 0569 fixes what that found. The generated GLES3 shader headers wrote specializations as an unscoped enum,
  which MSVC makes 32-bit:
  - on Windows, the scene shader's specializations from bit 32 on were 0: area textures, light functions, decals,
    linear output, the volumetric fog;
  - bit 31, the projectors, set every higher bit.

  They are now `static constexpr uint64_t` constants. Fifteen suite pictures were 3.8-59.6 levels from the cloud's on
  the RTX; all 79 Compatibility pictures are now within 1.81. GCC's builds were right before and are unchanged.
- Cost on the RTX at 1080p: the twelve options add 0.63 ms to `blend` (fog included) and 0.32 ms to `pbr`. Compatibility
  with all of them still takes 16-36 % less GPU time than Forward+.
- Found: a scene with hundreds of lights (FellowBench's `lights`) is nearly black on Compatibility. Stock draws at most
  32 omni and 32 spot lights a frame, the first the cull finds, and 8 of each per object.

## Milestone 411 — the volumetric fog on Compatibility (2026-12-12)

- Decision 0568: `rendering/fellow/post/volumetric_fog/compatibility` (off, start-up). The environment's volumetric fog
  on the Compatibility renderer, which stock draws on Forward+ only. Forward+'s froxel volume, made with fragment
  passes into an atlas of its slices:
  - one pass lights the froxels (the directional lights with their shadows, the sun's light function, the ambient light
    and the sky, the fog's emission; two of Forward+'s Halton offsets each);
  - two blur them;
  - log2(depth) integrate them along depth as an inclusive scan.

  The scene shader and the sky read it as Forward+ reads its 3D texture, over a coloured background too.
- Measurements, with every other Compatibility option: `sun_shafts` 25.667 → 0.364 levels mean from Forward+,
  `materials` 14.631 → 1.709. Omni and spot lights are not in the fog yet (`ies_fog` 8.688 → 7.621).
- A light function's mip levels on Compatibility are now the texture's own (averaged as stored, as the other renderers
  read them), not `glGenerateMipmap`'s, which made the shafts brighter.
- New suite group `compatibility_fog`; `compatibility_all` with the option.

## Milestone 410 — the icon with the studio's logo (2026-12-12)

- Decision 0567 (replaces 0566's lamb). FellowGodot's icon is now Godot's with FellowSheep's logo, unchanged, in a
  white outline at its lower right. The logo is a sheep's head in a diamond, the owner's PNG embedded in
  `misc/logo/icon.svg`.
- The window icon, the Windows executables' icons and the macOS editor bundle's icon were all made again from it.
- `misc/logo/LICENSE.txt` says the logo is its owner's, outside the CC BY of Godot's logo.

## Milestone 409 — FellowGodot's icon (2026-12-12)

- Decision 0566: the editor and the executables have FellowGodot's own icon. It is Godot's logo (CC BY 4.0) with a lamb
  in front of its lower right, drawn in VectorCraft: `misc/logo/icon.svg` and the window icon, the Windows icons (the
  console one with its terminal badge moved left) and the macOS editor bundle's icon made from it. The logo's license
  file says what changed.

## Milestone 408 — reflection probes' ambient light on Compatibility (2026-12-12)

- Decision 0565: `rendering/fellow/shading/compatibility_probe_ambient` (off, start-up). Stock's Compatibility renderer
  mixed an exterior reflection probe's ambient light with the scene's ambient light before computing it, black there:
  near the box's faces (its blend distance), where a room's walls and floor are, the ambient light went to black. With
  the option each probe counts with its share of its blend and the environment's ambient light fills the rest, as on
  Forward+. With every other Compatibility option: `probe_room` 6.954 → 1.924 levels mean; `lights` pixels over 16
  levels 5 725 → 802. New suite group `compatibility_probe_ambient`; `compatibility_all` with the option.

## Milestone 407 — rough metals on Compatibility (2026-12-12)

- Decision 0564: `rendering/fellow/shading/compatibility_multiscatter` (off, start-up). The Compatibility renderer
  weighed image-based specular light with Lazarov's fit and no multiscattering compensation, so a rough metal reflected
  about half its light. With the option it uses the other renderers' environment BRDF (a 16 × 16 table of their DFG
  integral, computed offline) and their compensation 1 + f0 (1 / y - 1), on the reflections and every light's specular
  term. With the other options: a rough white metal ball (92, 101, 121) → (136, 148, 173), against Forward+'s (138,
  149, 174); `ripples` 3.383 → 1.516 levels mean, `shadows` 2.046 → 1.392; the 51 base scenes 5.841 → 5.665, 11
  within 2 levels (8). New suite group `compatibility_multiscatter`; `compatibility_all` with the option.

## Milestone 406 — reflection probes in linear light on Compatibility (2026-12-12)

- Decision 0563: `rendering/fellow/shading/compatibility_linear_probes` (off, start-up). Stock's Compatibility renderer
  renders a reflection probe's faces as the screen (tone mapped, encoded, each further light added after it is encoded)
  and tone maps them again where they are read. With the option the probes' cubemaps are half float, a probe's pass
  writes its light as it is (the scene shader's and sky shader's `FELLOW_LINEAR_OUTPUT`), and the filter and the scene
  read them as they are. Against Forward+ with the other options: `lights` 4.646 → 2.061 levels mean. New base scene
  `probe_room` (a probe in an open room under the sky): 7.168 → 7.194, its probe's ambient light still too dark on
  Compatibility, on stock's path too (the next question). New suite group `compatibility_linear_probes`;
  `compatibility_all` with the option.

## Milestone 405 — the sky's reflections in linear light on Compatibility (2026-12-11)

- Decision 0562: `rendering/fellow/shading/compatibility_sky_radiance` (off, start-up). Stock's Compatibility renderer
  renders the sky's radiance cubemap tone mapped and encoded to sRGB, and the scene tone maps the reflections and the
  sky's ambient light a second time: glossy and sky-lit surfaces outdoors were too bright with filmic, ACES or AgX. With
  the option the cubemaps are half float, the radiance pass leaves the sky linear, the filter sums it as it is and the
  scene reads it as it is. Against Forward+ with every other Compatibility option on: a glossy plane under the sky
  14.412 → 4.271 levels mean, `ripples` 13.385 → 3.383, `water` 11.770 → 6.900; the 50 base scenes 8.380 → 5.866 on
  average, 41 within 8 levels (36), 31 within 4 (10). New suite group `compatibility_sky_radiance`; `compatibility_all`
  with the option.

## Milestone 404 — the water's waves on Compatibility (2026-12-11)

- Decision 0561: FellowWater3D draws its FFT waves on the Compatibility renderer, where its surface was flat. The node's
  compute kernels run there as fragment passes, when its parameters change: the spectrum evolved, the inverse FFT's
  2 log2(N) Stockham stages, the displacement, slopes and foam, the caustics, the mip levels. They write into ordinary
  texture arrays that the material samples. The water's shading works in linear light there: the screen's colours are
  linearized, and `ALBEDO` and `EMISSION` are encoded as that renderer takes them. Before, the sea was grey and every
  reflected sky a dark speckle. `water` against Forward+ with every Compatibility option on: 16.722 (flat) → 11.770
  levels mean, 1.643 with linear tone mapping on both. Needs float colour targets. `water` added to the
  `compatibility` and `compatibility_all` suite groups.

## Milestone 403 — decals on Compatibility (2026-12-11)

- Decision 0560: `rendering/fellow/shading/compatibility_decals` (off, start-up). The Compatibility renderer draws
  decals, which stock does not have there. They are kept and paired with the meshes they touch. Their textures go into
  two arrays: albedo and emission decoded, normal and ORM as stored. Each view's 32 nearest decals go into
  FellowEngine's block, and each mesh's 8 are applied as the Mobile renderer applies them. New suite scene `decals`
  (albedo, normal, ORM, emission, fades, a sorting offset, a cull mask): Compatibility against Forward+ 3.680 → 0.728
  levels mean; `lights` 8.397 → 7.392. New groups `compatibility_decals` and `compatibility_decals_units`;
  `compatibility_all` with the option.

## Milestone 402 — every light in linear light on Compatibility (2026-12-11)

- Decision 0559: `rendering/fellow/lights/compatibility_linear_sum_all` (off, with `lights/compatibility_linear_sum`).
  The Compatibility renderer's opaque pass sums every light in linear light. Stock adds each further shadowed light's
  pass after encoding it to sRGB. The pass now also renders into a half-float attachment: the base pass's light before
  tone mapping, each further light added by the blending. A full-screen pass then tone maps and encodes the sum once
  where further lights added theirs. Against Forward+: `ies_lights` 18.885 → 0.343 levels mean, `soft_lights` 38.463 →
  1.588, `pos_cache` 7.910 → 0.707, `lights` 8.397 → 5.290. With every Compatibility option on, 35 of the 49 base scenes
  are within 8 levels of Forward+ (29 before) and 7 within 2. New suite group `compatibility_all`.

## Milestone 401 — the sun's light function on Compatibility (2026-12-10)

- Decision 0558: `rendering/fellow/lights/compatibility_light_function` (off). The Compatibility renderer draws a
  directional light's FellowLightFunction3D (decision 0473), as Forward+ and Mobile do. Its texture goes into an sRGB
  array, read as the other renderers read it: decoded where its format has an sRGB view, as stored where it has none (a
  NoiseTexture2D's L8). The plane's axes go into FellowEngine's block. `sun_function` against Forward+, with decisions
  0552 and 0555: 24.241 → 0.815 levels mean. The first versions decoded every format: 18.5. New suite groups
  `compatibility_light_function` and `compatibility_light_function_units`.

## Milestone 400 — area lights' textures on Compatibility (2026-12-10)

- Decision 0557: `rendering/fellow/lights/compatibility_area_textures` (off). The Compatibility renderer draws
  AreaLight3D's textures, which stock does not draw there (its `light_area_set_texture()` was not implemented). They go
  into a texture array with up to 8 mip levels made as the other renderers make their area light atlas's: their Gaussian
  on the stored values, each level decoded. The textures are copied again when they change and, for proxies, for each
  view. The shader works out the texture's colour as theirs does, where a draw leaves a texture unit. `screen_light`
  against Forward+, with decisions 0552 and 0555: 57.851 → 2.266 levels mean (79 296 → 1 658 pixels more than 16 off).
  New suite groups `compatibility_area_textures` and `compatibility_area_textures_units`.

## Milestone 399 — light projectors on Compatibility (2026-12-10)

- Decision 0556: `rendering/fellow/lights/compatibility_projectors` (off). The Compatibility renderer draws omni and
  spot lights' projectors (IES profiles' FellowIESTextures, light functions' ViewportTextures and AnimatedTextures, any
  texture), which stock does not draw there. They are copied into a texture array, again when they change and for each
  view for proxies, and read in the light functions of the scene shader, where a draw leaves a texture unit. Against
  Forward+ with decisions 0552 and 0555: `ies_lights` 83.076 → 18.885 levels mean (each light alone within 1.2 levels;
  the rest is the second shadowed light's sRGB blend), `light_function` 28.941 → 1.412, `ies_fog` 34.281 → 8.654,
  `ies_gi` 64.097 → 18.927. New suite groups `compatibility_projectors` and `compatibility_projectors_units`.

## Milestone 398 — Compatibility's default material (2026-12-10)

- Decision 0555: `rendering/fellow/shading/compatibility_default_material` (off, start-up). Stock's default material (a
  mesh without one) writes ALBEDO = 0.6 on every renderer, which Compatibility takes as sRGB: 0.32 in linear light
  there, 0.6 elsewhere. With the option it writes 0.6 in linear light. With decision 0552's option too, against
  Forward+: `lightning` 32.299 → 3.213 levels mean, `shadows` 23.634 → 6.316, `geometry` 23.369 → 7.340, `fire` 19.916 →
  6.853; 38 of 49 scenes unchanged; 29 within 8 levels (24 before); `soft_lights` and `weather_gi` further (what
  Compatibility lacks there shows more).

## Milestone 397 — the interiors' colours on Compatibility (2026-12-10)

- Decision 0554: FellowInteriorMaterial3D's rooms on the Compatibility renderer. A shared snippet
  (`FELLOW_COMPATIBILITY_COLOR_GLSL`: `FELLOW_COLOR_IN()`, `FELLOW_COLOR_OUT()`) decodes a shader's `source_color`
  colours and encodes its linear results there, where that renderer passes colours undecoded and takes ALBEDO and
  EMISSION as sRGB; identities elsewhere. The interior shader, a RenderingServer shader, now goes through the shader
  preprocessor first. `interiors` against Forward+: 31.026 → 24.830 levels mean, with decision 0552's option 13.095 →
  4.520. Forward+ unchanged.

## Milestone 396 — the terrain's albedo on Compatibility (2026-12-10)

- Decision 0553: FellowTerrain3D's albedo on the Compatibility renderer, which takes a material's ALBEDO as sRGB and
  reads `source_color` textures undecoded: the terrain's shader decodes its layers' texels and encodes its linear sum
  there (`#if CURRENT_RENDERER == RENDERER_COMPATIBILITY`; identities on Forward+ and Mobile). A terrain beside a plane
  of the same colour (`terrain_albedo`, new): the terrain 66.2, 59.7, 61.7 → 88.3, 79.8, 77.6 on Compatibility against
  Forward+'s 88.7, 80.1, 78.5. With decision 0552's option the suite's terrain scenes come within about 5 levels of
  Forward+ (`terrain` 16.214 → 5.058, `impostors` 27.179 → 5.527); without it they are as bright as the scene's other
  materials, all too bright by stock's sRGB sum.

## Milestone 395 — Compatibility's first light summed in linear light (2026-12-10)

- Decision 0552: `rendering/fellow/lights/compatibility_linear_sum` (off, start-up). Stock's Compatibility scene shader
  tone maps and encodes a draw's base pass (ambient, sky, unshadowed lights) and its first additive light (its first
  shadowed light, the sun with shadows) to sRGB separately and adds the two, which draws a sunlit scene with shadows and
  a sky too bright. With the option the two are summed in linear light and tone mapped once, as Forward+ does. Against
  Forward+'s goldens: `snow_tracks` 39.586 → 0.155 levels mean, `meadow` 15.470 → 4.570, `snow_patches` 31.939 → 10.428,
  `rain` 41.021 → 15.615, `materials` 48.839 → 21.134; `terrain` 16.214 → 25.549, its material's own darkness on
  Compatibility no longer hidden. New suite group `compatibility_linear`; off, the frame is stock's.

## Milestone 394 — the snow's tracks on Compatibility (2026-12-10)

- Decision 0551: the snow's tracks on the Compatibility renderer — FellowRain3D's kernel as a full-screen pass over its
  world-anchored, wrapping R16F texture, ping-ponged, the stamps in batches of 64, the trackers' contact through the
  heightfield; its work (window, refill, stamps) handed through `FellowCompatibilityWind`; read by wet materials on
  decision 0547's units. The tracks' warnings on Compatibility are gone. New suite scene `snow_tracks` (a tracker walked
  through deep snow, a stamped groove): 3 579 of Forward+'s 3 606 changed pixels changed on Compatibility too, the two
  effects correlated at 0.998.

## Milestone 393 — the rain's ripples on Compatibility (2026-12-10)

- Decision 0550: the rain's ripples on the Compatibility renderer — FellowRain3D's kernel as a full-screen pass into a
  256 x 256 half-float texture that tiles (mip levels by `glGenerateMipmap`), each cell's drop worked out on the CPU by
  the kernel's expressions; once a step of the rain's clock while it rains and once as it stops; read by wet materials
  on decision 0547's units. Needs float colour targets (`EXT_color_buffer_float` on OpenGL ES). New suite scene
  `ripples` (a puddle close up): the rings in Forward+'s places, 1 598 of Forward+'s 1 738 changed pixels changed on
  Compatibility too, the two effects correlated at 0.894.

## Milestone 392 — the terrain on a 16-unit device (2026-12-10)

- Decision 0549: on the Compatibility renderer FellowTerrain3D's material declares and reads only the layer textures the
  terrain has (4 maps and one sampler a texture, where every layer's two made 22), one shared shader per set; a
  configuration warning above 12. With a web browser's or a phone's 16 texture units the `terrain` scene drew a flat
  grey ground, 10.997 levels mean from its picture with the driver's units; now 0.000 (`impostors` 13.048 → 0.000). The
  pictures with the driver's units are unchanged; Forward+ and Mobile keep one shader.

## Milestone 391 — the weather on surfaces on Compatibility (2026-12-10)

- Decision 0548: the Compatibility renderer wets, frosts and snows on its opaque lit materials under a `FellowRain3D`,
  with the RenderingDevice renderers' code (`fellow_weather_surface_inc.glsl`, its reads now macros): wet and darker
  surfaces, puddles mirroring the sky, ice, hoarfrost, slush, snow in patches, dry under shelter (the heightfield, read
  through a nearest sampler object on decision 0547's units) and slanted with the wind. The puddles' noise is computed
  in the shader (the ripple kernel's value noise, its mip levels as falling contrast), so no sampler is added for it. No
  ripples, tracks or weathering (compute kernels).
- Against Forward+ (llvmpipe and lavapipe), each renderer's weather effect (with the rain node, less with the fluids
  off): `rain` 25.741 → 8.971 levels mean apart, `snow_patches` 80.843 → 9.690. New suite scene `snow_patches` (base,
  `compatibility`, `compatibility_units`); `rain` joins both Compatibility groups. Forward+ and Mobile exact.

## Milestone 390 — FellowEngine's samplers above a stage's texture units (2026-12-10)

- Decision 0547: on the Compatibility renderer, FellowEngine's samplers take the top of the texture units both stages
  share (`GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS`, at least 32), above either stage's own limit. The wind's two were
  stock's `-12` and `-13`, a 16-unit device's units 4 and 3: a material's fourth and fifth textures. With a normal map
  and AO a plant's material reached them, and the wind read the gust field from its AO texture. Five-texture plants in
  the wind with 16 units against the driver's units (llvmpipe): 3.806 → 0.000 levels mean, 6 525 → 0 pixels more than 16
  off.
- `rendering/fellow/debug/gl_texture_units` (0, start-up): the Compatibility renderer limited to a web browser's or a
  phone's texture units (16 a stage, 32 in all), to check on a desktop what such a device draws. New suite scene
  `wind_textured` and group `compatibility_units`, whose pictures must equal `compatibility`'s.
- Found: FellowTerrain3D's material (22 samplers without its virtual texture) is more than a 16-unit device has.

## Milestone 389 — positional lights in Mobile's volumetric fog (2026-12-10)

- Decision 0546: with `post/volumetric_fog/mobile`, the omni, spot and area lights light the fog too. Mobile has no
  light clusters; the one cluster every froxel reads now holds the frame's lights whose sphere reaches the fog's
  stretch of the view, written each frame, and the fog shader walks it as a cluster. `ies_fog` on Mobile against
  Forward+ (lavapipe): 7.607 → 0.807 levels mean, 19 175 → 0 pixels more than 16 levels off. Forward+ exact.

## Milestone 388 — volumetric fog on Mobile (2026-12-10)

- Decision 0545: `rendering/fellow/post/volumetric_fog/mobile` (off, read at start-up) — the environment's volumetric
  fog on the Mobile renderer, which stock leaves to Forward+. Forward+'s froxel update runs without light clusters or GI
  (every froxel reads one empty cluster): the directional lights with their shadows and a sun's light function, the
  sky and the FogVolumes light it, positional lights do not yet. Mobile's scene shader reads the volume and blends it as
  Forward+ does; stock's sky draws it over the sky and a coloured background. Against Forward+ (lavapipe):
  `sun_shafts` 25.195 → 1.116 levels mean, 81 737 → 0 pixels more than 16 off; `materials` 13.149 → 0.863; `ies_fog`
  9.025 → 7.607. New suite group `mobile_fog`; Forward+ and Mobile without the option exact.

## Milestone 387 — the kit's weather and fire as play (2026-12-10)

- Decision 0544: `tools/fellow_agent/proto_beacons/`, the prototyping kit's sixth example (148 lines): five beacons on
  the hilltops at dusk to light with F before a drizzle builds into a storm — `P.weather()`'s rain, wetness and wind
  raised over two and a half minutes, lightning at the end, `P.fire()` on each beacon lit. Its play steps pass on
  Forward+, Mobile, Compatibility and headless; the selftest plays it (67 of 67).
- `P.fire()` on Compatibility, which neither simulates nor draws the gas: a glow and a light stand in for the flames.

## Milestone 386 — MultiMesh instance ranges on Compatibility (2026-12-10)

- Decision 0543: the Compatibility renderer applies a MultiMesh's per-instance ranges in its vertex shader, as Mobile
  does (decision 0541): two uniforms per instanced draw in the camera's passes, each instance's box centre measured from
  the main camera, out of the range moved out of the view, near its end shrunk; MultiMeshes wholly out of range left
  out. `FellowTerrain3D`'s foliage impostors and `FellowHLOD3D`'s instanced proxies and run-time impostors work on all
  three renderers (the grass blades stay on Forward+ and Mobile). The foliage scene on Compatibility against Forward+
  (llvmpipe, lavapipe): 6.896 → 0.648 levels mean, 11 773 → 605 pixels more than 16 levels off. `geometry` and
  `impostors` added to the Compatibility group.

## Milestone 385 — the terrain's grass blades on Mobile (2026-12-10)

- Decision 0542: `FellowTerrainFoliage.strand_range`'s grass blades are drawn wherever the renderer applies the meshes'
  instance ranges (Forward+ with MultiMesh culling, and Mobile since milestone 384), instead of on Forward+ by name.
  On Mobile the blades are drawn (the meshes switching on at the middle of their band); Forward+ with MultiMesh culling
  off draws the meshes (it drew the blades under them); a configuration warning where the blades cannot be drawn. A
  grass scene on Mobile against Forward+ (lavapipe): 2.695 → 0.650 levels mean, 22 280 → 451 pixels more than 16 levels
  off. New suite scene `blades` (Forward+ and Mobile).

## Milestone 384 — MultiMesh instance ranges on Mobile (2026-12-10)

- Decision 0541: the Mobile renderer applies a MultiMesh's per-instance ranges (decision 0122) in its vertex shader:
  each instance's box centre measured from the main camera, outside the range moved out of the view, near its end
  shrunk (decision 0172); a record per ranged MultiMesh after the camera list's elements; MultiMeshes whose box lies
  wholly out of their range not drawn. Each range ends where Forward+'s dithered bands cross (Mobile has no dithered
  fades). `FellowTerrain3D`'s foliage impostors and `FellowHLOD3D`'s instanced proxies and impostors work on Mobile
  again (decision 0540's fallback stays on Compatibility).
- The impostor baker draws normals on Mobile, which has no normal buffer (its impostors were lit as flat discs): the
  subject again with a material writing its view-space normal, into a linear HDR viewport. Normals 48.6 → 0.236 levels
  from Forward+'s bake.
- On lavapipe against Forward+: a foliage kind handing over to impostors 6.791 → 0.512 levels mean (11 773 → 605 pixels
  more than 16 levels off, its band); an HLOD with proxies and impostors 0.736 → 0.458 (1 110 → 2). New suite scene
  `impostors` (Forward+ and Mobile), `geometry` added to the Mobile group; Forward+ exact.

## Milestone 383 — where Mobile and Compatibility stand; instance ranges fall back (2026-12-10)

- The 43 regression scenes on Mobile and Compatibility against Forward+'s goldens: Mobile within 2.2 levels in 35 (all
  FellowEngine features milestones 364-382 brought there), the rest stock Forward+-only features (volumetric fog,
  SDFGI and VoxelGI, SSR, SSAO, SSIL). Compatibility differs everywhere, mostly in its stock tone mapping.
- Decision 0540: `FellowTerrain3D`'s foliage impostors and `FellowHLOD3D`'s instanced proxies hand instances over by
  per-instance ranges, which only Forward+ applies; on Mobile and Compatibility the impostors were drawn near the
  camera too and the proxies on top of the originals. `Fellow::instance_ranges()` makes them fall back there: no
  foliage impostors (each cell ended whole by Godot's visibility range), merged HLOD proxies (a configuration warning).
  Forward+ and headless unchanged.

## Milestone 382 — hair strands on Mobile (2026-12-10)

- Decision 0539: `FellowHair3D`'s `RENDER_MODE_STRANDS` (thin, dense hair drawn by the strand rasterizer) works on the
  Mobile renderer too; it fell back to the ribbons there. The rasterizer's last step, a compute pass compositing into
  the colour buffer as a storage image, is drawn on Mobile as a fragment shader blended into the colour attachment
  (`fellow_strands_depth.glsl`'s new `MODE_COLOR`). The strands' depth is written as on Forward+. Mobile begins the
  strands' frame before deciding whether to merge its passes. The `hair_strands` scene on lavapipe against Forward+'s
  golden: 1.386 → 0.716 levels mean, 2 525 → 0 pixels more than 16 levels off. `mobile/hair_strands` new; Forward+
  exact. The terrain's grass blades stay Forward+'s: they hide the meshes within their range through per-instance
  MultiMesh ranges that only Forward+'s culling applies.

## Milestone 381 — the smoke's shadow on Mobile (2026-12-10)

- Decision 0538: a gas volume's smoke shades the sun on the Mobile renderer's surfaces, as on Forward+. Forward+ marches
  its depth pre-pass towards the sun; Mobile has none, so `FellowGas::process_sun_map()` draws the shadow-casting
  volumes seen from the sun into a 256 × 256 map (the optical depth halfway down and at the end of the stretch they
  cover, and where it starts and ends), and Mobile's scene shader multiplies the first directional light by it under
  the clouds' shadow's specialization bit. Mobile's gas frame now begins before the opaque pass. The fire scene on
  lavapipe against Forward+'s golden: 428 → 0 pixels more than 16 levels off. `mobile/fire` re-blessed; Forward+
  exact.

## Milestone 380 — auto exposure on Mobile (2026-12-10)

- Decision 0537: `post/exposure/mobile` (off) makes the Mobile renderer apply the camera attributes' auto exposure, which
  Godot documents as Forward+ only. Stock Mobile measures the scene's luminance anyway (and leaves its post-processing
  subpass for it), then its tone mapper ignores the result. `tonemap_mobile.glsl` now reads it (specialization constant
  24). Stock's raster reduction, used for the first time, read only a quarter of each block and a quarter of the screen
  in its last pass; it now reads them whole. With `post/exposure/histogram` the histogram adapts a texture of its own on
  Mobile. A dim room with a bright opening on lavapipe against Forward+: 74.84 → 2.95 levels mean (the histogram 7.48).
  Three new suite groups; Forward+ exact. `benchmarks/tools/mobile_cost` measures milestones 375-380's effects on
  Mobile on a GPU (not run on one yet).

## Milestone 379 — bloom, light shafts, local exposure and the lens effects on Mobile (2026-12-10)

- Decision 0536: the Mobile renderer draws FellowEngine's post settings as Forward+ does — the bloom, light shafts, lens
  flare, local exposure, white balance, lens dirt, chromatic aberration, vignette and film grain. Mobile tone maps with
  its own shader, which had none of them, so the settings were ignored there. `tonemap_mobile.glsl` now has
  `tonemap.glsl`'s code for them under specialization constants 18-23, with their textures and uniforms on set 0. Their
  compute passes run without a storage colour buffer (they only read it), the flare's and shafts' thresholds in Mobile's
  colour units. The vignette and grain work in Mobile's post-processing subpass; the other effects take Mobile out of
  it. The post sky scene on lavapipe against Forward+'s golden: 6.62 → 0.92 levels mean, 22 670 → 0 pixels more than 16
  levels off (the rest the renderers' own difference in the plain scene). `mobile_post/sky` re-blessed, `mobile_lens/sky`
  new; Forward+ exact.

## Milestone 378 — the sky atmosphere, the volumetric clouds and their shadows on Mobile (2026-12-10)

- Decision 0535: with `post/atmosphere/enabled` and `post/clouds/enabled` the Mobile renderer draws what Forward+ draws
  — the clouds, their shadows on the surfaces and the greyer sky light under them, the atmosphere's warm sun and its
  haze. The atmosphere's update, the clouds' pass and their shadow's moved to the shared renderer; the aerial
  perspective and the clouds' composite moved into includes and are drawn into Mobile's colour attachment by raster
  passes (`FellowRasterBlend`); Mobile's scene shader reads the clouds' map under a specialization bit (stock's free bit
  31). The post sky scene on lavapipe against Forward+'s golden: 19.89 → 6.60 levels mean, 85 218 → 20 019 pixels more
  than 16 levels off (the rest mostly Forward+'s bloom, light shafts and local exposure, run only where the colour
  buffer can be a storage image). `mobile_post/sky` new; Forward+ exact.

## Milestone 377 — the kit's fires (2026-12-09)

- Decision 0534 (tools): `P.fire(self, position, "campfire")` — FellowEngine's simulated flames and smoke set up for a
  prototype ("torch", "bonfire", "smoke": a smouldering heap), burning from the start, lighting and heard round them;
  drawn on Forward+ and Mobile (milestone 375). The presets were tuned by looking: the first campfire was a thin jet as
  tall as its box. The selftest passes, 65 of 65.

## Milestone 376 — rainbows on the Mobile renderer (2026-12-09)

- Decision 0533: the rain's rainbows on Mobile. The bow's arithmetic moved into `fellow_rainbow_inc.glsl`; Forward+'s
  compute pass calls it, a raster pass draws it into Mobile's colour attachment (blended, its light divided by the
  buffer's luminance multiplier). The pass itself moved to the shared renderer (`_fellow_draw_rainbow()`). Mobile's rain
  scene against Forward+'s golden: 4.78 → 1.04 levels mean, 7 789 → 0 pixels more than 16 levels off; the suite passes
  (84 scenes, Forward+ exact; `mobile/rain` re-blessed).

## Milestone 375 — gas volumes drawn on the Mobile renderer (2026-12-09)

- Decision 0532: the Mobile renderer draws `FellowGasVolume3D`'s smoke and fire (and so `FellowBurnable3D`'s flames):
  Forward+'s trace unchanged, its composite as a fragment shader blended into the colour attachment
  (`fellow_gas_composite.glsl`; Mobile's colour buffer is not a storage image), between the opaque and the transparent
  pass — a frame with volumes does not merge them. The effects' lighting (`_fellow_rt_lighting()`) moved to the shared
  renderer. On lavapipe the fire scene against Forward+'s golden: 2 067 → 380 pixels more than 16 levels off (the rest
  the plume's shadow on the ground, which needs Forward+'s depth pre-pass); a burning log as on Forward+. The suite
  passes (84 scenes; `mobile/fire` new). Not measured: the cost on a phone.

## Milestone 374 — the kit's weather: rain, snow and the tracks in it (2026-12-09)

- Decision 0531 (tools): `P.weather(self, "rain")` — FellowEngine's rain or snow, wind and lightning in one line (rain,
  drizzle, storm, snow, blizzard, wind) — and `P.environment(self, "overcast")`. The kit's people leave footprints in
  the snow (`proto/feet.gd`: two FellowSnowTracker3D put down in turn), its cars and balls grooves. Its moving things
  are drawn on render layer 20 (`P.RENDER_MOVING`), which the weather's shelter leaves out: without it, a car under the
  shelter's draw left a bare, dry patch where it stood (1 827 pixels). The option and class docs tell games outside
  the kit to mask their vehicles the same way. The selftest passes, 65 of 65.

## Milestone 373 — the weather on surfaces on the Mobile renderer (2026-12-09)

- Decision 0530: the Mobile renderer wets, frosts, snows on (with the snow's tracks) and weathers its opaque materials
  with Forward+'s code, moved unchanged into a shared include (`fellow_weather_surface_inc.glsl`); its colour pass's
  pipelines are specialized under Forward+'s conditions (stock's free bit 19), four textures bound. On lavapipe against
  Forward+'s goldens: the rain scene 29.8 → 4.8 levels mean difference (the rest the rainbow), snow 18.9 → 0.21,
  weathering 2.4 → 0.92. The suite passes (80 scenes; Forward+ and Mobile's earlier goldens exact); `mobile/rain`,
  `mobile/snow`, `mobile/weathering` are new goldens. The warnings of FellowRain3D and FellowSnowTracker3D now name
  Compatibility alone; FellowWeathering3D warns there too.

## Milestone 372 — the kit's cars leave tracks in grass (2026-12-09)

- Decision 0529 (tools): `P.car()` puts a trampling `FellowFoliagePusher3D` at each rear wheel ("TrackLeft",
  "TrackRight"): `P.grass` parts round them and lies down in two tracks behind the car, on all three renderers. Every
  car's tracks are pressed; the parting is the eight pushers nearest the camera's. The racing example (four cars) passes
  on Forward+ and Compatibility; the selftest passes, 65 of 65.

## Milestone 371 — Mobile's and Compatibility's goldens (2026-12-09)

- Decision 0528 (tools): the regression suite's `mobile` group (now in full precision) renders `lights`, `materials`,
  `water` and `light_function` beside the meadow, `compatibility` `lights` and `materials`: exact checks of the shared
  scene code on the other renderers (+49 s). The editor check after milestones 364-370: one error, the audio driver's,
  as before.

## Milestone 370 — a game's play steps on several renderers (2026-12-09)

- Decision 0527 (tools): `fellow_agent.py play --renderers forward_plus,mobile,gl_compatibility` — the same steps once
  with each renderer, one report, `renderers_sheet.png` (one row a screenshot, one column a renderer);
  `--mobile-full-precision` for lavapipe. The racing example on three renderers in 115 s; the selftest 65 of 65.
  Decision 0525's soak: three minutes of trampling on Compatibility, no error, memory flat.

## Milestone 369 — FellowEngine's scenes on Mobile and Compatibility (2026-12-09)

- Decision 0526 (tools): `regression.py renderers` — the 43 base scenes drawn with Mobile and Compatibility, their engine
  errors checked (a renderer's own limits listed in `suite.json`), a sheet beside Forward+'s goldens. Mobile: no error;
  Compatibility: one, stock's (dual-paraboloid shadows); Mobile's half precision on lavapipe loses the sun in 19 of the
  43 scenes.

## Milestone 368 — trampled plants on the Compatibility renderer (2026-12-09)

- Decision 0525: `FellowFoliagePusher3D.trample` on Compatibility — the compute kernel's code as a fragment shader over
  the texture, ping-ponged between two float textures (`GLES3::FellowTrample`), the stamps queued in
  `FellowCompatibilityWind` and pressed in at the scene's start. llvmpipe: a ball's path lies down and stands up over
  the recovery as on Forward+; nothing changes without trampling. The wind's plants now the same on all three
  renderers.

## Milestone 367 — the prototyping kit on Mobile and Compatibility (2026-12-09)

- Decision 0524: the kit's five examples played drawn on Compatibility (a web export's renderer) and Mobile — all pass.
  `P.environment()` lights the SDFGI presets with a dim fill of the sky's colour where there is no SDFGI (Compatibility
  washed out: 5-7 % darker, its blue cast gone; Mobile within 4 % of Forward+). A fix to 0521: Mobile wrote the
  weather's block inside a draw list ("Updating buffers is forbidden during creation of a draw list", three examples).
  `rendering/fellow/debug/mobile_full_precision`: on lavapipe Mobile's half-precision shaders lose the sun in Burley +
  GGX + sky-lit materials. The arena's sound assert independent of wall time.

## Milestone 366 — the wind's sheen on Mobile and Compatibility (2026-12-09)

- Decision 0523: `wind_sheen` lightens bent plants on Mobile (a varying at the free location 10) and Compatibility as
  on Forward+. A meadow in a 6 m/s wind, sheen 0.6: the grass +3.4 % brighter on Forward+, +3.3 % on Mobile, +3.5 % on
  Compatibility; Mobile without a wind identical. `foliage_push.gd --sheen`.

## Milestone 365 — the wind on the Compatibility renderer (2026-12-09)

- Decision 0522: the wind's plants and the pushers on Compatibility (the web's renderer) — `FellowCompatibilityWind`
  keeps the wind and the pushers where there is no `FellowWeather`, the GLES3 renderer binds them (block 15, gusts at
  unit −12), the vertex shader includes the same `fellow_wind_inc.glsl` (no trampling, no sheen; skipped while nothing
  blows or pushes). llvmpipe: 37 % of the meadow moves in a 6 m/s wind; a pusher parts it over the same pixels as on
  Forward+; scenes without wind materials identical. A fix to 0521 too: on Mobile and Compatibility the shadows of
  back-face-culled wind materials were drawn with the shared default material and stood still. A regression group
  `compatibility` (the meadow).

## Milestone 364 — the wind on the Mobile renderer (2026-12-09)

- Decision 0521: the wind's plants, the pushers and the trampling on Mobile — Forward+'s displacement moved unchanged
  into shared includes (`fellow_wind_inc.glsl`, `fellow_weather_data_inc.glsl`), Mobile's vertex shader adds it for the
  `fellow_wind` render mode (this frame's only: no motion vectors, no sheen), its pass binds the weather (26-28).
  lavapipe: nothing changes without a wind; the same bend, ring and trail as Forward+'s; Forward+'s nine wind, weather
  and strand regression scenes identical. A regression group `mobile` (the meadow).

## Milestone 363 — trampled plants (2026-12-09)

- Decision 0520: `FellowFoliagePusher3D.trample` (0..1, default 0) and `trample_time` (20 s) — the plants a pusher goes
  over lie down the way it went and stand up again over the recovery: stamps every 10 cm pressed by a compute kernel
  into a world-anchored texture (64 m in 25 cm cells, wrapping), read at the plants' roots while any lie down (binding
  66, the strands' 23). lavapipe: a ball's whole path lies down, the oldest stretch standing first, none after the
  recovery; nothing changes without it. The kit's player (0.6) and balls (0.8) trample.

## Milestone 362 — the kit's cars drive themselves (2026-12-09)

- Decision 0519 (tools): `car.gd`'s `route` (`progress()`, `laps`) and `autopilot` (aim 12 m on, `lane` right of the
  middle, the speed the bend ahead allows at `grip` up to `top_speed`). The racing example races three rivals: a lap
  each in 30.2-32.5 s, three laps in 85.7-93.7 s; the player's place shown.

## Milestone 361 — the kit's people stagger (2026-12-09)

- Decision 0518 (tools): `lean.gd` — each push FellowEngine's `pushed` signal tells of tilts the kit's character's and
  enemies' looks about the feet the way it went, sprung back upright (1.5 Hz, half damped, at most 35°); `stagger`,
  `lean.degrees()`, `lean.most`. The square: a shoved passer-by leans 4.1°, the player knocked by a boulder 24.7°,
  upright 1.5 s later.

## Milestone 360 — the kit drives (2026-12-09)

- Decision 0517 (tools): `P.car()` (FellowEngine's vehicle driven by the movement actions: `car.gd`), `P.path()` (a
  smooth loop, a frame every few metres), `P.road()`, `P.FollowCamera.chase`; `proto_racing/` (109 lines: three laps
  through six gates on a 390 m loop between tyre walls). A lap driven by the actions in the example's `play` steps:
  31.7 s, never 5 m off the road.

## Milestone 359 — a light function freed with its light (2026-12-09)

- Decision 0516 (a fix): a sun freed together with its `FellowLightFunction3D` and the texture left the next frame's
  first passes (its shadows) with the freed texture — "Texture (binding: 65) is not a valid texture", a uniform set not
  made, a draw without it (the editor check's 18 errors). The light storage now answers "none" for a texture no longer
  valid. `benchmarks/tools/light_function/freed.gd`: 4 errors → 0; the editor check 18 → 1 (the audio driver's); the
  nine light scenes of the regression suite identical.

## Milestone 358 — plants pushed aside (2026-12-09)

- Decision 0515: `FellowFoliagePusher3D` — a sphere (`radius`) that the plants of the wind's materials and a terrain's
  grass blades bend out of, to its edge at the plant's heights (at most 0.75 of its height, the wind's sway within the
  same reach), standing up again along its `trail` behind it; trees (`wind_bend` 0.1 or less) not pushed, bushes and
  grass wholly. The nearest eight to the camera; the renderer told only when one moves; a plant beyond their reach left
  at once. Nothing changes without one (byte for byte, wind and blades included); lavapipe, eight still balls through
  a meadow of 777 600 vertices: +5-7 % of the frame's CPU time (+29-35 % before the reach test), blades 0 to +4 %. A
  gizmo, a handle, *Add Foliage Pusher*; the regression suite's `meadow`; Wind Lab `--wind_pushers`. The kit: `P.grass()`,
  and every `P.Character`, `P.Enemy` and `P.ball()` pushes; the example's meadow has grass.

## Milestone 357 — a character tells what pushed it (2026-12-09)

- Decision 0514: the signal `CharacterBody3D.pushed(by, impulse, position)` — emitted where decisions 0509 and 0510
  push the body: by a rigid body before the move, by another character at the move that adds its push; the momentum it
  gave and where. The pushed and crowd courses unchanged on both engines, the momentum as expected (a ball's first
  exchange 41.6 kg·m/s for 80 kg × 0.52 m/s; a character pushing 8.33 kg·m/s a tick at 500 N). The kit's square counts
  a boulder's hit from it (over 80 kg·m/s).

## Milestone 356 — the kit's crowds step aside (2026-12-09)

- Decision 0513 (tools): `P.Enemy.avoidance` — an avoidance agent of its world's navigation map (NavigationServer3D's
  RVO), the velocity it wants in, the one that keeps clear out a tick later; off by default (a guard does not step
  aside from its prey) — and `P.Character.avoided` (the crowd yields to the player). The square's passers-by avoid:
  touching pairs 0.10-0.13 per sample → 0, the player walked through the crowd touching none; its play steps 34, the
  selftest 62 of 62.

## Milestone 355 — the kit's crowds and boulders (2026-12-09)

- Decision 0512 (tools): the prototyping kit uses decisions 0509-0510 — `P.ball()` a rigid ball (a boulder),
  `P.Enemy.weight` (70 kg: a boulder knocks an enemy, the player shoves it; `sight = 0` and no target make a
  passer-by), `P.Character.hit(from, 0, 0)` counting a hit without overriding the knock. A new example,
  `proto_square/` (151 lines): a crowded market square, boulders rolling down a ramp across it; its 31 `play` steps
  pass headless and drawn; the selftest 62 of 62.

## Milestone 354 — on the RTX: the reference switch's hitch found and gone (2026-12-09)

- Decision 0511 (on): `cpu/shared_pass_instance_buffer` — the particle colliders' heightfields and SDFGI's regions go
  on in the frame's secondary list and its mapping after the shadow cycles and each other, as decision 0507's cycles
  do; each had started the list again, taking the next buffer of Godot's ring. On the RTX decision 0507 had not changed
  the rooftops' reference switch (121-176 ms without decision 0490's reserve); a diagnostic build found sixteen
  heightfields updated at the cut, a new buffer each. Now, without the reserve: the switch 148-153 → 27 ms, the ring 27
  buffers → 1; lavapipe 21 → 1 (Mobile 17 → 1), the same pictures. The showcase drops its 512 MiB reserve (the same
  frames without it, 480 MiB less device memory, a shorter first frame).
- Decisions 0501 and 0507 measured on the RTX: the lazy compile 0.1-0.9 s (1-2 %) of the baked showcase's 42-43 s cold
  first frame — the render thread still compiles the people's materials' late-enabled SDFGI group, then (trying that)
  the same variants for the pipelines' vertex input masks; the shared shadow buffer no difference in the demo or Lights
  Lab. Decisions 0509 and 0510's courses on Windows with the release template: the same results as Linux, lane for
  lane.

## Milestone 353 — characters push characters (2026-12-09)

- Decision 0510: a character with a `rigid_push_force` pushes another `CharacterBody3D` that has a `rigid_pushed_mass`
  as it pushes a crate (stock: a wall) — the velocity given at the other's next `move_and_slide()`; a pushed character
  pushes the next, so a crowd is pushed through; and a pusher keeps the pace of what it pushes (the slide had zeroed
  its velocity: a script easing its velocity pushed a 20 kg crate 3.5-5.3 m in 4 s, now 15.3-15.5 m). The new crowd
  course, both engines: 500 N moves a person braking at 14/s at 0.5 m/s, 1500 N takes the walker through sixteen
  people in 2.6 s; two coming at each other still stop; 0312's and 0509's courses identical.
  `run_course.py --course crowd`.

## Milestone 352 — characters pushed by what comes at them (2026-12-08)

- Decision 0509: `CharacterBody3D.rigid_pushed_mass` (kg, 0 by default: stock's). A rigid body that will meet the
  character in the tick exchanges momentum with it before the move, as two bodies meeting without a bounce: the
  character's `velocity` gains the push, the rigid body loses as much (its mass and inertia at the contacts). The new
  pushed course, both engines, 80 kg: a 10 kg ball at 4.7 m/s → 0.52 m/s and the ball stopped, a 400 kg boulder at
  3.7 m/s → 3.0 m/s, a log on a rope knocks the character aside (stock: shoved 1.5-2.8 m at no speed, the objects
  rolling on); walking into a crate and standing on a sliding slab unchanged; +1 µs a `move_and_slide()` with nothing
  near. `run_course.py --course pushed`; the prototyping kit's `P.Character` uses its `weight` (70 kg) here too.

## Milestone 351 — a first start that answers on the Mobile renderer (2026-12-08)

- Decision 0508 (an option, off): `frame/skip_uncompiled_draws` on the Mobile renderer too — a draw whose ubershader is
  not compiled is left out of the frame (its compilation asked for ahead of the held ones; an ubershader that failed
  still falls back on the specialized pipeline), the surfaces' ubershaders held and fed a few at a time. Świetliki on
  Mobile, lavapipe with four worker threads: the first frame 2.1-4.9 → 0.31-0.34 s. Decision 0507 checked on Mobile:
  nine of the regression suite's scenes identical with it on and off.

## Milestone 350 — a frame's shadows in one instance buffer (2026-12-08)

- Decision 0507 (on, exact): `cpu/shared_shadow_instance_buffer` — each omni light's cube shadow is a shadow cycle of
  its own, and each cycle mapped the secondary list's instance buffer anew, which takes the next buffer of Godot's ring
  (kept for the rest of the run): a frame drawing N cube shadows (the first, a cut, lights moving) grew it to N + 1
  buffers — milestone 335's 20 buffers of 11 MiB at the showcase's camera switch. A cycle following another of the
  same frame now goes on in its list and mapping. Sixteen omni lights on lavapipe: 17 buffers → 1, the buffers' memory
  20.2 → 9.2 MB in Forward+, 18.2 → 4.2 MB in Mobile; the pictures identical. `fellow_get_stats()`:
  `cpu_shadow_cycles_appended`.

## Milestone 349 — the prototyping kit in 2D (2026-12-08)

- Decision 0506 (tools): `tools/fellow_agent/proto/proto2d.gd` — a level built from text rows (`#` ground, `=`
  one-way platforms, `^` spikes, `~` water, any other character a spot), a sky with parallax hills, figures, coins, a
  flag, sparks, a smoothed camera kept in the level, a shake; `platformer.gd` (coyote time, a buffered jump, a short
  hop when let go, squash and stretch) and `walker.gd` (turns at walls and ledges, stomped or hurting). `game.gd` now
  serves 2D games too. `tools/fellow_agent/proto_platformer/`: Hop in 107 lines; its 30 steps pass headless in 0.6 s.
  `selftest.py`: 60 checks.

## Milestone 348 — a play recorded as a video (2026-12-08)

- Decision 0505 (tools): `fellow_agent.py play --record play.mp4` records the play with Godot's Movie Maker — every
  frame the steps draw and the game's sound mixed for exactly that frame; a stepped game draws only while a step asks
  for time, so the agent's own time leaves no frames — and encodes an H.264 and AAC MP4 with ffmpeg at the window's
  size. The arena's 23 s at 640 × 360 in under 2 minutes on lavapipe. `selftest.py`: 58 checks.

## Milestone 347 — the kit's sound and weight (2026-12-08)

- Decision 0504 (tools): `tools/fellow_agent/proto/sfx.gd` synthesizes sound effects from code (an 8-bit oscillator,
  pitch slides, notes, vibrato, low-pass, envelope; eleven presets — coin, jump, hit, explosion, blip, powerup, laser,
  alarm, step, win, lose — or a game's own spec; no DC, silent at both ends; 1-16 ms each, cached); `P.sound()` plays
  one, positional with `at`. The kit's character uses FellowEngine's step height (0.3 m), pushes (450 N) and standing
  weight; `jumped` and `landed` signals; the first-person camera eases steps; `P.crate()`. The arena gains a dais, a
  pile of crates and its sounds, checked through Godot's mixer with Movie Maker.

## Milestone 346 — the kit's enemies round walls (2026-12-08)

- Decision 0503 (tools): `P.navigation(parent)` bakes a navigation mesh from the kit's solid world (the arena's: 199
  polygons in 9-10 ms) and `P.Enemy` follows `NavigationServer3D`'s paths round walls to the player and home; chasing,
  it stops within reach (it gave up after a second of pushing the player), and its stuck time starts afresh with each
  state. The arena has a wall to go round; its steps tell navigation from none.

## Milestone 345 — the prototyping kit's views and enemies (2026-12-08)

- Decision 0502 (tools): `P.FirstPersonCamera` (at the target's eyes; the mouse, captured in play, and the right
  stick; the character walks the way it looks; its own looks hidden from this camera only), `FollowCamera.top_down()`
  (from high above with a narrow view, over the walls), `game.gd`'s `use_camera(c)` (the view switched, its yaw kept),
  `P.Enemy` (wanders round its home, chases a controllable target it sees within `sight`, gives up past `give_up` or
  `leash` and goes home; `touches()` for the game's `hit()`), the `cam_up` / `cam_down` actions.
  `tools/fellow_agent/proto_arena/`: a second example, ten coins in a walled arena, four guards, three hearts and three
  views in 107 lines; its play steps passed on their first run. `selftest.py`: 57 checks.

## Milestone 344 — a material's shader compiled as it is asked for (2026-12-08)

- Decision 0501 (on, exact): `frame/lazy_shader_compile` — on a shader cache miss (a material made or changed at run
  time, a first start without the shader baker) each variant is compiled when first asked for, by the thread asking,
  and a shader is valid once the first variant of each of its groups is: the render thread setting a scene's surfaces up
  no longer waits for all of a Forward+ material's variants (28 in Świetliki, 2 needed to be valid). The rest compile on the worker threads — launched at once
  with four threads or more, at the next frame's start with fewer — and a group is saved to the shader cache when its
  last variant is done. Świetliki's first frame with its materials' shaders uncached on lavapipe's two threads:
  25-30 → 13-15 s. A shader whose later variants fail keeps the ones it has (invalid) instead of freeing them under the
  frame's pipelines.
- `benchmarks/tools/lavapipe/first_frames.gd`: the shader compilation costs (`cost_glsl_*`, `cost_shader_*`) in its
  statistics.

## Milestone 343 — a first start that answers (2026-12-08)

- Decision 0500 (option, off): `frame/skip_uncompiled_draws` — a 3D draw whose pipeline is not compiled yet, not even
  its ubershader, is left out of the frame instead of waited for (the depth pre-pass leaves out what the colour pass
  left out); the ubershaders Godot asks for as a scene is set up are held and submitted a few at a time, the draws'
  first — those at high priority up to half the worker threads, the held at low priority — so that the physics step's
  tasks and the 2D renderer's pipelines are not queued behind hundreds of compilations. `fellow_get_stats()`:
  `pipelines_compiling`, `pipelines_held`, `pipeline_skipped_draws`. The exported showcase's first start on the RTX with
  nothing cached: the first frame 93-131 → 24-42 s, frames under 100 ms from then on, nothing left out from 94-127 s;
  the first frame's own seconds are now the render thread compiling, from GLSL, the shaders of materials made at run
  time. A warm start's first 1-3 frames are incomplete (nothing gained): for a game with a loading screen. Forward+,
  at least four worker threads.
- `benchmarks/tools/lavapipe/first_frames.gd`: the draws left out and the compilations in flight and held per frame,
  `--until_complete`, `--set`; runs from outside a project (an exported game's `--main-pack`).

## Milestone 342 — a game from code in a third of the lines; thin walls on the RTX (2026-12-08)

- Decision 0499 (tools): a prototyping kit, `tools/fellow_agent/proto/` (`fellow_agent.py init --proto` copies it into a
  project's `res://proto/`). `game.gd`: a game extends it and fills `_setup`, `_reset`, `_play` — title, end and pause
  screens, restart, the input actions (keyboard and gamepad). `proto.gd`: an environment preset (day, dusk, night,
  studio), materials, glows, sparks, terrain from a height function (mesh and collider), solid shapes, scattering,
  multimeshes with colliders (a camera-only layer for foliage), things to collect, a HUD whose panels stack on a phone's
  window, screens. `character.gd` (a third-person character) and `follow_camera.gd` (a camera pulled in front of walls
  by a sphere cast). Świetliki rewritten on it: 914 → 302 lines (Three.js: 445), its play steps passing;
  `proto_example/` is an 81-line game with its play steps; `selftest.py`: 55 checks.
- Decision 0497 on the RTX: the screen gather's hit lit cell by cell, against the path tracer at 1280 × 720 — GI Rooms'
  doorway room +1.66 → +0.69 stops, GI Rooms 0.86 → 0.50 — for 0.02-0.05 ms of the gather's pass at 1080p (the
  showcase's demo 0.520 → 0.553 ms); the showcase's osteria alike. The showcase turns `sdfgi/hit_light_per_cell` on.

## Milestone 341 — the first bounce indoors, four ways tried (2026-12-07)

- Rejected: decision 0498. Without the shell's leak GI Rooms' rooms' first bounce falls short of the path tracer's
  (the doorway room −1.03 stops, the lit room −0.30). Tried: the direct light's shadow softness (it applies only to
  shadowed rays: no effect), rays passing edges (none), a hit's light among the surface cells only and rays at shallow
  angles going on within the field's bias (each a few hundredths, the sixteen bounces' error a little worse). A smaller
  surface bias brightens the room through its 10 cm partition, not the doorway.

## Milestone 340 — a room behind thin walls, lit cell by cell (2026-12-07)

- Decision 0497 (option): `sdfgi/hit_light_per_cell` — a screen gather's ray that ends in SDFGI's field is lit from
  the eight cells around its hit, each its own light towards the face the ray sees, then interpolated. Read through
  the hardware's filter apart and multiplied, a wall's sunlit outside cell lent its light to the dark inside cell's
  faces (walls thinner than two cells: 40 cm in the first cascade). Lavapipe against the path tracer, with decisions
  0480 and 0483 and the bounce feedback 1.0: GI Rooms' room lit only through a doorway +1.52 → +0.35 stops, GI Rooms'
  mean error 0.80 → 0.43, GI Lab 0.15 → 0.13, GI Arcade 0.27 → 0.28.
- FellowBench GI Rooms: `--room_wall` thickens the rooms' shell outwards (the room through the doorway −1.26 stops
  with 40 cm: its light through the doorway falls short — the next thing to look at).

## Milestone 339 — a first start's pipeline order, measured without a GPU (2026-12-07)

- Rejected: decision 0496, the speculative ubershader compilations Godot queues as a scene loads held back and
  submitted as many at a time as the worker threads. On lavapipe (every start compiles every pipeline) Świetliki's
  first frame 10.2-10.3 → 16.6-17.0 s: a small scene's first frame needs most of what it sets up, and held, its draws
  ask for their pipelines one at a time and wait for each.
- `benchmarks/tools/lavapipe/first_frames.gd` (a scene's first frames from loading it, with the pipeline statistics)
  and `many_materials.gd` (48 materials, two in view).

## Milestone 338 — a frame that presents nothing draws nothing (2026-12-07)

- Decision 0495 (on; presented frames exact): `frame/skip_unpresented_viewports` — a frame the main loop draws without
  presenting it (`render_loop_enabled` false, the windows minimized, while the RenderingDevice has freed resources to
  process) draws no viewport, simulates no GPU particles and renders no probe. Stock drew every viewport then, and a
  UI with rounded `StyleBoxFlat`s redrawn every frame (a `ProgressBar` whose value changes: their polygons' buffers are
  freed at each redraw) made it every frame — a minimized game kept its whole rendering cost. lavapipe, Świetliki
  playing with the render loop disabled: 990 → 38 ms a frame. `benchmarks/tools/lavapipe/render_loop_off.gd` measures it.
- The agent toolkit's output is UTF-8 on Windows (the MCP server failed there on an em dash); live, play and the MCP
  server checked on Windows, headless.

## Milestone 337 — a running game an agent drives (2026-12-07)

- Decision 0494 (tools): `fellow_agent.py live` — a game started once (`live start`, the project's main scene by
  default) and driven command by command: `eval` of GDScript in it (an expression's value, or statements; `scene` is
  its root), keys and input actions (a tap, held for seconds, down/up), clicks, typed text, `wait` (game time),
  `shot`, `tree`, `get`/`set`/`call`, `resize`, `reload` (edited scripts recompiled, the scene new). Stepped by
  default: the game advances only while a command asks for time, so nothing changes while an agent thinks. Every
  answer has the errors (file, line, an eval's own lines as `<eval>:N`) and printed lines since the previous one.
- `fellow_agent.py play`: a scene played through a JSON list of steps (keys, waits, evals with `expect`, asserts,
  screenshots), a report, exit 1 when an assert fails; `games/swietliki/tests/play.json` is its example.
- `fellow_mcp.py`: the same as an MCP server (stdio, the standard library): `game_start`, `game_eval`, `game_input`,
  `game_wait`, `game_screenshot` (an image), `game_tree`, `game_reload`, `game_stop`, `project_check`,
  `scene_capture`, `class_reference`; `init --mcp` writes a game project's `.mcp.json`.
- Without a GPU: only screenshots draw (the game's logic runs at the speed of its scripts), and `--draft` (`live`,
  `play`, `capture`) turns SDFGI, volumetric fog, SSAO, SSIL, SSR, MSAA and TAA off — frames 2-3x faster on lavapipe.
  The Świetliki play test with 8 screenshots on lavapipe: 7 min 35 s (a hand-written script drawing every frame) →
  70-73 s, a draft 37 s, the checks alone headless 0.9 s.
- Found on the way (Godot's): `RenderingServer.render_loop_enabled = false` still draws every viewport, only not
  presenting, in the frames after an RD resource was freed — every frame while a UI with rounded `StyleBoxFlat`s
  redraws every frame (their polygons' buffers freed at each redraw: Świetliki's lantern bar).
- `games/swietliki`: the comparison's game (Three.js against FellowEngine, both written from code by an agent).

## Milestone 336 — a player's first run, measured (2026-12-07)

- Decision 0493 (measured): the showcase exported with Godot's shader baker draws its first frame after 2.4 s from a
  new user folder (7.8 s without the baker), and after 85-94 s on a GPU driver that has never compiled its pipelines —
  every player's first start: 668 pipeline compilations of about 3.2 s on the RTX laptop's 24 threads, the render thread
  waiting for the first frame's ubershaders behind Godot's for every surface of the scene. `__GL_SHADER_DISK_CACHE_PATH`
  (a new folder) gives a run such a driver on NVIDIA's Windows driver.
- `debug/hitch_sampler`: a step longer than a quarter second is sampled over its whole length (past 256 samples every
  other one dropped and the interval doubled); it had kept the first quarter second only.
- Rejected: the gas's compute pipelines made in parallel (decision 0491, 1 % of that first frame) and the pipelines a
  frame waits for moved ahead of the queue (decision 0492, 3-7 %, the frames after it worse).
- An experiment build (not kept) shows the way: draws that skip their uncompiled ubershaders, the surfaces' ubershaders
  asked for at low priority and the waited-for compilations ahead of the queue — the first frame 85-103 → 26 s, the
  scene filled in by about 46 s.

## Milestone 335 — no frame held up for new buffer memory (2026-12-07)

- Decision 0490 (option; the showcase 512 MiB): `frame/dynamic_buffer_reserve_mb` — Godot's dynamic persistent
  buffers (the render lists' instance data and the other rings written every frame; host-visible device memory) in a
  pool of 64 MiB blocks made at startup. The memory allocator had made their blocks as frames needed them, and on
  Windows' NVIDIA driver each new block held up a present about in proportion to its size: the rooftops' demo's
  establish shot (128 MiB, 25-55 ms) and its reference camera's switch (256 MiB, 80-145 ms, when the rebuilt shadow
  caches each map the shadow list anew). With 512 MiB the demo's longest frame on the RTX 93-157 → 24-27 ms, frames
  over 33 ms 2-3 → 0 a run; the first frame 165 ms longer.
- `FELLOW_LOG_ALLOCATIONS=1` (diagnostics, milestone 334) also prints each mapping of 1 ms or more.

## Milestone 334 — the first frame a second shorter, no burst of pipelines in the way (2026-12-07)

- Decision 0488 (on, exact): `frame/lazy_shader_variants_masks` — a shader variant decision 0061 left uncreated gives
  its vertex input mask from its bytecode, and is created by the first pipeline compilation that needs it on a worker
  thread. The first frame's surfaces had asked for the masks one by one on the render thread, creating every variant
  there (the SPIR-V re-specializer's parsing most of it). The rooftops' demo's first frame on the RTX 1.2-1.7 s →
  0.4-0.5 s, its first 20 frames 2.5-3.1 → 1.7-2.0 s.
- Decision 0489 (on): `autotune/prepare_low_priority` — autotune's pipelines prepared before an evaluation compiled at
  low priority: at high priority a burst took every worker thread and the physics step waited behind it. A player's
  first run of the demo with autotune on: the frames at its bursts 66-222 → 12-15 ms.
- `FELLOW_LOG_ALLOCATIONS=1` (environment, diagnostics): each device memory allocation, each buffer and texture of
  4 MiB or more and each buffer added to one of Godot's rings of mapped buffers, printed as it is made with its frame.

## Milestone 333 — the demo's frame pacing (2026-12-07)

- `showcase/tools/demo_perf.gd`: the rooftops' demo played through at the real frame rate, every frame's GPU, render
  CPU and wall-clock times with its shot, the pipelines compiled, the camera's cuts, the draws with the ubershader, the
  main thread's process and physics times, video memory, and (`--passes=1`) each pass's time; per shot the median,
  p95, p99, worst and the hitches. On the RTX at 1080p the demo's median frame was 9.6-10.2 ms, its p99.9 31-43 ms: a
  frame of 25-35 ms two frames after each of its 17 cuts, and 144-167 ms at the reference shot's start.
- Decision 0485 (an option, 0 by default; the showcase uses 1): `sdfgi/voxelized_cascades_per_frame` — a camera cut's
  SDFGI cascades voxelized one a frame (whole or by slabs) instead of all in one frame. The cuts' worst GPU frame 28-29
  → 16-17 ms, frames over 25 ms 16-27 → 5-7 a run, the p99.9 31-43 → 22-23 ms; the median unchanged, a cut's coarse
  cascades' light one to three frames late.
- Decision 0486 (a fix): `FellowPipelineWarmer3D`'s view large enough for the virtual shadow maps (none under 320 × 240):
  its 128-pixel view had compiled only pipelines without them, none of the game's. The reference shot's first frames'
  GPU time 61-78 → 17-19 ms, the establishing shot's draws with the ubershader a quarter fewer.
- Decision 0487: the showcase without autotune — its evaluations' bursts of pipelines and the ubershader's frames after
  them were the demo's remaining hitches past the start (frames over 33 ms 7-10 → 4-5 a run, no measurable loss).
- Decision 0484 (rejected, reverted): SDFGI's probes four cells apart instead of eight — GI Rooms 0.80 → 0.77 stops off
  a pixel against the path tracer, nothing in the room the change was for, the osteria's frame 9.5 → 28 ms on the RTX.
- Found, not fixed: the reference camera's switch (270 MB allocated, the GPU 70 ms outside the frame's passes); in a
  player's first run, pipeline compilations taking every worker thread while the physics step waits for one.

## Milestone 332 — the showcase with SDFGI's leaks closed (2026-12-06)

- The owner's yes to decision 0483's three together: the showcase's project turns on `sdfgi/bounce_probe_visibility`
  and `sdfgi/hit_face` 1, its Environment's `sdfgi_bounce_feedback` 0.6 → 1.0 (`build_rooftops.gd`,
  `rooftops.tscn`). On the RTX: the osteria's door view and the square a little nearer the path tracer, SDFGI's pass
  +0.06 ms. Job m332a: the showcase's pictures now job m331a's with the three (the door's 0.06 levels of 255 apart on
  average, the square's 0.28; inside, its fire's flames).

## Milestone 331 — SDFGI's rays and walls thinner than a cell (2026-12-06)

- GI Rooms' corridor with its walls thickened outwards (new `--corridor_wall`): its first bounce right, so a 10 cm
  wall leaked its sunlit outside in. FellowBench's new `--debug_draw` for captures.
- Decision 0483 (an option, 0 by default): `sdfgi/hit_face` — the face of a hit cell that lights a ray of the screen
  gather or of SDFGI's probes: the field's gradient (stock's), the gradient turned round where it faces away from the
  ray (a thin wall's far side), or the faces towards the ray. 1 halves the corridor's leak; with
  `sdfgi/bounce_probe_visibility` and the physical bounce feedback (1.0, which the leaks had made too bright) GI Rooms
  1.48 → 0.80 stops off a pixel, GI Arcade 0.38 → 0.27, GI Lab as before, the sealed spaces' leaks a quarter.

## Milestone 330 — hair strands in locks and frizz (2026-12-06)

- Decision 0482: `FellowHair3D.clump` (strands drawn towards their own guide along their length: locks at the tips) and
  `frizz`, `frizz_frequency` (each strand waved across itself, growing towards its tip, its highlights broken up) — a
  groom's two standard operations, in the ribbons and the strand rasterizer alike; 0 by default (the same picture). On
  the check's head the locks and stray strands show; on the showcase's people, whose guides are traced from their
  MakeHuman cards, they barely do: the hair needs a real groom.

## Milestone 329 — what is left in the small rooms and in the local maps' soft shadows (2026-12-06)

- Decision 0480 re-measured: Godot's own `Environment.sdfgi_use_occlusion` does most of what
  `sdfgi/bounce_probe_visibility` does in GI Rooms' rooms (and darkens GI Lab's room as much); only the visibility
  fixes the corridor whose probes stand in its wall. The gather's first bounce in the room lit through a doorway is the
  path tracer's (no leak through the partition): its excess is the further bounces through SDFGI's coarse probes (3.8
  times the path tracer's, 12.3 without the visibility); the corridor's first bounce is 0.69 stops bright.
- Decision 0481, job m329a on the RTX: the local maps' soft filter on one mip (experiment 26) or with half its taps
  under TAA (experiment 28) saves 0.2 ms each of its 1.05 ms in the osteria — no counted part of the soft path is
  most of its cost; the path itself is.

## Milestone 328 — small rooms and thin walls in SDFGI (2026-12-06)

- FellowBench's GI Rooms: two small rooms behind 10-15 cm walls (one lit through a window, one only through a doorway),
  a sealed closet of 5 cm boards in the sun, a corridor open at one end — against the path tracer the screen gather
  +2.40 stops in the room lit through the doorway, +1.60 in the corridor, the closet lit.
- Decision 0480 (an option, off): `sdfgi/bounce_probe_visibility` — each face of SDFGI's cells takes its bounce light
  only from the probes it sees through the distance field (none inside a solid), a face seeing few of them that share
  of their light. GI Rooms 1.48 → 0.87 stops off a pixel (the doorway's room +1.13, the corridor +0.47, the closet's
  leak a third); GI Arcade and open views unchanged; GI Lab's larger room 0.14-0.19 stops darker (the leak had hidden
  the gather's own deficit), so not the default. RTX, the osteria: SDFGI's pass +0.06 ms.
- Decision 0481, jobs m328a-m328c on the RTX: the local maps' lookup costs the osteria's opaque pass by its work, not
  by its code (compiled but never run, the pass is the atlas's 3.1 ms; looked up, 4.2; no positional shadow looked up,
  2.7); with the chandelier looked up as a point light (new experiment 25) the maps cost the pass what the atlas does
  (3.2 ms): the soft filter's taps are the lookup's 1.0-1.4 ms.

## Milestone 327 — a sun's light function in the Mobile renderer (2026-12-05)

- Decision 0479: `FellowLightFunction3D` in the Mobile renderer too — the function's plane in the light's own entry of
  the directional lights' buffer, its texture in Mobile's render pass, multiplied into the fragment's directional
  light. Lavapipe against the texture sampled by hand: mean error 0.683 → 0.0031 of the light (Forward+ 0.0019).

## Milestone 326 — where the local maps' 2 ms go (2026-12-05)

- Job m326a on the RTX, the osteria's passes: the local virtual maps 2.05 ms over the atlas — the opaque pass's lookup
  +1.07 ms, the maps' pages drawn +0.72, marked +0.20, the transparent pass +0.15.
- Decision 0478, rejected and reverted: the soft filter reading the page under the receiver once (the same pixels) —
  RTX 11.19 → 11.16 ms through the maps, the opaque pass 4.64 → 4.59; the blocker search halved (a diagnostic) no
  faster either: the lookup's cost is not in the taps' table reads nor in the search.

## Milestone 325 — a screen's blur textures kept (2026-12-05)

- Decision 0477: an AreaLight3D's dynamic texture (a SubViewport's picture: a screen lighting the room) has its blurred
  mipmaps made every frame with blur textures and a framebuffer kept from frame to frame (stock's code, written for an
  atlas made once, made and freed seven or eight textures a screen each frame). The same pixels; RTX, sixteen screens
  of 512 × 288 the render thread 1.58 → 1.48 ms, eight small ones no difference.
- The light function lab's `screen_perf.gd` (screens round a floor: the render thread's and the GPU's time, the video
  memory).

## Milestone 324 — a sun's light function in the GI (2026-12-05)

- Decision 0476: SDFGI's direct-light pass multiplies a sun's light function into its light (under
  `lights/projectors_in_gi`, on): the bounce light under a canopy is what the canopy lets through. Lavapipe, a uniform
  function of half the light: every pixel 0.5016 of the picture without it (0.503 expected), the pixels lit by the
  bounces alone 0.501 (1.000 with the setting off).
- The light function lab's `sun_gi.gd`; the regression suite's scene `sun_gi`.

## Milestone 323 — milestones 314-324 on the RTX (2026-12-05)

- The osteria at 1080p on the RTX (job m323a), m313a's build against this one: through the local virtual maps the GPU
  12.01 → 11.38 ms (decision 0465, half the soft filter's taps under TAA), the render thread 4.48 → 4.17 ms and the
  maps' update 352-428 → 77-115 µs (decision 0466); through the atlas 9.41 and 9.40 (milestones 315-324 cost nothing
  unused). The osteria's six lights with IES profiles 9.54 ms against 9.40 (fog's and GI's projectors off 9.51), the
  chandelier's projector a SubViewport 9.36, the sun's drifting clouds from the door 9.59 against 9.45: within the
  measure's floor (the same frame, nothing changed in it, 9.29 and 9.45 with the two builds).
- Decision 0475: a light's projector or an AreaLight3D's texture replaced when only the light held the old one printed
  `Parameter "t" is null` (stock Godot); fixed.
- climb_look's `--ies`, `--light_fn`, `--sun_function` (the features in the showcase, for their costs).

## Milestone 322 — a sun's light function in the fog (2026-12-04)

- Decision 0474: the volumetric fog's light pass multiplies a sun's light function into its in-scattering (under
  `lights/projectors_in_fog`, on): under a canopy the fog's light comes down in shafts through the gaps. Lavapipe, a
  uniform function of half the light: the fog 0.5022 of the fog without (0.503 expected).
- The light function lab's `sun_fog.gd`; the regression suite's scene `sun_shafts`.

## Milestone 321 — a sun's light function (2026-12-04)

- Decision 0473: `FellowLightFunction3D`, a child of a DirectionalLight3D — a texture repeated over the light's plane,
  drifting, multiplied into its light: a canopy's dappled shade, clouds' shadows over a landscape, as Unreal's light
  functions on a directional light (Forward+). Lavapipe, against the texture sampled by hand: mean error 0.19 % of the
  light; scrolling 0.253 m where 0.25 m was expected. A setup in the FellowEngine menu (a sun with a seamless cellular
  noise); warnings for a node not under a directional light or without a texture.
- The light function lab's `sun_function.gd`; the regression suite's scene `sun_function`; the editor check's three
  new cases.

## Milestone 320 — a screen's light (2026-12-04)

- Decision 0472: `rendering/fellow/area_light_atlas/dynamic_textures` (on) — a ViewportTexture or an AnimatedTexture as
  an AreaLight3D's texture is copied into the area light atlas, with its blurred mipmaps, before each view's 3D render:
  a screen lights the room with its picture, frame by frame, as Unreal's rect light with a source texture. Stock copies
  it once (the room dark). Lavapipe: the same pixels as the same pictures given as ImageTextures, every frame.
- The light function lab's `--light=area`; the regression suite's scene `screen_light`.

## Milestone 319 — light functions (2026-12-04)

- Decision 0471: `rendering/fellow/decal_atlas/dynamic_textures` (on) — a ViewportTexture or an AnimatedTexture as a
  light's projector or a decal's texture is copied into the decal atlas, with its mipmaps, before each view's 3D render:
  a SubViewport drawing a canvas shader is a light function (caustics, flicker, a turning gobo), as Unreal's. Stock copies
  them once (the light dark). Lavapipe: the same pixels as the same pictures given as ImageTextures, every frame, omni
  and spot lights; OmniLight3D, SpotLight3D and Decal take such textures in the inspector without a warning.
- The light function lab (`benchmarks/tools/light_function/`); the regression suite's scene `light_function`.

## Milestone 318 — IES profiles in the editor (2026-12-04)

- Decision 0470: the 3D toolbar's FellowEngine menu adds an IES downlight (an omni light) and an IES spot light, each
  with a built-in profile its texture can swap for a manufacturer's `.ies`; OmniLight3D and SpotLight3D warn when their
  projector's `FellowIESTexture` is made for the other kind of light or for another spot angle (the warnings follow
  the texture as it is edited), and no longer say a projector needs shadows with FellowEngine on. The editor check: the
  setups without a warning, the five new warning cases, an idle editor drawing 1 frame in 10 s with IES lights open.

## Milestone 317 — lights' projectors in the global illumination (2026-12-04)

- Decision 0469: `rendering/fellow/lights/projectors_in_gi` (on) — SDFGI's and VoxelGI's light passes read omni and
  spot lights' projectors (IES profiles; any texture) as surfaces do, so a profiled light's bounce light is its light's.
  Lavapipe, a room under a light whose profile is half its peak below its plane: the picture 0.501-0.502 of the one
  without the profile (stock's GI: 0.57-0.70).
- The IES lab's `ies_gi.gd` and `ies_gi_compare.py`; the regression suite's scene `ies_gi`; the suite's wall-washer
  profile consistent at its nadir (`ies_lights`, `ies_fog` blessed again).

## Milestone 316 — lights' projectors in the volumetric fog (2026-12-04)

- Decision 0468: `rendering/fellow/lights/projectors_in_fog` (on) — the volumetric fog's light pass reads omni and
  spot lights' projectors (IES profiles, `FellowIESTexture`; any texture) as surfaces do: a downlight's beam in the fog
  is its profile's cone, not a ball of light. Lavapipe, a profile of half its peak below the light's plane: the fog
  under it 0.505-0.507 of the fog without (0.503 expected), over it 0.995-1.004.
- The IES lab's `ies_fog.gd`; the regression suite's scene `ies_fog`.

## Milestone 315 — IES light profiles (2026-12-04)

- Decision 0467: `FellowIESProfile` reads a luminaire's IESNA LM-63 photometry (`.ies` files load as one; type C, the
  1986-2019 revisions, every symmetry LM-63 allows) and `FellowIESTexture` bakes it into an omni or spot light's
  projector — a downlight's scallops, a wall-washer's throw. Lavapipe against the profiles' own intensities: within
  0.07-0.36 % of the peak on average, the lobes of asymmetric profiles where their planes put them. With FellowEngine
  on, a light's projector works without the light's shadow (stock reads it through a shadow matrix it fills only with
  the shadow).
- The IES lab (`benchmarks/tools/ies/`: synthetic profiles from formulas, the floor's check); the regression suite's
  scene `ies_lights`. The class reference's one error (decision 0455's setting named a member of the wrong class) fixed.

## Milestone 314 — the local virtual maps: the soft filter under TAA, the render thread (2026-12-04)

- Decision 0465: under a temporal filter the local maps' soft filter takes every other tap (decision 0410's setting, as
  the sun's map). Lavapipe with TAA against the 64-light reference: the lattice 1.28 → 1.25 levels, the fence
  1.67 → 1.79. Sharing the blocker search by pixel quads was tried and rejected (the fence speckled).
- Decision 0466: the scene cull's update of the local maps a third of what it was (lavapipe's CPU, an omni light among
  14 swaying people and 400 far boxes: 207-237 → 59-82 µs): resident pages as bits per row, a caster tested against
  each light's sphere before its faces, the tables read in place with a version and the range that changed — the
  renderer no longer copies and compares them. The same pictures.
- The spot/omni lab: `--taa`, `--halftaps`, `--crowd`, `--far`; with `--perf` the update and the render thread's time.

## Milestone 313 — contact shadows for omni and spot lights (2026-12-04)

- Decision 0464: `rendering/fellow/post/contact_shadows/local_lights` (off) gives every omni and spot light with
  shadows decision 0107's screen-space contact shadows: in the opaque colour pass, where the light's shadow leaves
  light, a march towards it against a copy of the depth pre-pass. Lavapipe: the regression scenes' feet darkened, no
  lit face shadowed by itself; RTX, the osteria at 1080p: +0.6 ms.
- The regression suite: a new group `contact_local` (`lights`, `soft_lights`, `spot_shadows`); the lab's `--contact`.

## Milestone 312 — the local virtual maps' cost on the GPU (2026-12-04)

- Decision 0463: the local virtual maps keep each page's static casters in a static layer of their own (a second pool,
  as the sun's map since milestone 256); a page under a dynamic caster is made again from it, with the dynamic casters
  alone drawn over. The colour passes no longer ask for their soft filter's pages with atomics — a fragment shader with
  side effects loses its early depth test, and the osteria's opaque pass shaded every hidden fragment (3.2 → 32 ms) —
  the marking pass marks them. The filter's texels are gathered; tables are uploaded by the range that changed; a light
  that moves every frame (the fire's) keeps the shadow atlas. RTX, the osteria inside at 1080p through the maps: 47.4 →
  11.1-12.4 ms (8.7-9.5 through the atlas); with the chandelier a point 8.8-9.5 (7.8-8.8). The same pictures on
  lavapipe but for a texel's rounding. New: `shadows/virtual/local_dynamic_region`; scene shader experiments 23-24.
- The spot/omni lab: `--orbit`, `--movelight`, `--region`, `--perf`.

## Milestone 311 — the local virtual maps' update follows what changes (2026-12-03)

- Decision 0462: the scene cull's update of the local virtual maps keeps counts as pages change, so a map at rest is not
  walked; casters are projected into the maps every frame only when dynamic; a table is uploaded only when it changed.
  Lavapipe's CPU: an omni light's six maps at rest 0.20-0.25 → 0.05 ms, a spot light's 0.05-0.08 → 0.02 ms, with a ball
  moving through the light 0.23-0.38 → 0.09-0.10 ms. The same pictures.

## Milestone 310 — sized lights' soft shadows through virtual maps (2026-12-03)

- Decision 0461: under `rendering/fellow/shadows/virtual/local_lights` (off) omni and spot lights with a size cast soft
  shadows through their virtual maps: PCSS in the map's tangent space, the blockers searched on a coarse mip against the
  receiver's plane, the penumbra filtered on the mip that fits it; the colour pass asks for the pages its filter misses.
  Against 64 points through the light's ball (lavapipe): a lattice under a sized spot light 4.04 → 1.51 levels off on
  average, a fence 9.78 → 2.29; decision 0457's scene 0.26 → 0.22 (omni), 1.10 → 0.89 (spot). Every shadowed local
  light of the showcase (the osteria's chandelier) can now use the maps.
- The regression suite: `vsm_local` takes `soft_lights`.

## Milestone 309 — omni lights' shadows through virtual maps (2026-12-03)

- Decision 0460: under `rendering/fellow/shadows/virtual/local_lights` (off) omni lights without a size get six virtual
  maps, one for each face of their cube (32 maps a view). Lavapipe, an omni light 3.2 m over thin casters, against the
  atlas at 8192 texels: the mean colour difference 13.9 → 3.9 (a lattice of 2 cm bars), 5.5 → 1.9 (a fence of 3 cm
  slats), no seam where shadows cross the faces. A two-texel box filter tried and rejected.
- The regression suite: `vsm_local/pos_cache`'s omni lights through their maps (blessed).

## Milestone 308 — spot lights' shadows through virtual maps (2026-12-03)

- Decision 0459: `rendering/fellow/shadows/virtual/local_lights` (off; with `local_pool_size`) — each shadowed spot
  light without a size gets a virtual shadow map of its own (8192 texels a side at mip 0 in pages of 128, six coarser
  mips): the pages the view's pixels look up are drawn when new or when a caster over them changes, and kept; the shadow
  atlas where a page is missing. Lavapipe, a fence of 3 cm slats and a lattice of 2 cm bars under a 50° spot light:
  the mean colour difference from the atlas at 8192 texels 15.9 → 1.8 and 12.4 → 2.3 (stock's 1024 texels smear them).
  The GPU time to measure on the RTX.
- The regression suite: `spot_shadows` (a hard spot light over thin casters) in `base`, and a group `vsm_local` with the
  option on (`spot_shadows`, `pos_cache`). `benchmarks/tools/spot_vsm/`: the lab.

## Milestone 307 — a sized light's terminator no longer cut (2026-12-03)

- Decision 0458: the backfacing skip of omni and spot lights takes the reach of decision 0456's sphere diffuse
  (N·L > −sin θ), not stock's (N·L + A > 0), which had cut the spline off: a hard terminator on round surfaces under
  every sized light. The picture now as without the skip; against 512 points through the light's ball (lavapipe) the
  largest error 50 → 21 levels with the light near.

## Milestone 306 — positional soft shadows without the receiver's own blockers (2026-12-03)

- Decision 0457: `rendering/fellow/shadows/positional_receiver_plane` (on) — the PCSS of sized omni and spot lights
  compares each blocker-search tap with the receiver's own plane too; where every blocker found is the receiver's own
  surface, lit without the filter. Lavapipe: an omni light's filter in 20 % of the PCSS calls instead of 76 %, the
  self-shadowing speckle of lit faces gone. The GPU time to measure on the RTX.

## Milestone 305 — sized lights' diffuse as a sphere's (2026-12-03)

- Decision 0456: `rendering/fellow/lights/sphere_light_diffuse` (on; changes the image) — an omni or spot light with a
  size lights diffuse as a sphere does (N·L above the horizon, Unreal's spline across it) in place of stock's size term
  added to N·L at every angle. Against 512 point lights through the light's ball (lavapipe): as bright as the reference
  (stock 0.8-3.5 % brighter everywhere), the error a third of stock's.

## Milestone 304 — the sphere lobe for clearcoat; the sun's disk measured (2026-12-03)

- Decision 0455: decision 0453's sphere-light lobe for the clearcoat of sized omni and spot lights too (on: energy within
  1-3 % of 256 point lights on the light's disk, stock 1.3-1.7 times); `rendering/fellow/lights/sun_disk_specular` (off),
  the sun's highlight as its disk's — at 2.5 degrees stock's error is small and a point light closer still.
- The regression suite: `soft_lights` with a glossy ball, a clearcoat ball and a soft-shadowed sun; a group `sun_disk`.

## Milestone 303 — sized lights' highlights as sphere lights; the osteria's chandelier sized (2026-12-03)

- Decision 0453: `rendering/fellow/lights/sphere_light_specular` (on; changes the image) — the highlight of an omni or
  spot light with a size as Unreal's sphere lights (the representative point; the distribution normalized for the light's
  disk), in place of stock's size term added to N·H, which spread a glossy surface's peak over the light's whole
  reflection. Against 256 point lights on the light's disk (lavapipe): glossy highlights' energy within 1-5 % (stock
  1.7-2.2 times), their error 8-13 times smaller.
- Decision 0454 (the showcase): the osteria's chandelier sized by default, 0.42 m (the ring's radius; a light's size is
  its radius) — soft shadows for 0.8-0.9 ms inside at 1080p on the RTX, the owner's choice.
- The regression suite: `soft_lights`' stock picture in a group of its own (`stock_soft`); `sphere_off` must match it.

## Milestone 302 — SDFGI's embedded probes' check a third of its cost (2026-12-03)

- Decision 0452: decision 0447's weights of SDFGI's probes inside solids written once per probe by the probe pass, in
  place of eight reads of the distance field at every pixel of the GI pass — on the RTX at 1080p the check costs
  0.02-0.03 ms of the GI pass instead of 0.07-0.09 (GI Lab 0.278 against 0.256 ms without it, GI Arcade 0.385 against
  0.353). The same pictures but a 5 × 3 block of `weather_gi` one level brighter: the old read indexed the cascades'
  textures by each pixel's cascade without `nonuniformEXT`.

## Milestone 301 — what a sized omni light costs, and two ways to cut it measured (2026-12-03)

- The osteria's chandelier given a size (soft shadows) costs 0.8-0.9 ms of the frame at 1080p on the RTX 5070 Ti laptop
  (8.77 → 9.58 ms inside); 41 runs of the inside view with it sized, none lost (decision 0436 is fixed).
- Decision 0450, an option, off: `rendering/fellow/shadows/positional_soft_half_taps_temporal` — under a temporal filter
  the PCSS filter of omni and spot lights takes every other tap, the odd or the even ones by the frame (decision 0410's
  for the sun): −0.06 ms in the osteria, the penumbrae a little grainier magnified.
- Decision 0451, rejected: the PCSS of sized omni and spot lights decided from the positional atlas's min/max pyramid,
  before and after the blocker search (an omni light's regions the paraboloid's boxes of its taps' cones). Exact, but
  stock's search finds a slanted receiver's own surface as blockers, so the filter still runs in three calls of four:
  +0.27 ms in the osteria. Removed.
- Decision 0449 amended: a visibility of FellowEngine's own for SDFGI's probes (the distance field marched from the
  point towards each probe) as good as the environment's occlusion in GI Lab (0.41 → 0.34 stops), worse in GI Arcade
  (0.33 → 0.36); removed. The floor's remaining excess by the window wall is parallax, which only the screen gather
  removes.
- The regression suite: `soft_lights` (two sized omni lights, paraboloids and a cube, and a sized spot light) in `base`
  and `stock` — FellowEngine's defaults leave stock's soft shadows of positional lights exact.

## Milestone 300 — milestone 299 on the RTX; SDFGI's room error traced to its probes' visibility (2026-12-03)

- Decision 0447 on the RTX 5070 Ti laptop (job m300a): GI Lab's room 0.54-0.57 → 0.41 stops off a pixel at 1280 × 720,
  GI Arcade 0.46 → 0.39, every room and arcade view better, as on lavapipe; 0.07-0.09 ms of the GI pass at 1080p.
- Decision 0448 on the RTX: no measurable GPU time (GI Arcade 1.922 / 1.947 ms a frame, GI Lab 1.680 / 1.680).
- Decision 0449, rejected: contact occlusion through SDFGI's distance field (darkens everything near anything: GI Lab's
  room 0.41 → 0.48, GI Arcade 0.33 → 0.52) and an ambient cube in place of the probes' spherical harmonics (the floor's
  excess light was not their ringing; GI Arcade 0.33 → 0.36), both removed. The environment's occlusion is what takes
  the excess away (GI Lab 0.41 → 0.35, its sealed box's leak an eighth) but costs GI Arcade a little (0.39 → 0.41) and
  0.07-0.10 ms: left to the environment.

## Milestone 299 — SDFGI's probes inside walls left out; a frame's writes made visible to the next (2026-12-02)

- Decision 0447: `rendering/fellow/sdfgi/skip_embedded_probes` (on, read at start-up): SDFGI's gather weighs a probe
  inside a solid (a wall, a ceiling, the ground) as the environment's occlusion weighs one that does not see the point.
  Its rays start the probe bias out, out of a thin solid either way: it lit GI Lab's floor and ceiling along the walls
  with the sunlit outside, and darkened GI Arcade's gallery. Against the path tracer GI Lab's room 0.54 → 0.41 stops off
  a pixel (bias +0.33 → +0.27), GI Arcade 0.39 → 0.33 (−0.34 → −0.26), every view as good or better. Tried and
  rejected: an embedded probe's rays traced from where they leave the solid, a probe's rays started no further out than
  its nearest surface.
- Decision 0448: `rendering/fellow/frame/graph_frame_barriers` (on): a resource written in an earlier frame and used
  again with the same writing usage (a depth or color attachment, a storage buffer or image) gets a memory barrier from
  that write at its first use from a stage it was not made visible to; stock's graph gave it only the earlier graph's
  stages. `graph_dump_check.py --from` found it in the RTX's dump (the depth buffer, the tonemapper's output) and in Fire
  Lab's frames on lavapipe (the depth pre-pass); with it none. About ten uses a frame, no extra barrier, the same
  pictures.
- No GPU this milestone (the owner's choice): everything measured on lavapipe in the cloud.

## Milestone 298 — the rain view's lost GPU found and fixed; the render graph's barriers probed (2026-12-02)

- Decision 0446: `rendering/fellow/frame/graph_indirect_barriers` (Any Read by default; Indirect Read, Off): the barrier
  before every group of the render graph with an indirect dispatch or draw takes any read in its destination. Decision
  0436's lost GPU (NVIDIA's Xid 13, `SKEDCHECK36_DEPENDENCE_COUNTER_UNDERFLOW`, in the brazier's storm view with a sized
  omni light) came from FellowGasVolume3D's chains of about 55 indirect dispatches (its sparse bricks) behind barriers
  that are right by Vulkan's rules: as is 8 of 20 runs lost or hung, the indirect read alone 1 of 8, any read 0 of 20;
  the frame's time unchanged within 1 %. Decision 0436 closed (FIXED).
- Decision 0445: `rendering/fellow/frame/graph_merge_usages` (on): a resource used two ways in one compute or draw list
  gets a usage covering both (a buffer the general one, a texture the writing one when both share a layout); stock's
  graph kept the first and dropped the second (the gas's brick mask, bound read-only and read-write in one list, was
  taken as only read). Frames unchanged on lavapipe.
- Decision 0442: `rendering/fellow/frame/present_image_semaphores` (on): the present thread presents on its swap chain
  image's own semaphore, passed on by an empty submission, as stock presents (the validation layer's
  `VUID-vkQueueSubmit-pSignalSemaphores-00067` in every run before). Not decision 0436's cause.
- Decision 0443: stock SSIL's storage images declared `rgba16f`, as their textures are (they were declared 16-bit UNORM:
  undefined loads and stores).
- Diagnostics (decision 0444): `debug/graph_barrier_probe` (with `_types`, `_label`, `_levels`) widens or adds the
  render graph's barriers by kind, frame, level, label or command type; `debug/graph_dump` (with `_after_idle`,
  `_following`, `_label`) prints graphs with their barriers and every command's resources;
  `benchmarks/tools/graph_dump_check.py` replays them by Vulkan's rules. Under the validation layers buffers are named
  after their creator's address. The gas's light, shadow, trace and composite passes carry debug labels.
- The Khronos validation layer built from source on the laptop (nothing installed); `climb_look.gd --setting=` takes
  text.
- Decisions 0437 and 0441 measured on the RTX: GI covers cost 0.12 ms at 1080p; SDFGI's probes at pi there as on
  lavapipe.

## Milestone 297 — SDFGI's probes at the scale of Godot's sky light (2026-12-01)

- Decision 0441: `rendering/fellow/sdfgi/exact_probe_light` (on, read at start-up). SDFGI's probes project their rays'
  light onto spherical harmonics over pi and turned them back into irradiance and radiance with 4 instead of pi: every
  probe 27 % (0.35 stops) too bright. Under the sky alone SDFGI lit open ground 0.29-0.42 stops above Godot's own sky
  ambient (now within 0.07); GI Lab's room 0.78 → 0.34 stops above sixteen path-traced bounces (0.11 with the
  environment's SDFGI occlusion), its first bounce 0.97 → 0.65 above one. What remains in the room is leaks from probes
  inside its sunlit walls and in its window. GI Arcade's gallery, dark from its voxelized curtains, loses the excess that
  had hidden it (SDFGI alone −0.29 → −0.64; under covers −0.16).
- Benchmark project: `--sun_sky_only=1` (the sun draws the physical sky and lights nothing).

## Milestone 296 — SDFGI the same on every driver; GI covers on the RTX's reference (2026-12-01)

- Decision 0440: `rendering/fellow/sdfgi/precise` (on, read at start-up): SDFGI's distance field in 16 bits
  (`R16_UNORM` where the device can store and filter it) and an unlit cell's anisotropy 0. Stock SDFGI's marches stop
  within a thousandth of a cell of a surface; Vulkan lets a driver filter an 8-bit texture at 8 bits, and lavapipe did,
  so a sun ray's first sample beside a sunlit wall rounded to a hit and the walls facing the sun stayed unlit in SDFGI's
  cells; unlit cells' 0 / 0 anisotropy was 1 on lavapipe, 0 on the RTX. Decision 0438's split (1.4-1.5 stops in rooms)
  is gone: lavapipe within 0.1 stops of the RTX in GI Lab, 0.16 in GI Arcade; 0438's rule withdrawn. On every driver
  stock SDFGI's first bounce in GI Lab's room is about twice the path tracer's; the screen gather is within 0.1.
- Diagnostics: `debug/sdfgi_dump_frame`, `debug/sdfgi_dump_frames` (SDFGI's state written after a probe update),
  `debug/sdfgi_load_frame` (replaced by a dump: one update of two drivers from the same data);
  `benchmarks/tools/sdfgi_dump_compare.py`.
- Decision 0437 on the RTX's reference (GI Arcade, 1280 × 720): under covers the gallery −0.15 stops and the shutters
  −0.25 (curtains voxelized −0.67 / −0.76, left out +0.76 / +0.90): the covers are the best of the three arms.
- Decision 0436: `lost_gpu_repro.gd` does not lose the RTX (5 of 5 runs); the laptop has no validation layer.

## Milestone 295 — cloud GI checked against the RTX; two invalid Vulkan uses in SDFGI (2026-11-30)

- The regression suite: `base/gi_cover` (FellowGICover3D's curtains in a sunlit gallery; the scene checks each cover's
  mask) and a new group, `sdfgi_gather` (the screen gather, first in the suite: `weather_gi`, `gi_cover`). `gi_cover` has
  a 1-level tolerance: about one run in five differs by 1 level in up to 1 % of its pixels — an order-dependent pass
  (lavapipe on one thread draws it the same every run), likely stock SDFGI's voxelization storing a shared cell's albedo
  from whichever fragment comes last.
- Decision 0438: lavapipe's path tracer and the RTX's agree image for image; the engine's GI does not inside — SDFGI's
  further bounces about 1.4 stops apart in a room (lavapipe too dark, the RTX too bright; stock code, as milestone 179
  found). Cloud GI numbers are trusted for the first bounce, outdoors and between arms; interiors' come from the RTX.
- Decision 0439: two invalid Vulkan uses in stock SDFGI, found by the validation layer with
  `showcase/tools/lost_gpu_repro.gd` (decision 0436's ingredients; no synchronization hazard): its probe pass's sky
  variant (`USE_RADIANCE_OCTMAP_ARRAY`, the name the shader tests) and its probe occlusion's optional `R4G4B4A4` view
  (a swizzled `B4G4R4A4` one where it cannot be sampled). The four SDFGI goldens blessed (1 level, under 1 % of pixels).
- FellowGICover3D: a class icon; the editor check covers it. `gi_arcade.gd --arcade_curtains_pair=1`.

## Milestone 294 — thin cloth in SDFGI (2026-11-30)

- Decision 0437: `FellowGICover3D` (`modules/fellow_world`), thin cloth as SDFGI sees it: a box around curtains, awnings
  or banners whose mid-plane carries a 64 × 64 coverage mask made from the meshes it holds. The cloth stays in SDFGI's
  cells; SDFGI's probe rays, its cells' shadow rays and the screen gather's rays that end on a cell inside the box take
  the cloth's light for the covered share where they cross the plane and go on past the cloth for the rest. Without a
  cover every pass is as before (the covers' buffer bound with a count of 0).
- GI Arcade on lavapipe against the path tracer (`gi_arcade.gd --arcade_cover=1`): the gallery and the shutters 1.6-1.9
  stops too dark with the curtains voxelized, 0.6-0.8 under covers; the four cameras 0.89 → 0.38 stops off a pixel with
  the screen gather, 0.96 → 0.45 with SDFGI alone. The RTX's reference at 1280 × 720 is still to come.
- The editor: the cover's box and mid-plane with size handles; the FellowEngine menu's Add GI Cover.

## Milestone 293 — the osteria's arches; the rain view's lost GPU narrowed (2026-11-30)

- Decision 0435: the thin dark arches on the osteria's walls were CasaRosa's own side and back openings (arched windows,
  a back door), their glass 0.1 m inside the room's walls and their reveals through the plaster — not light. The
  building's mesh copy has every vertex inside the room moved behind the nearest wall: gone, the rest the same.
- Decision 0436 (open): the brazier's rain view lost the GPU (NVIDIA's Xid 13,
  `SKEDCHECK36_DEPENDENCE_COUNTER_UNDERFLOW`, then a reset) only with the osteria's chandelier light sized (soft omni
  shadows) — none of 54 runs with it a point. Sized again: 15 of 40 runs lost or hung, 30 of 93 with any one of five
  features on the light's path, of the rain's parts, the clouds or the osteria fire's smoke off; none of 14 with
  FellowEngine's renderer off, of 13 with the gas volumes' rendering off, of 12 with the brazier's smoke hidden, of 14
  in clear weather. The showcase's lights stay points. `benchmarks/tools/repeat_runs.py`: runs a command many times,
  arms interleaved, under a timeout, and sorts the runs; `climb_look.gd --rain_set=`.

## Milestone 292 — the screen gather in outdoor shade: a screen trace before the field (2026-11-30)

- Decision 0434: the gather's light in outdoor shade (Bistro's street, GI Arcade's gallery) is half a stop to a stop
  too dark against the path tracer, mostly in its first bounce. SDFGI's bounce feedback is not the cause (more of it
  lights GI Lab's sealed room); the field's surface bias is part of it (it closes gaps narrower than two cells — less
  bias opens them and leaks through thin walls). `rendering/fellow/sdfgi/screen_gather_screen_trace` (1.5 m, on with the
  SDF gather) marches each probe ray's first metres through the depth buffer before the field: 0.35 → 0.34 stops off a
  pixel (the first bounce 0.35 → 0.32), 16 of 22 cameras better, no leak of its own, no measurable GPU time. The
  gallery and the darkest street stay dark.

## Milestone 291 — the screen gather's contact detail, measured and rejected (2026-11-30)

- Decision 0433: `rendering/fellow/sdfgi/screen_gather_contact` (off) multiplies each pixel's gathered light by the
  hemisphere the depth buffer leaves open within `screen_gather_contact_reach` (0.3 m; GTAO's integral) — what the
  screen probes, started off their surface and interpolated over tiles, cannot have. Against the path tracer (GI Lab,
  GI Arcade, Sponza, Bistro, 22 cameras) it moves the light away from the truth: 0.37 stops off a pixel against the
  gather's 0.35, +0.6 ms at 1080p; SSAO and SSIL on top of the gather do the same (0.37, 0.38). Rejected, left in off.

## Milestone 290 — the showcase looked at on the RTX: Giulia's gown, the brazier, the osteria; a crash fixed (2026-11-30)

- Decision 0430: Giulia's gown (MakeHuman's, its weights fitted from the legs under it) parted over the leading leg as
  she walked — the thigh and the boot through it — and its hanging sleeves swung out at the hips. `FellowPerson`
  rewrites the gown's skin weights once per mesh: below the hips each side follows its thigh (the shins more towards
  the hem), the middle blended over 12 cm, the sleeves' drapes hanging partly from the chest. Closed in every phase of
  the walk from the front and the side (`person_look.gd --skirt=0` for the old weights).
- Decision 0431: the square's brazier grew, as its logs caught, into a column of pale flame two to three metres tall
  under a large white cloud (followed over 16-44 s: its usual state, not decision 0413's passing flare). A smaller gas
  box (its cells 5.7 cm instead of 9.8), less fuel from the emitter and the logs, thinner shorter-lived smoke, half the
  turbulence: flames about half a metre that lick, a faint plume by day; the same GPU time. Its fire light raised to
  match (1.6). Tools: `--burn_set_brazier=`, vectors in `--gas_set_<kind>=`.
- Decision 0432: the persistent instance data (decision 0022) crashed when a frame wrote more entries than its list
  holds (an instance paired with a soft-shadowed light is made again, its surfaces written once more): an overflowing
  list now makes the regions catching up from it take every valid entry. Found giving the osteria's chandelier light a
  size, whose four rods and ring threw dark wedges and bands over the walls; the chandelier now casts no shadow (soft
  shadows cost 1-2 ms there).

## Milestone 289 — the strands' dense tiles shared (2026-11-30)

- Decision 0429: a strand tile with more than `rendering/fellow/strands/tile_chunk` (2048) segments is rasterized by a
  workgroup a chunk, the chunks' shared-memory results merged with atomics (an indirect dispatch sized by the bins'
  scan): the same picture; four heads seen as a group 2.5 → 2.14 ms of frame (the ribbons 1.88), close up unchanged
  (2.8). Binning four segments an invocation was tried and rejected (slower).

## Milestone 288 — the strands on the RTX, rasterized a tile at a time (2026-11-30)

- Decision 0428: the strand rasterizer's GPU time measured at last (RTX 5070 Ti laptop, 1080p): four heads of 10 000
  strands close up 5.8-6.2 ms of frame against the ribbons' 2.0, nearly all of it the accumulation's global atomic sums.
  Each strand point is now placed, lit and moved once (a points pass), and `rendering/fellow/strands/tiled` (on) bins
  the segments into 16 × 16 pixel tiles that a workgroup each rasterizes in shared memory and writes out once: the same
  picture bit for bit, the strand passes close up 2.0 ms instead of 5.2 (the frame 2.7 ms). The passes' own
  timestamps with `profiling/pass_timestamps`. Each pixel's light from its nearest strand alone was tried and rejected
  (blotchy). The ribbons and the grass meshes stay the defaults (the strands 1.3-1.35 times their frame).

## Milestone 287 — the hair's light calibrated (2026-11-30)

- Decision 0427: FellowHair3D (ribbons and strands) measured against a matte surface of its colour under one light
  (`bench/hair_light_check.gd`): it was 3.3 times as bright lit from the front and 7.8 from the side (its white lobe
  about five times a fibre's surface reflection, its coloured lobe twice the diffuse light), and half the light from
  behind came through whatever shadowed it. The lobes are now a fifth and a quarter of what they were (1.1 and 2.4
  times the matte surface), the light from behind shadowed and attenuated as the light on it. Every FellowHair3D's look
  changes (browner, less sheen); the goldens `hair` and `hair_strands` are blessed.

## Milestone 286 — the people's hair guides traced again (2026-11-29)

- Decision 0426: the tracer of the showcase people's strand guides (`tools/fellow_characters/hair_guides.py`) fits the
  head's sphere to the scalp (the head bone's estimate stood 3 cm above Giulia's crown: every guide on top ended at its
  first step), traces each guide both ways and keeps the lower end, steers a ponytail's guides into its tie and on down
  its tail (they ran down the nape), roots them evenly and lays them 1-3 mm above the hair's surface (under it, the
  cards hid them); `hair_guides_glb.py` traces them from a person's `.glb` alone, without Blender.
- `FellowHair3D.hold_distance` (0: off): a guide's points lying on the head move with it; only what hangs from it
  swings. The showcase's `FellowPerson.strand_rasterized` draws the people's strands with the strand rasterizer over
  their cards cut by their alpha; the strands stay off (patchier than the painted cards, 3-4 times lighter).
- `person_look.gd` on lavapipe wants `--fixed-fps 60` (at the renderer's pace the clouds' shadows moved tens of metres
  between pictures).

## Milestone 285 — the showcase's walls under Compatibility (2026-11-29)

- Decision 0425: the showcase's façade shader no longer calls `textureQueryLod()` under the Compatibility renderer
  (high-end only: the walls had failed to compile there); every showcase shader compiles under all three renderers.

## Milestone 284 — the strands indoors (2026-11-29)

- Decision 0424: the strands' ambient light from SDFGI's probes where its cascades reach (the environment's elsewhere),
  as the scene shader's forward GI lights a transparent surface: hair in a room takes the room's bounced light, within
  1-4 levels of the ribbons on lavapipe.

## Milestone 283 — the blades in the gusts (2026-11-29)

- Decision 0423: the grass's blades bend and sway in FellowEngine's wind as the plants of a `fellow_wind` material do —
  the gust at each tuft's place, the bend from the speed's square (`FellowTerrainFoliage.strand_bend`, as `WIND_BEND`),
  a sway at the blade's frequency — so gusts roll over blades and meshes alike. `strand_sway` (milestone 282) is gone.

## Milestone 282 — grass blades from the strand rasterizer (2026-11-29)

- Decision 0422: `FellowTerrainFoliage.strand_range` — near the camera each instance of a foliage kind is a tuft of
  grass blades made on the GPU (roots in a disc, curved, leaning, swaying in the scene's wind) and drawn by the hair's
  strand rasterizer with their coverage; the meshes come in, dithered, over the range's last fifth and cast the shadows
  within it. `terrain_check.gd --grass_strands=20` on lavapipe: tufts of thin blades instead of the meshes.
- `bench/strands_bench.gd`: the strands' cost against the ribbons and the meshes in one process, alternating (hair close
  and as a group, a meadow; `--passes=1` the renderer's passes) — for the RTX, which has not measured milestones
  278-282 yet.

## Milestones 280-281 — the strands in the depth buffer and in the fog (2026-11-29)

- Decision 0420: the strands write their nearest depth where they cover half a pixel or more — smoke, glass and
  particles behind the hair no longer drawn over it, TAA's nearest-depth motion and the depth of field take the hair.
  Thin edges against a transparent surface behind them show what was there before it (a fringe).
- Decision 0421: the strands fogged as the scene shader fogs a surface (the environment's fog, the volumetric fog):
  within 0.3-2.4 levels of the ribbons' means in fog on lavapipe.

## Milestone 279 — the strands under lamps (2026-11-29)

- Decision 0419: the hair's strands (decision 0418) lit by omni and spot lights as well — the first eight whose range
  reaches each hair, attenuated as the scene shader's, with their shadow maps and the hair's deep opacity: under a lamp
  (and with a board's shadow over half the head) within 1-5 levels of the ribbons' means on lavapipe.

## Milestone 278 — a strand rasterizer for the hair (2026-11-29)

- Decision 0418: `FellowHair3D.render_mode` `RENDER_MODE_STRANDS` — the strands drawn by a compute rasterizer
  (`FellowStrands`) as lines of their true width: each segment's coverage in each pixel added up as optical depth, its
  light averaged with the nearest strands weighing most, composited over the opaque surfaces with the strands' own
  motion vectors; lit as the ribbons' material by every directional light (shadow maps, the virtual shadow map, the
  hair's deep opacity) and the sky. Thin, dense hair without the ribbons' dither noise (`hair_check.gd` on lavapipe);
  the ribbons stay the default and cast the shadows. Not yet: omni and spot lights on the strands, the GPU's time.

## Milestone 277 — the mobile renderer compiles the people again (2026-11-29)

- Decision 0417: the mobile shader no longer defines `LIGHT_TRANSMITTANCE_USED` — a material with subsurface
  transmittance (the showcase's people's skin) had failed to compile there (the light functions took the transmittance,
  the mobile calls left it out). The showcase under Mobile: no errors.

## Milestone 276 — the prediction's maps moved, not copied (2026-11-29)

- Decision 0416: the virtual shadow map's per-frame maps (the casters seen, the dynamic casters' boxes) reserved and
  moved into its state instead of copied each frame — the same result; on the RTX within the runs' spread.

## Milestone 275 — two looks before the morning (2026-11-29)

- The stone's white flecks under the moon are diffuse (the moon's specular at 0 and the roughness limiter off leave
  them): the relief's tops turned to the low moon — the art's to soften. `--night_set=spec:<v>` for the tools.
- `fellow_agent.py check` over the showcase with the night's last build: its 43 scripts without errors. Ten minutes of
  the weather and five of the night on the RTX: no errors.

## Milestone 274 — the off-screen casters tried (2026-11-29)

- Decision 0415 (REJECT, taken out): decision 0412's prediction for the dynamic casters out of the view whose shadows
  may fall in it (their boxes drawn out 20 m along the light meeting the frustum) — 12 more pages a frame in the orbit
  (its shadow passes +0.15-0.23 ms) for nothing seen on the square turned away and back.

## Milestone 273 — micro-shadows from the lamps too (2026-11-29)

- Decision 0414's micro-shadows for the omni and spot lights too (Forward+): at night the lamps' light on the showcase's
  stone dark in its joints as the moon's; the opaque pass the same on the RTX (inside the osteria, the square at night).

## Milestone 272 — micro-shadows (2026-11-29)

- Decision 0414 (`shading/micro_shadows`, off; the showcase on): a material's AO shadows the directional lights' light
  it takes at grazing angles, saturate(|N.L| + 2 AO² − 1) (the micro-shadowing of "The Technical Art of Uncharted 4").
  The showcase's ashlar joints and setts' gaps go dark under a grazing sun or moon instead of staying lit where their
  normals face it (`docs/showcase/micro_shadows_m272.jpg`); the opaque pass the same on the RTX.

## Milestone 271 — the night's leak at exit; the brazier tried (2026-11-29)

- The showcase's crowd breaks its groups' cycles (`mates`, `glance_at`) when it is deleted: the people's dictionaries
  had outlived the scene, and after a night or rain the osteria's shelter places they held (a Transform3D each) were
  left in Godot's variant pools ("Pages in use exist at exit in PagedAllocator", since milestone 242). The night, the
  rain and the day now end clean on the RTX.
- Decision 0413 (REJECT): the brazier's soot, smoke density and dissipation, and fuel varied on the RTX — none clearly
  better than as it is. `--emit_set_brazier=fuel:<n>` now sets the base fuel the rain and the restocking work from.

## Milestone 270 — a view turned back to: its shadows from its first frame (2026-11-29)

- Decision 0412 (`shadows/virtual/predict_dynamic`, `shadows/virtual/complete_static_pages`, both on with the virtual
  shadow map). Decision 0405's pages no pixel asks for hold the static casters alone; in the first frames of a view
  turned back to (lavapipe, before the pixels' requests came back) a swinging caster's shadow was missing and the soft
  shadows took every static penumbra from a coarser level. Now the dynamic casters the camera has seen for fewer than
  4 frames (every one in the 4 frames after a cut) ask for the pages under them on their depths' levels in the frame,
  and a static page is marked static-only only while a dynamic caster is over it. The first frame now as with the
  pages kept whole (sharp: 6 928 → 1 pixel differing). RTX: 0.2-2.8 pages a frame predicted, 0.8-3 more drawn, the
  map's CPU update +0.03-0.12 ms, the GPU's passes and the wall clock the same. The first version, every dynamic
  caster in view, drew 740-790 pages a frame instead of 110-170 and was changed.
- The showcase's square turned away for a second and back: in the first frame back the woman in the long dress and
  PalazzoOcra's banners cast no shadow before, as never turned away now (`docs/showcase/vsm_return_m270.jpg`).
- `vsm_look.gd`: `--settle_last` (the last view's frames: a view turned back to, its first frames); `climb_look.gd`:
  `--look_away=<frames>` (a still view turned the other way before the saved frames).
- `shadows_virtual_predicted_casters`, `_predicted_pages` in `RenderingServer.fellow_get_stats()`.

## Milestone 269 — two trials, and the night's work measured at once (2026-11-29)

- Decision 0410's Rejected: every other blocker-search tap as well under TAA — 0.08-0.16 ms, but grainier penumbrae.
- Decision 0411 (REJECT): the clouds' fine steps twice as long deep in a cloud — the clouds' pass the same (the cost is
  in the thin cloud's samples); taken out.
- The night's work at once on the RTX (milestone 262's binary against this one, the same showcase, three rounds): the
  wall clock's frame −1.1 to −1.3 ms on the square by day, −0.9 to −1.0 ms at the hay cart, −1.3 to −1.5 ms in its
  orbit, −0.8 to −0.9 ms inside the osteria, −1.2 to −1.9 ms in the demo. A larger virtual shadow map pool (6 144 or
  8 192) made no measurable difference at 1080p or 1440p.

## Milestone 268 — the soft shadows' filter under a temporal filter (2026-11-29)

- Decision 0410 (`shadows/virtual/soft_half_taps_temporal` on, with the map's soft shadows). Where the view has TAA, FSR
  2/3 or MetalFX's temporal upscaler the soft shadows' filter takes every other tap of its kernel (its rotation turns
  every frame; the frames between fill in the rest): the penumbrae's grain differs pixel by pixel, their look the same.
  On the RTX the square's opaque pass −0.2 ms, the orbit's −0.35 ms.

## Milestone 267 — the smoke's ambient light bounced from the ground (2026-11-29)

- Decision 0409 (`fluid/gas_ambient_bounce`, off; the showcase on). Decision 0408's open point: in a building's shade
  the gas was lit by the sky alone while the walls round it had SDFGI's bounce. Now the light from below is at least
  the sunlit ground's, and the ambient light is scattered on inside the smoke as the sun's is: the showcase's chimneys
  need twice the sky's light instead of six times for a pale wisp (`docs/showcase/smoke_bounce_m267.jpg`).

## Milestone 266 — the showcase's chimney smoke and its pressure solve (2026-11-29)

- Decision 0408 (the showcase's settings). The square's right-hand chimney puffed dark two-lobed plumes against the sky:
  in the bell tower's shade the gas takes the sky's light alone (no bounce from the sunlit roofs, no multiple
  scattering of it). Its `ambient_strength` 6 makes it a pale wisp (`docs/showcase/chimney_m266.jpg`). The gas steps'
  passes timed: the pressure solve was two thirds of them; the brazier and the chimneys now solve it with one V-cycle
  (their flames and smoke the same in kind): on the RTX the square's gas steps 2.07-2.09 → 1.47-1.52 ms, its frame
  0.4-0.6 ms shorter.

## Milestone 265 — gas no view sees stepped less often (2026-11-29)

- Decision 0407 (`FellowGasVolume3D.unseen_step_interval`, 1 by default). Profiled on the RTX, the showcase's gas steps
  were its second-largest cost after the opaque pass, and much of it was the osteria's fire burning inside its room,
  unseen from the square and the hay cart (`sleep_offscreen` looks at the frustum only; the room is in it, behind
  walls). The gas trace pass now reads back which volumes a view's ray reached in front of the scene's depth; a volume
  unseen for a quarter of a second is stepped one tick in N, by the ticks' time — its light still flickering, its
  sound and burning objects going. The showcase's fire and brazier step one in 3 when unseen, its chimneys one in 4: the
  gas steps 2.2-2.9 → 1.4-2.1 ms, the wall clock's frame about 0.2-1.0 ms shorter (the square 13.2-13.7 →
  12.1-12.9 ms). `climb_look.gd` lists the volumes awake and unseen, prints the wall clock's frame, and takes
  `--gas_set`.

## Milestone 264 — casters under a texel left off the shadow map's level (2026-11-29)

- Decision 0406 (`shadows/virtual/min_caster_texels` 1, with the map). Most of the map's static layers drawn a frame
  were coarse pages (64 m and more) drawn again because a small caster had settled or moved — a landed bird, a set-down
  prop — each drawing every static caster over the page. A caster whose shadow spans less than a texel of a level is no
  longer drawn on it, nor do its changes draw that level's pages again. On the RTX the static draws halve (the square
  198 → 101 a frame), the shadow passes 0.11-0.23 ms less in every view; the pictures the same.

## Milestone 263 — the shadow pages no pixel asks for any more (2026-11-29)

- Decision 0405 (`shadows/virtual/unasked_static` on, with the map). The map's drawn pages taken apart (new
  statistics): nearly all are pages made again for the people over them, and a moving camera multiplied those of the
  finest levels — pages kept resident after their pixels had gone, made again every frame for a person no pixel there
  looked at. Such a page now holds the static casters alone, as the near band's do, until a pixel asks for it again. On
  the RTX the hay cart's orbit draws 404 → 169 pages a frame (its shadow passes 2.65-2.77 → 2.38-2.44 ms), the demo
  499 → 144 (1.17-1.26 → 1.05-1.07 ms); the pictures the same.
- Decision 0404 (REJECT): distant moving casters' pages made again one frame in 2 or 4 — no frame faster (their pages
  are few); taken out.

## Milestone 262 — transparent surfaces ask for their shadow pages (2026-11-29)

- Decision 0403 (`shadows/virtual/mark_transparent` on, with the map). The map's pages were asked for by the depth
  pre-pass alone, which holds no glass, water or blended hair: a transparent surface took the pages others had asked
  for, else the near band's static ones — a moving caster's shadow missing on it. The transparent pass now marks the
  pages its pixels look up, into the same requests, read back after it. In the lab a swaying box's shadow on a glass
  shelf whose light column is out of sight: whole with the marks, only its edge without. RTX: the transparent pass
  +0.06 ms; the showcase's pictures the same (its glass and water lie over surfaces that ask for their pages).

## Milestone 261 — the hair's shading tried (2026-11-29)

- Decision 0402 (REJECT). Two shaders over the people's painted hair shell on the RTX: Kajiya and Kay's strands with
  two shifted highlights (white blotches where the flow maps turn) and an outline frayed into strands (a translucent
  grey fringe). Both worse than decision 0386's band; taken out. `person_look.gd --view=hair` stays.

## Milestone 260 — the near band: no cascades while the camera turns (2026-11-29)

- Decision 0401 (`shadows/virtual/near_band_ratio` 8, `shadows/virtual/near_band_levels` 5, with the map replacing the
  cascades). Decision 0399 drew the sun's cascades again whenever the camera turned (the new pixels' pages arrive a few
  frames late). The five levels under the coarse ones now keep a square around the camera resident, as far as a pixel
  may borrow its shadow from them meanwhile (their texel at most eight times the pixel's; static casters only where no
  pixel asks for a page): a turn finds its pages there, and the cascades stay undrawn while the camera turns — one
  frame after a 180° turn the same picture as with the cascades standing in. RTX, the camera orbiting the hay cart at
  90°/s: GPU 12.82-14.08 → 11.90-12.63 ms, the shadow passes 3.79-4.18 → 2.56-2.78 ms; nothing at rest.

## Milestone 259 — the virtual shadow map's soft shadows (2026-11-29)

- Decision 0400 (`shadows/virtual/soft` on, `shadows/virtual/soft_search_distance` 20 m, with the map). The map's
  shadows were as sharp as its texel at every distance; the cascades it replaced were soft from the sun's angular size.
  Now a PCSS of its own: a blocker search on a coarser level (shared by pixel quads), a parallel light's penumbra from
  the blockers' height over the receiver, the filter on the level that fits it — sharp where a caster touches the
  ground, wider as it rises (the cascades blur everything alike). On the RTX the opaque pass +0.85 ms over the sharp map
  (the cascades' PCSS cost about as much). `vsm_look.gd` gets the sun's size and blur, TAA, a mast and a raised board,
  and turns the showcase's clouds off (their shadows drift with the wall clock: a view's pictures differed between runs).

## Milestone 258 — the virtual shadow map stands in for the cascades (2026-11-28)

- Decision 0399 (`shadows/virtual/coarse_texel_size` 0.5 m, `shadows/virtual/replace_cascades` on, with the map). The
  map's coarse levels keep every page within the shadow's max distance resident (static casters only), and the sun's
  cascades are neither culled nor drawn while every coarse page is resident and the camera is still (within 2° and
  0.5 m over 4 frames: after a turn or a cut the new pixels' pages arrive a few frames late, and the cascades shade
  them meanwhile). The volumetric fog and the gas volumes' smoke read the map's pages too. The same pictures; on the
  RTX the square by day GPU 9.80 → 8.75-8.90 ms (9.95 ms without the map: the map now costs less than the cascades
  alone), the demo 8.27 → 7.26 ms.
- The showcase turns the virtual shadow map on; its osteria gets a shadow-only slab behind its front (the millimetre
  gaps decision 0396 found).

## Milestone 257 — the clouds (2026-11-28)

- Decision 0398 (`post/clouds/domes`, on with the realism). The owner: the clouds look poor. On the RTX they stood as
  their footprints extruded — walls 0.66 km high at their rims, flat tops, towers over narrow footprints — fluted by
  vertical streaks (the weather field's finer octaves the same at every height). Now each cloud is a dome over its
  footprint, its top rising from the rim, the shape noise thresholded Schneider's way so that the domes' thin parts
  keep only its crests (bulges); the finer octaves vary with height, the cauliflower and turbulence lighter (no foam
  at 1080p). The clouds' pass on the RTX +0.1-0.18 ms. `post/clouds/light_color` multiplies the clouds' light; the
  rooftops' night lights them by a brighter, bluer moon (they had been dark grey smoke over the navy sky).
  `docs/showcase/clouds_m257.jpg`.

## Milestone 256 — virtual shadows on the RTX; SDFGI follows the scene (2026-11-28)

- Decision 0396 on the RTX: milestone 255's map drew every page a person walked over whole (147 of 170 pages a frame
  on the square, GPU 9.2 → 10.9 ms). Each page now keeps its static casters' layer apart (a second 64 MB pool): the page
  read is the static layer copied with the dynamic casters drawn over it. The square by day: GPU 9.20-9.28 →
  8.81-8.98 ms, the render thread +0.6 ms; the demo the same GPU time, p95 9.6 → 10.3 ms.
- Decision 0397 (`sdfgi/follow_changes`, off). SDFGI's cascades voxelized again where the static GI geometry changed
  after they were made — moved, added, removed, its material changed, a material's parameter values changed in place
  (the windows lit at night, which stock SDFGI never sees) — once the change has stayed put for 30 frames, one cascade
  every 8 frames, the probes keeping their history; an instance changing too often quiet for 30 s, particles and
  instances under a metre left out. On lavapipe: the windows lit at night warm the facades and the ground round them, the day's bounce
  no longer kept on the walls at night. On the RTX: 4 cascades voxelized again when the night has fallen, none at
  rest, the frame times within the noise (a first version, logging the square's landing birds, had added 3.5 ms to
  the p95).

## Milestone 255 — virtual shadow maps for the sun (2026-11-28)

- Decision 0396 (`shadows/virtual/enabled`, off). The sun's shadow as Unreal keeps it: clipmap levels of 128 × 128 texel
  pages around the camera, from 2 mm texels to 4 m, of which only the pages the view's pixels look up are allocated
  (the depth pre-pass marks them on the GPU, read back) and drawn — when allocated, when a static caster over them
  changed, every frame under a dynamic caster — and kept otherwise; heights towards the light in a 64 MB pool
  (`imageAtomicMax` from shadow passes of up to 16 × 16 pages through the batched shadow lists). The colour passes take
  the finest level with the pages, then the cascades. On lavapipe: a fence's 5 cm slats, a shutter's louvres and a
  neighbour's roofline sharp where the cascades smear them; at rest no page drawn; pages kept against drawn every
  frame the same pixels (but 20 at a box's foot); the scene cull's part 0.13-0.29 ms with 10 000 instances. Not
  measured on a GPU yet.

## Milestone 254 — the game's window and the mouse (2026-11-28)

- Decision 0395 (Windows). A game started behind another window (its launcher closed before the window was up, so
  Windows did not give it the focus) had its captured mouse clipped to it anyway: the cursor trapped over a window
  without the focus. A captured or confined mouse now takes the cursor only while one of the game's windows is in
  front (Windows asked which window is in front, once a frame while waiting: a window refused the foreground is still
  activated within its thread), and takes it when the window comes to the front; losing the focus lets go of the clip.
  The showcase's launcher waits for the game's window to be shown and hands it the focus before closing.

## Milestone 253 — the people in period clothes (2026-11-28)

- Decision 0394 (the showcase). The owner: modern people in a town of an Assassin's Creed kind look very bad. The
  seven people dressed for a Tuscan town of the 15th century from MakeHuman's community packs (CC0 and CC BY,
  `tools/fellow_characters/CREDITS.md`): tunics over hose and boots, a long gown, a blouse with a full skirt and an
  apron, a friar's habit, a tunic over a skirt, a labourer's tunic with a sash. Modern prints replaced by a plain woven
  cloth (`make_characters.py`, `PLAIN_CLOTH`), each garment dyed from the period's dyes (`FellowPerson.PERIOD_DYES`:
  madder, woad, weld, walnut, russet, green, black, undyed wool; linen undyed or bleached); garments worn over others
  layered (`layer_clothes`: the hidden one drawn in under the outer, a blouse tucked under the waistband). And the
  people's shoulders at rest: their clavicles were turned to the mannequin's (which rise 9 degrees where MPFB's fall
  6-10), so everyone stood shrugged by about 5 cm; they keep their own now (`FellowPerson.LIMB_TAILS`). On the RTX
  the square with its people 9.69 ms GPU, 3.31 ms render thread: the new clothes +0.18 ms of the render thread.

## RTX measurements of milestones 241-251 (2026-11-28)

- The materials' layers over a 1440p screen: sheen +0.13 ms (with its texture +0.27), iridescence +0.29, anisotropy
  +0.29, clear coat +0.45 (decisions 0383, 0390, 0392). The square's 61 people after 247: render thread +1.42 ms (was
  +1.65), their shadow draws −43 % (0389); the skin's occlusion and relief nothing measurable (0391). The sun's depth
  fit +0.21-0.25 ms GPU for frames within 38-51 dB: off in the showcase (0388).

## Milestone 252 — glTF's diffuse transmission (2026-11-28)

- Decision 0393's addendum (with `shading/gltf_material_extensions`). `KHR_materials_diffuse_transmission` read as
  BaseMaterial3D's backlight: a teacup's porcelain and a plant's leaves lit through from behind. Also decision 0386's
  second addendum: a Kajiya-Kay shader for the people's hair tried and rejected; and decision 0390's addendum: imported
  coats as rough as glTF's (Godot's coat roughness past its inspector's 1, which the shaders allow).

## Milestone 251 — glTF's glass (2026-11-28)

- Decision 0393 (with `shading/gltf_material_extensions`, off). `KHR_materials_transmission` and
  `KHR_materials_volume` read: glass as BaseMaterial3D's refraction tinted by its albedo (`refraction_tint`, new, off),
  a volume bent by its IOR and absorbing along its thickness (Beer-Lambert in world units; a thickness texture baked
  into the albedo). ToyCar's windows, the candle-holder's glass and the amber dragon as in Khronos' references.

## Milestone 250 — Iridescence (2026-11-28)

- Decision 0392. A thin film over a surface (soap, oil, tempered metal, shells, pearl): `IRIDESCENCE`,
  `IRIDESCENCE_IOR`, `IRIDESCENCE_THICKNESS` in Forward+'s `fragment()`, BaseMaterial3D's Iridescence group, glTF's
  `KHR_materials_iridescence` read and written with decision 0390's setting. Its colours change with the angle and the
  film's thickness (Belcour and Barla's model, as glTF's reference viewer evaluates it). Materials without it compile as
  before; the regression suite is exact.
- Decision 0386's addendum: hair cards made from the traced guides tried and rejected (not better than the painted
  shell at 0.6 m).

## Milestone 249 — The people's skin: its crevices and micro-relief (2026-11-28)

- Decision 0391 (showcase). Each person's ambient occlusion baked into its body's UV layout with Cycles (the eye
  sockets, nostrils, the mouth's corners, ears, between the fingers: what the screen's occlusion misses at a person's
  scale) and the skin's micro-relief — pores and fine furrows as a tiling normal map on a second UV map of one density,
  masked by region. The skin less like plastic: its highlights broken close up, its crevices shaded.

## Milestone 248 — glTF's material extensions (2026-11-28)

- Decision 0390 (`shading/gltf_material_extensions`, off). glTF files are read and written with `KHR_materials_sheen`,
  `KHR_materials_clearcoat`, `KHR_materials_anisotropy`, `KHR_materials_ior` and `KHR_materials_specular`, within what
  BaseMaterial3D can show; files requiring them load. BaseMaterial3D gets `sheen_texture`. Khronos' sample assets
  follow their references (velvet, cloth, coats, brushed metal); export and load again keep the values.

## Milestone 247 — The people's small parts (2026-11-27)

- Decision 0389 (showcase). A person is nine meshes, five of them small (eyes, eyebrows, eyelashes, teeth, tongue):
  the eyes, brows, teeth and tongue cast no shadow, the mouth's parts are not drawn beyond 8 m, the brows and lashes
  beyond 30 m. Seven people side by side: 175 → 127 draw calls a frame; the image unchanged within the look tool's
  noise.

## Milestone 246 — The sun's cascades fitted to what the view shows (2026-11-27)

- Decision 0388, `shadows/directional_depth_fit` (off). The directional light's four cascades span the depths the view
  actually shows (the depth pre-pass reduced on the GPU and read back; held over recent frames; widened by the
  camera's movement; stock after a cut) instead of the near plane to the shadow's max distance: in a courtyard or
  looking down the shadows are much sharper (25.5 → 29.2 dB and 29.8 → 33.0 dB against a 16384 atlas). Godot's light
  culler is given the same slices (with the stock ones it dropped the far cascades' casters).

## Milestone 245 — The people's own faces (2026-11-27)

- Decision 0387 (showcase). Each person's face shaped by MakeHuman's face modifiers (`people.json`'s `face_shape`:
  nose, lips, cheekbones, jaw, ears, the head's shape) and a little seeded asymmetry (`face_asym`), applied before the
  eyebrows, eyes, hair and clothes are fitted: the crowd no longer shares one averaged face. The hair's highlights
  (0386) left off curly hair and toned down. On the RTX the people with 243-244's materials cost what they did
  (+0.3-0.4 ms GPU).

## Milestone 244 — The hair's highlights across its strands; strands traced from it (2026-11-27)

- Decision 0386. The people's hair shines in a band across its painted strands: each hairstyle's flow map (the
  direction across its strands, from its texture's structure tensor: `make_skin_maps.py --hair`) drives
  BaseMaterial3D's anisotropy. `FellowHair3D.guide_shapes` and `guide_shape_points`: a hairstyle's guides given
  (resampled; each strand between the two guides nearest along their length); `tools/fellow_characters/hair_guides.py`
  traces them from a MakeHuman hair (`<name>_hair.json`). On the people the strands were a haze at the showcase's
  distances: off there (`person_look.gd --strands=1`).

## RTX measurements of milestones 231-242 (2026-11-27)

- The owner allowed the GPU again. On the RTX laptop at 1920×1080 (milestone 242's build): the lamps' shadow cache
  (0373) in the osteria at night −43 % shadow draws, −0.66 ms GPU (−7.5 %), −0.45 ms render thread; the shadow budget
  (0380) changes nothing in the showcase (no shadow there redraws every frame); the square's people (0374) cost
  +0.4 ms GPU and +1.7 ms render thread; the cluster hierarchy (0379) draws its test scene in 40-46 % of full detail's
  GPU time, and its walks in parallel (0384) halve the prepare step — `geometry/cluster_dag_parallel` now on by
  default.

## Milestone 243 — The people's skin by region, their eyes wet (2026-11-27)

- Decision 0385 (showcase). The people's faces no longer read as wax: their skin's roughness by region (lips, eyelids,
  the T-zone glossier than the cheeks, the body duller), an oily second lobe, light through the ears from behind —
  maps made once from MPFB's CC0 region masks (`tools/fellow_characters/make_skin_maps.py`) —; the asset pack's
  high-poly eyes, wet, shaded towards the lids. `person_look.gd --skin=0`, `--light=key`.

## Milestone 242 — The hierarchy's walks in parallel, as an option (2026-11-26)

- Decision 0384, `geometry/cluster_dag_parallel` (off). A pass's cuts through the cluster hierarchy can be walked by
  the render thread and the CPU worker tasks together, the indirect commands written in the same order (the same
  images). On the 2-core container it gains nothing; it waits for a many-core measurement. Counters
  `geometry_cluster_dag_prepare_usec`, `_parallel_walks`.

## Milestone 241 — Sheen for cloth (2026-11-26)

- Decision 0383. Materials get a sheen lobe (glTF's `KHR_materials_sheen`, Filament's cloth: the "Charlie"
  distribution, Neubelt's visibility): `SHEEN` and `SHEEN_ROUGHNESS` in a shader's `fragment()`, BaseMaterial3D's
  Sheen group (`sheen`, `sheen_color`, `sheen_roughness`). Velvet, wool and satin brighten at their rims and folds; the
  base keeps the energy the sheen does not reflect (a white furnace is exact). Forward+; Mobile and Compatibility
  compile it and ignore it. The showcase's suits and felt hats wear it.

## Milestone 240 — Glances (2026-11-26)

- Decision 0382 (showcase). The people standing together glance at each other — mostly at the one talking, the head
  turning part of the way and the eyes the rest —, and the player looks at whom it talks to. A noise micro-normal for
  the skin was tried and dropped (invisible at play distances).

## Milestone 239 — The hierarchy's cuts as indirect draws, instanced runs cut (2026-11-26)

- Decision 0381, `geometry/cluster_dag_indirect` (on). With the cluster hierarchy (0379) each surface instance's cut
  is one indirect draw of its ranges, the commands written before each pass: the render thread 27-29 % shorter, the
  same image. Godot's instanced runs (the same mesh and material) of a mesh with a hierarchy are now drawn instance by
  instance with their own cuts — they were drawn whole (0379's rock field: correction in the record). On its test
  scene the hierarchy draws 81-86 % fewer triangles than stock submits. The Vulkan driver draws indexed indirect
  commands one by one on a device without `multiDrawIndirect`.

## Milestone 238 — A budget for the lights' shadows (2026-11-26)

- Decision 0380, `shadows/positional_update_budget` (0, off) and `positional_update_max_wait` (8): at most N omni and
  spot lights' shadows drawn again in a render — lights given a new place in the atlas and lights that waited 8
  renders first, then the largest on screen times the renders waited —, the others keeping an earlier frame's shadow.
  16 lights and 8 moving balls (lavapipe): budget 4 draws a quarter of the shadows at 45.6 dB against no budget; at or
  under the budget the image is bit for bit. Two regression groups (`pos_budget_all`, `pos_budget`).

## Milestone 237 — A hierarchy of clusters (Nanite's level of detail) (2026-11-26)

- Decision 0379, `geometry/cluster_dag` (off). Large static surfaces get a hierarchy of 128-triangle clusters simplified
  from each other with meshoptimizer (groups of neighbours simplified to half with their borders locked) and are drawn
  as the cut through it just fine enough on screen from the main camera — Godot's own LOD test per cluster — in the
  camera and shadow passes, with ordinary indexed draws from one more index buffer. No cracks, no overlaps. On a
  2-million-triangle terrain and twelve 640 000-triangle rocks (lavapipe): 69-79 % fewer triangles than full detail,
  36.9-53.4 dB against it; fewer triangles near the camera and a closer image than 0063's cluster LOD. The build runs
  in parallel and is kept in `user://fellow_dag_cache` (`geometry/cluster_dag_cache`): 8.1 s, then 0.5 s.

## Milestone 236 — Hair (2026-11-26)

- Decision 0378. The people's hair drawn opaque first and blended at its edges (soft strands), duller (black hair no
  longer shines like plastic); the hair under a hat cut away by the generator (it came through Aldo's fedora).

## Milestone 235 — Eyes and moods (2026-11-26)

- Decision 0377. The people's eyes turn: eye bones from the generator (and their own iris colours), turned by
  FellowFaceAnimator's gaze in the head (a modifier after the retargeting, within 1.4° of the target); the crowd's
  people look at the player with their eyes first, and their faces show moods — glad to talk, surprised when run into,
  in pain on the ground, cross after getting up. Fixed: a person walking back to its place after a reaction (milestone
  234's face under the key of its facing) failed every frame.

## Milestone 234 — Faces for the people (2026-11-26)

- Decision 0376. `FellowFaceAnimator`: `follower_paths` (meshes taking the face's blend shapes by name) and `talking` /
  `talk_rate` (a mouth talking without a voice: syllables in phrases at random, from `seed`; off by default). The
  people get ARKit's 52 face shapes from MakeHuman's CC0 face units (their lashes, brows, teeth and tongue following);
  the rooftops' people blink and talk in their groups and while their speech bubbles show.

## Milestone 233 — The player a person (2026-11-26)

- Decision 0375. The rooftops' player worn by a seventh MakeHuman person (Luca), scaled to the mannequin's hips; a
  two-bone IK right after the retargeting (a modifier on the mannequin's skeleton) puts the person's hands and feet on
  the mannequin's — on the holds and ledges the traversal finds —, a limb stretched up to 10 % where it falls short:
  over the player's 54 clips from 15.9 cm off to 0.01 cm (1.6 cm in one jump). `--player_person=0`: the mannequin.

## Milestone 232 — People instead of mannequins: a MakeHuman pipeline (2026-11-26)

- Decision 0374. `tools/fellow_characters/make_characters.py`: people made with MakeHuman's MPFB 2 in Blender as a
  Python module (in the cloud, nothing on the owner's machine) from MakeHuman's CC0 system assets — six for the rooftops
  (`showcase/people/*.glb`: about 33 000 triangles, 53 bones named after Godot's humanoid profile, 2 MB each).
  `FellowPerson` (showcase) wears one over a mannequin: the mannequin's skeleton keeps everything that drives it, a
  `RetargetModifier3D` hands its pose to the person (the person's limbs' rests first turned to the mannequin's T-pose),
  skin with subsurface scattering, hair cut by its alpha, clothes and hair tinted per person. The rooftops' crowd wears
  them (`--people=0`: the mannequins); `tools/person_look.gd` renders the cast.

## Milestone 231 — Omni and spot lights' shadows: the static casters cached (2026-11-26)

- Decision 0373. `rendering/fellow/shadows/positional_cache` (on): when an omni or spot light's shadow is drawn again
  because something in its range moved, the casters that have not changed for `directional_cache_static_frames`
  frames come from a copy of each face (cube face, paraboloid, spot map) made when they were last drawn, and only the
  moving ones are drawn over it. The static casters are drawn exactly as stock draws them, so the shadow maps are
  stock's (the regression suite's new `pos_cache` scene and groups: identical pictures, also with the cache made again
  at every draw); a light that moves is drawn the stock way. `climb_look.gd --shadow_info=1` counts the shadow passes'
  draws. Its GPU gain is to be measured on the RTX.

## Milestone 230 — The osteria's floor no longer flickers (2026-11-26)

- Decision 0372. The rooftops osteria's floor drawn 6 mm over the raised pavement's slab that runs on under the house at
  its height (the two coplanar: the floor flickered with the pavement's flags).

## Milestone 229 — The stall keepers go home at night (2026-11-26)

- Decision 0371. At night the rooftops' stall keepers close up and go home (in the rain they still huddle under their
  awnings), and come back by day.

## Milestone 228 — The osteria fireplace's shadow, its seam level (2026-11-26)

- Decision 0370. The osteria fireplace's light casts a dual paraboloid shadow with its seam level with the fire (its
  own z up): the room as with the cube (milestone 219's upright seam had shaded the hood wrongly), 0.4-0.5 ms of GPU and
  of the render thread less inside on the RTX laptop; the chandelier keeps its cube. `climb_look.gd --omni_dp_level=1`,
  `--omni_dp=fire_cube`.

## Milestone 227 — Footprints in the snow (2026-11-26)

- Decision 0369. In the rooftops' snow everyone leaves footprints (FellowEngine's snow tracks under the 63 people's
  and the player's feet): after a minute the walkers' ways are lines of prints down to the cobbles; no cost measurable.

## Milestone 226 — An overcast sky closed; the breath's pace (2026-11-26)

- Decision 0368. The rooftops' overcast sky closed (coverage 0.97: no blue between the clouds); the breath in the cold
  quicker as people walk, hurry home or talk.

## Milestone 225 — Breath in the cold (2026-11-26)

- Decision 0367. In the rooftops' snow and blizzard everyone near the camera, and the player, breathes out a puff of
  mist every few seconds, each at its own pace, left in the air as they walk on; up to 0.1 ms on the RTX laptop.

## Milestone 224 — Less sun under a closed deck (2026-11-26)

- Decision 0366. Under the rooftops' overcast and snow the houses take 2 % of the sun (5 % before; rain 1.5 %, a storm
  and a blizzard 1 %): the light the sky's, even and grey, the bell tower's shadow gone; the eye adapts to it.

## Milestone 223 — Each weather's sky (2026-11-26)

- Decision 0365. The rooftops' weather keys light the clouds per weather: the snow's sky a bright white grey (it had
  been a storm's dark grey), a blizzard's lighter, overcast and rain grey, a storm dark as before; eased as the weather
  turns.

## Milestone 222 — The walkers go home at night (2026-11-26)

- Decision 0364. At night most of the rooftops square's walkers without a lantern go home down the nearest street and
  come back to their ways by day: 28 of its 63 people away at night (14 before); the lantern carriers stay.

## Milestone 221 — The moon's face (2026-11-26)

- Decision 0363. The rooftops' night sky draws the moon's face: a half moon lit from where the sun set (Lommel-Seeliger's
  law, earthshine), its seas and bright craters, as bright as the night's exposure shows it (no longer a white glow);
  the stars stay points through a long lens (`climb_look.gd --view=moon`).

## Milestone 220 — The gas volumes' steps recorded together (2026-11-26)

- Decision 0362. `rendering/fellow/fluid/gas_batch_steps` (on, exact): the gas volumes' steps of a physics frame are
  queued and recorded together, the k-th pass of every volume in one compute list — the rooftops' five volumes give the
  render graph about 80 compute lists a frame instead of 385; on a slow CPU 0.2 ms a frame less, on the RTX laptop no
  difference measurable.

## Milestone 219 — The brazier's shadow a dual paraboloid's (2026-11-26)

- Decision 0361. The rooftops brazier's fire light casts a dual paraboloid shadow (two renders a frame instead of a
  cube's six): the square 0.4-0.6 ms of GPU and 0.2-0.5 ms of the render thread less on the RTX laptop at 1080p, the
  brazier at night the same picture; the osteria's fireplace keeps its cube (under its hood the dual paraboloid is
  wrong). `climb_look.gd --omni_dp=all|fire|lamps|cube`.

## Milestone 218 — The square's people at night (2026-11-26)

- Decision 0360. At night (milestone 216's N) the rooftops square's groups go home or into the osteria as in the rain
  ("Buonanotte!") and come back by day; every third walker carries a lantern (its warm light swinging with the arm);
  the people talk of the night.

## Milestone 217 — The rooftops' frame pass by pass; gas volumes asleep out of view (2026-11-26)

- Decision 0359. `climb_look.gd --passes=1`: the GPU's time in each of the engine's passes (its pass markers) — the
  rooftops at 1080p on the RTX laptop: opaque 2-3.5 ms, the depth pre-pass 1.2-1.8, the sun's shadows 0.7-1.5, the
  clouds 0.8-1.4, the gas simulation 3 ms fenced but 0.8 ms in the real frame (overlapped), 1 ms of the render thread.
  `FellowGasVolume3D.sleep_offscreen` (off by default): a volume out of the camera's view for that long is not stepped
  (kept, drawn, its sound on); the rooftops' chimneys use it (the render thread 0.1-0.3 ms less, no GPU time measurable
  on the RTX).

## Milestone 216 — Night falls on the square (2026-11-26)

- Decision 0358. N on the rooftops square (`rooftops_night.gd`): over 20 s the sun sets down its azimuth, slowly through
  the horizon — its light reddening and gone at the horizon, FellowEngine's atmosphere drawing the sunset and the
  twilight — and the moon rises over the roofs (the Sun's light a pale blue 0.15 from 28° up, the sky and its clouds
  dimmed, its stars out, the moon's disk drawn); the rooms behind the windows light their lamps (decision 0330's
  material: 55 % of them), the eye adapts 2.5 stops; the square's lamps, the brazier and the osteria bright in the
  night; the weather keys go on working. N again: the day. The showcase's sky shader draws its stars where the sky is
  dark as it is seen (by day as before). `climb_look.gd --night=1`, `--night_at=<s>`.

## Milestone 215 — The hay's straws stir in the wind (2026-11-26)

- Decision 0357. The cart's 26,000 straws (milestone 210) swayed by the scene's wind (FellowEngine's material wind,
  decision 0125: `render_mode fellow_wind`): those standing out of the heap or hanging over the boards most, those lying
  in it hardly. `climb_look.gd --hay_turn=0` (the camera still).

## Milestone 214 — The overcast weather's light (2026-11-26)

- Decision 0356. Under snow, rain or a storm the rooftops square had stayed lit as on a fair evening. Engine: SDFGI and
  VoxelGI take a FellowWeather3D's sunlight (they lit with the whole sun under any sky) and the atmosphere's colour of
  the sun, as the surfaces do; the atmosphere's aerial perspective takes the weather's sunlight; FellowEngine tells the
  sky's shader how overcast the sky is (`fellow_weather_overcast`, a float shader global the project declares; the
  radiance map redrawn as it changes) and the showcase's atmosphere sky turns its light on the scene to an overcast
  sky's (grey, brightest overhead). The rooftops: the sky's light no longer dimmed with the clouds' own sun, less sun
  under a closed deck, the eye adapting to the weather (the fair evening's exposure as it was). The regression suite's
  ledge_corners golden blessed again (milestones 198-208's climbing).

## Milestone 213 — An osteria open to the square (2026-11-26)

- The owner: "and maybe some open buildings with a real interior?" (decision 0355). CasaRosa's ground floor on the
  rooftops square is an osteria, made at run time from the building as it is (`rooftops_osteria.gd`): its two shop
  arches opened (their glass taken out of a copy of its mesh, its solid ground floor's collider replaced by the room's
  walls) onto a furnished room 9.5 by 8.4 m — a cotto floor, plastered walls, a beamed plank ceiling, a stone fireplace
  with three logs burning in a gas volume (its light with shadows), a counter, shelves of bottles and jugs, barrels,
  four tables with jugs, cups, bread and candles, a chandelier, hams and garlic — 26,000 triangles, 6 lights. Its 14
  people (a host, guests at the tables, at the counter, at the fire) talk and look as the square's; in the rain the
  square's people come in out of it. `climb_look.gd --program=osteria`.

## Milestone 212 — The square's people talk, look and point, leave in the rain, warm their hands (2026-11-26)

- The owner: "and some interactions with the NPCs?" (decision 0354). The rooftops' people (`rooftops_crowd.gd`) look
  at the player (a `LookAtModifier3D` each: the ten nearest within 7 m; everyone within 24 m while the player climbs or
  is on a roof, one pointing up and shouting every 6 s); E talks to the one in front (they stop, turn, wave, talk: their
  lines — the weather, the player's climbing, being knocked down — in speech bubbles, `rooftops_bubbles.gd`); in the
  rain the standing groups leave by the streets and come back after, the walkers hurry, the keepers huddle; round the
  brazier three warm their hands in the cold; run into, they shout. New clips "wave", "point_up", "warm_hands",
  "huddle". `climb_look.gd --program=talk`, `--program=lookup`.

## Milestone 211 — The square's weather on the keys, a brazier burning, the chimneys smoking (2026-11-26)

- The owner: "can we also show fire, smoke and the weather in this showcase?" (decision 0353). The rooftops square's
  weather on the keys 1-7 (`rooftops_weather.gd`: FellowWeather3D with a FellowRain3D and a FellowLightning3D — fair,
  cloudy, overcast, rain, storm, snow, blizzard; 0 by itself), the scene's depth fog drawn in to the weather's
  visibility and greyed, the sky's own sun dimmed with it, the lamps brighter in the dark; a brazier on the square
  (`rooftops_fire.gd`: logs burning in a gas volume, its light with shadows, damped by the rain) and the smoke of three
  chimneys, each volume given a share of the scene's wind. `climb_look.gd --program=weather`, `--perf=1`,
  `--setting=`, `--drop=`.
- Engine: `FellowWeather3D` draws an environment's depth fog in to the visibility its fog leaves (3 / its density; it
  thickened an exponential fog only), greying it and veiling the sky; the ray-traced lighting inputs (the smoke's sun,
  DDGI, the screen gather, the RT reflections) take the weather's sunlight as the surfaces do (a chimney's smoke under
  an overcast sky had the whole sun); `FellowBurnable3D` looks for its gas volume from its own middle (its voxel box
  reaches down to the ground for the ash: the brazier's logs looked under the gas's floor and stayed cold). The
  chimneys' smoke a wood fire's, pale (Fire Lab's grey soot was a black plume in the bell tower's shade).

## Milestone 210 — The cart's hay heaped and strawed (2026-11-25)

- The owner: "the hay pile on the cart looks very unrealistic and off-putting" (decision 0352). The rooftops' hay cart
  keeps its model's bed, boards and wheels; its smooth yellow dome is replaced at run time (`rooftops_hay.gd`) by a
  lumpy heap spilling over the boards and 26,000 thin curved straws over it — lying every way, standing out of it, a
  fringe hanging over the boards, a few fallen round the cart — each its own length, width, curl and colour. The leap
  of faith landing in it throws straws up.

## Milestone 209 — The square's robes as cloth (2026-11-25)

- The owner: "the skirts not as solids but as cloth with a simulated material" (decision 0351). A long robe on the
  rooftops' people is a `FellowCloth3D` on the figure's skin instead of a solid cone: its waistband pinned to the hips,
  the rest skinned towards the thighs and kept within 0.22 m of that, off the body by the backstop and out of capsules
  on the legs and hands — swung by the stride and the wind; it follows a knocked-down figure's ragdoll too.
  `climb_look.gd --program=people` films one walking.

## Milestone 208 — The square's people solid: run into, staggered, knocked down and up again (2026-11-25)

- The owner: "more interaction with the NPCs — running into them, knocking someone over, not passing through them"
  (decision 0350). `FellowPhysicalAnimation3D.get_up_from_animation(blend)`: lying, the bodies blended into the
  animation the game plays — its own get-up clip, placed where the body lies — without a motion matcher;
  `knock_down()` goes on to lying with `balance` off; a game rig's root bone on the ground under the hips gets no body
  (the mannequin's, a capsule from the ground to the hips, pushed the hips up getting up: 10.5 → 4.4 m/s at most).
- The rooftops' 46 people are capsules the player meets. Run into: a shove at a walk, a stagger at a run (new clips
  "stagger_back", "stagger_fwd": two steps the way of the push, turned to it), knocked down at a sprint or landed on
  — a ragdoll that lies still, then "get_up_back" or "get_up_front" — and back to their way or place. The player goes
  on slowed (45 %, 70 %).
- The demo's path unchanged with the people solid (a group and two routes moved off its run at CasaCrema).
  `anim_quality.py` 38 / 45, `effort.py --profile arcade` 8 / 8, `balance_check` and `physical_check` identical.

## Milestone 207 — Four faults found playing: the jump after the climb, the fall, the fountain, W at the wall (2026-11-25)

- The owner, playing: "after standing up on the roof the character does a strange jump; the fall has a broken
  animation; the fountain has no collision; holding W and pressing Space while climbing the character sometimes goes
  along the edge, left or right at random" (decision 0349).
- `FellowTraversal3D.hang_side_dead_zone`: hanging, a wish pushing in or up whose part along the edge is under that
  share of its length goes straight in or up. The intent is a speed (a run's 4.4 m/s) and the hang's thresholds are
  absolute: with the camera 8° off square to the wall the body shimmied 1 m or leapt 4 m along the edge — which way
  depending on the camera. The showcase sets 0.5 (30°); a diagonal still goes along.
- The showcase: a jump pressed while hanging stayed in the jump buffer and jumped the body as the climb onto the roof
  ended, 1.7 s later — now the traversal's alone. The fall is the body ready to land (the knees up, the arms out for
  balance), blended into a new long fall's flail (the arms wheeling, the legs pedalling) from 0.45 to 1.1 s and back
  near the ground; it had fallen upright and stiff. The fountain's column and bowl collide (a run at it climbs them).
- `tools/update_clips.gd`: clips rebuilt in Blender put into the library without rebuilding the town.
  `anim_quality.py` 38 / 45, `effort.py --profile arcade` 8 / 8, the demo and the benches unchanged.

## Milestone 206 — The hands round the eave's lip, the body square to the wall (2026-11-25)

- The owner: "the leap to the eave still isn't nice — the hands go through the roof and are suddenly on the edge; and
  why is the torso twisted in the first jump at the wall — what for?" (decision 0348). `FellowTraversal3D`: a leap to a
  lip standing out over the hold left (0.2 m at least) takes the hands round it — out at the hold's height, up past
  its front, onto its top from above — from the push's start to the dead point (the forearms had gone 6-15 cm into the
  eave for 7 frames, then onto the lip at 8 m/s: now none).
- The twist was a fault: Mixamo's "Run To Start Climbing" reaches with one arm, its chest turned 37° from the stride;
  caught by both hands, the body rolled 25-34°. The showcase's jump at a wall is the mannequin's own again (9° and 2°),
  blended in over 0.45 s.
- `effort.py`: a leap's flight from the hips' fastest climb (re-read, milestone 202's leaps braked in the air at
  1.32-1.38 g; milestone 204's flew at 0.97-0.99 g). `anim_quality.py` 38 / 45, `effort.py --profile arcade` 8 / 8.

## Milestone 205 — The leap to the eave, the climb onto the roof, the walk up it, the head (2026-11-25)

- The owner: "the first jump bends the head in a strange way; the last jump onto the roof's outer edge is unnatural;
  walking on the roof needs improving too" (decision 0347). `FellowTraversal3D`: with `leap_push_force`, an eave's lip
  out over the hold is leapt to (reached for, the body had drifted out to it with nothing pushing it); with
  `climb_pull_speed`, up from a hang onto a ledge no faster than 1.25 times that (the roof's 1.9 m: 1.24 → 1.7 s, the hips
  3.3 → 2.5 m/s at most), the hips let go over the pull and the press, the feet on the wall found under the edge or
  hanging free, the climb left at its own pace.
- The showcase: the head's look no steeper than 50°, turned into the wall as it steepens, from the head, at least 3 m out;
  the neck bent sideways 15° at most (caught on the wall, 32 → 18°; the head's fastest turn 1,152 → 1,032 °/s); the
  rooftops' 21° tiles walked up leaning into them (crawled over 28° only), the walk easing in and out on a roof.
- `anim_quality.py` 38 / 45 (the mantle's limbs in the stone 4.7 → 0 %, its body jump 189 → 142 m/s², the roof's hips
  1.8 → 0 %); `effort.py --profile arcade` 8 / 8; `anim_quality.gd --dump=2`.

## Milestone 204 — Arcade pace, a person's motion (2026-11-25)

- The owner: "the joints bend unanatomically again; the climbing is very slow — not 100 % realism but arcade fun, with
  the animations relatively realistic" (decision 0346). The showcase leaps the house's 2 m gaps again
  (`leap_push_force` 5.5: an arcade dyno with a person's shape — a push from rest, a flight under gravity to the dead
  point), pulls up at 2 m/s and has no step up: the demo's first eight moves 19.6 → 8.7 s (milestone 202: 8.5).
- `FellowTraversal3D`: with `leap_push_force`, the push as long as its force needs for the dead point (the body had been
  caught short and lifted in a frame) and the pose's hips held off the body from the push to the dead point (the clip's
  crouch and rise had floated the flight at 0.8 g: now 0.91-0.94); with `climb_pull_speed`, a foot stepping up the wall
  kept under the body (ahead of it the leg folded against the wall and the knee swung out in a frame), the trailing hand
  across slower; a hanging foot's way in and out from the wall eased.
- `anim_quality.py` 35 → 38 / 45: climbing's elbows and knees out of their plane 6.2 → 0 %, wrists 7.0 → 0 %, neck 0 %,
  the hips from hold to hold 11.5 → 0 %, limbs in the stone 8.5 → 0.5 %, the fastest joint 2,661 → 2,000 °/s.
  `tools/effort.py --profile arcade` (a hero's strength, the gates that make motion read as real, a pace gate): 8 / 8.

## Milestone 203 — Climbing within a person's strength (2026-11-25)

- `FellowTraversal3D` (decision 0345): `leap_push_force` (a leap's push as a person's: a half sine to that many body
  weights, no dip on straight arms — at 2.3 about 1.2 m of rise, not 2.2), `climb_pull_speed` (the body pulled up
  between holds no faster; the leading hand reaching the hold as the body gets there), `hang_step_up_height` and
  `TRANSFER_STEP_UP` (a hold beyond a leap stood up to from the ledge below: pulled up, pressed to straight arms, a foot
  on the top, stood up, reached), `get_aim_state()`; `FellowTraversalPose3D`: `sway_vertical`, `fit_max_speed`.
- The showcase's run braked for the wall (4.0 m/s at the takeoff, not 7.0) and steered in the air to its hang: stopped
  at 2.5 g, not 42.8 against the stone, the face 0.29 m from it, not 0.07; between holds at most 2.3 body weights (was
  10.2), 1.1 m/s (was 5.8), no snap over 1.2 g (was 8.5); the house's 2 m gaps stood up to, not leapt.
  `tools/effort.py` measures it: 6 / 6 gates (0 / 7). The step up's anatomy is not yet clean (`anim_quality.py` 35 / 45,
  was 38 / 45: a thigh's pop, a knee bent backwards and the toes at the top's edge in the high step).

## Milestone 202 — The joints within a person's range of motion (2026-11-25)

- `FellowJointLimits3D` (new, module `fellow_animation`; decision 0344): a skeleton modifier, last after the IK, that
  keeps a humanoid's pose within an adult's active range of motion — an elbow or a knee bent in its hinge's plane (the
  upper arm or thigh turned about its own line), the wrists within an ellipse of their four limits (turned about the
  knuckles, the arm re-reaching), the ankles, the head against the chest; each correction eased.
- `showcase/tools/anatomy.gd`, `anim_quality.py`: every joint against a person's range, per segment, with seven gates.
  The showcase's climbing: elbows and knees bent sideways 52.1 → 0.4 % of a segment's frames, wrists 12.5 → 0 %, ankles
  14.4 → 0 %, the neck 89.2 → 0 %; the gaits 4.8 → 0 %; gates 33 → 38 / 45 (the hips left to the clips).

## Milestone 201 — A jump at a wall aimed at its hold (2026-11-25)

- `FellowTraversal3D.aim_jump_at_hold(direction, gravity, max_speed)`, `is_aiming()` (decision 0343): the takeoff speed
  that brings the body to its top 8 cm over its hang from the hold it finds; while it rises the pose's hands reach for
  the hold (up the wall's face, in over the top) and at the top it is caught with them on; `FellowTraversalPose3D`: no
  sway while the hands reach from the air, the grip's shape in at once, the clip's feet kept out of the stone until
  0.4 s after the catch.
- The showcase's jump at a wall aimed (its clip played from its push to its hand on its hold, its limbs the catch's):
  for CasaCrema's first hold 2.13 m/s, not 4.8 — the hips' top over their hang 0.87 → 0.06 m, caught at the top 0.22 s
  after the takeoff (not 0.72 s, on the way down), the drop into the hang 0.77 → 0.14 m, both hands on the hold (the
  wrists 57 / 28 → 9 / 3 cm from their holds at the catch; one had reached 50 cm over the edge); limbs through walls
  in the run and the jump 4.0 → 0.0 %.

## Milestone 200 — Hands that hold on, a leap up under gravity, the motion capture unstepped (2026-11-25)

- `FellowTraversalPose3D` (with `ledge_grip`; decision 0342): a hand on its hold keeps its fingers over the edge
  wherever its knuckles are — they had sprung open, both hands' at once after each leap, wherever an arm fell a
  centimetre short of its hold (climbing, a held hand's fingers off the edge 20.7 → 3.3 % of its frames; no held hand's
  on it 17.7 → 1.9 %); `hang_fit` follows its goal's steady drift at once (up to 1.2 m/s), only its jumps eased.
- `FellowTraversal3D.leap_gravity`, `get_leap_phases()`: a timed leap up flies under gravity — a dip, a push from rest
  to the speed that carries the body to the dead point, the flight slowing at g alone, the hands up ahead of the body
  and catching at the dead point, the settle into the hang; the clip played over its phases (the showcase: 9.8 m/s²; the
  2.3 m leap 1.93 → 1.58 s, its sharpest stop −62 → −10 m/s², the wrists 11-43 cm over the shoulders in flight, not 26
  cm under them).
- The showcase's motion capture (`mixamo_retarget.py`): the hips of the hops, the reaches and the jump at the wall no
  longer stepped every other frame (taken out at the nearest of Mixamo's 30 frames a second from hips sampled at 60: up
  to 10 cm a frame); from hold to hold the hips' acceleration p95 311 → 143 m/s².

## Milestone 199 — The view from the bell tower: the hills' light, woods, the far city, the haze (2026-11-25)

- The showcase's rooftops (decision 0341; no engine change): the hills' soft shadows on each other under the low sun
  and the sky their valleys hide baked into the terrain (the landscape shader lights the sun through them); a quarter
  of the country wooded — the steepest slopes, the valleys' folds, copses — with 13,727 trees and 2,343 more in rows
  along the fields' hedges (the 5,839 strewn one by one gone); the fields gold, deep green, brown and grey.
- The far city's houses each their own finish (`facade_pbr`'s `plaster_share`, `brick_share`, `stone_house_tint`):
  smooth plaster in its colour, Siena's brick or the square's sandstone; every house casting shadows, the sun's to
  320 m with the square's splits kept; the streets' dark basalt toned to a warm grey stone (`paving_pbr`'s `fan_tint`).
- The veil over the view lifted: Godot's depth fog in its depth mode from 150 m out (none over the square; 37 % at
  1 km), the volumetric dust a `FogVolume` low over the town (the square's shafts as they were) — the darkest 1 % of
  the view south 46 → 16 of 255. On the RTX +0.13 to +0.44 ms a frame.
- `weathering_look.gd`: `--node`, `--cast_city`, `--timing` (each view's GPU and CPU time), `--setting`.

## Milestone 198 — Hands that hold the edge, leaps timed as captured hops, blends carried on (2026-11-25)

- `FellowTraversalPose3D.ledge_grip` (decision 0340): a hand on a ledge held as a climber's — the knuckles over the
  edge, the palm down the face, the fingers and the thumb on the top; over a moulding under the edge, by a step's edge,
  the wrist straightened towards the shoulder where the arm must reach; its place by its knuckles all the way between
  holds, the fingers open up the face until the knuckles are over the top. A hand on its hold more than 1 cm in the
  stone hanging 99.7 → 0.4 % of its frames, climbing 72.9 → 1.8 %; the fingertips 13.7 cm over the top → 0.9 cm.
  `hand_flight_weight` homes in on the next hold over the second half of a hand's way.
- `FellowTraversal3D.set_leap_timing()` (`LEAP_UP`, `LEAP_ALONG`): a leap from hold to hold follows a clip's hips and
  lets go and catches with its hands when the clip's did; the pose hints' `hand_reach`, `hold`, `hold_normal` and
  `hold_lip` (the stone just under a hold's edge).
- The showcase's rooftops: Mixamo's hops time the leaps (the 2.3 m leap up CasaCrema: 0.62 → 1.93 s, its stop at the
  top 23 → 6 g); the player's states switch at once, `FellowInertializer3D` carrying the pose on (the approach's
  fastest joint 2,717 → 1,659°/s; 31 of 38 animation gates); `ledge_grip` on.

## Milestone 197 — Free-running from Mixamo: the vault and the run up a wall (2026-11-25)

- `FellowTraversal3D` (decision 0339): a mantle with a clip's root motion looks for its hold at the wall only up to the
  root's highest sample (a vault's root comes down and steps on after its landing: a rise there had held the body at
  the wall through Mixamo's whole vault).
- The showcase's rooftops: Mixamo's vault (the hand planted, the legs swung across; its root at the lower foot's height)
  and run up a wall for the first hold; its climb-up from a hang retargeted but kept the mannequin's (through
  CasaCrema's eave in half the mantle's frames). `climb_look.gd --program=course` films the free-running.
- The RTX's check of milestone 191's history per pixel: the flicker along the motion 8.58 → 8.11 % of the pixels.

## Milestone 196 — Mixamo's hangs and moves from hold to hold, fitted to the traversal (2026-11-24)

- `FellowTraversalPose3D` (decision 0338): `hand_flight_weight` (a hand off its hold between holds reached for by that
  share of the IK: a captured arm carries it, the IK puts it on the hold), `hand_slide` (hanging from one ledge, the
  hands along its edge where the animation's are: a shimmy's hands step as its clip's); and for every scene, hanging
  and between holds, the knees and the balls of the feet kept off the stone the feet brace on (`FellowTraversal3D`'s
  pose hints give it): the leg turned out about its hip-to-ankle line, the foot pitched about its ankle.
- The showcase's rooftops: Mixamo's hangs and moves again — its "Braced Hang" (a jump into the hang and its settling,
  milestone 194 had looped the settling's bounce: the hips 17 cm every 0.6 s) as a catch and a settled hang swayed over
  4 s (1.8 cm); hand over hand up from its "Climbing Up Wall", across from its shimmies; the shimmy at the body's pace
  (0.6 m/s). Hanging's fastest joint 1,750 → 814°/s, limbs through the walls hanging 0 %, from hold to hold 1.2 %
  (Mixamo's in milestone 194: 17.4 %); 30 of 38 animation gates. `climb_look.gd` (new) films the climbing.

## Milestone 195 — From play: the fall, the step up onto the fountain, the hangs and climbs (2026-11-24)

- `FellowTraversal3D` (decision 0337): a mantle with a clip's root motion lets the body over the top once its feet are
  within a fifth of the rise of it (at most 0.3 m), the hold eased in and let go at no more than 2 m/s over the clip's
  speed — decision 0296's hold to the clip's end had crossed a 0.75 m rim's 0.7 m in a tenth of a second (9.7 m/s; now
  5.0); braced feet look for stone standing out above them (a band 14 cm proud had taken a shin through it), stand
  15 cm off the stone (12), and are placed on it through the moves between holds (they had been on the wall's plane):
  the showcase's limbs through the walls hanging 8.3 → 2.1 % of the frames, from hold to hold 12.1 → 2.6 %.
- The showcase's rooftops (the owner's play): the camera's hang framing eased in and out and not a mantle's, its sprint
  framing on a smoothed speed held through a mantle (stepping onto the fountain it had jumped 0.77 m and 11° in a
  frame; now 0.013 m); the fall, the hangs and the climb the mannequin's own again
  (Mixamo's skydiver fall, its hang's grip shifts); `camera_look.gd` (new) and `anim_quality` report limbs through the
  buildings.

## Milestone 194 — Mixamo's hangs and climbs on the rooftops' character (2026-11-24)

- The showcase's character hangs, shimmies (a clip for each side), hops from hold to hold and climbs walls with
  Mixamo's motion capture (decision 0336): the hang without its catch, the hops cut to their action with the hips held
  (the traversal moves the body), the climb in place, the hips moved to where the mannequin's own clips hold them
  (Mixamo's hang hung 13 cm higher, its climb 77 cm). `anim_quality.py`: 30 of 38 gates, every hang and climb gate
  passing. Mixamo's start, stop, climb-up, run-up and vault downloaded, not played yet (too slow for a player; root
  motion to move onto the root bone).

## Milestone 192 — Mixamo's motion capture on the rooftops' character (2026-11-24)

- The showcase's character plays motion capture (decision 0335; the owner: "the jump and many other animations look very
  unrealistic"): Mixamo's idle, walk, jog, run, sprint, standing and running jumps, fall, soft and hard landings and
  roll, retargeted onto the mannequin by `showcase/tools/blender/mixamo_retarget.py` (world rotations from the rest
  poses, hips by height, legs by IK to Mixamo's ankles; gaits cut to a stride from the left strike with their speeds,
  jumps from their takeoff with the flight's height left to the physics) and made a library by
  `showcase/tools/build_mocap_clips.gd`. The clips are the owner's (Mixamo's licence) and not in the repository
  (`showcase/rooftops/mocap/`, ignored); without them the character plays its own.
- `anim_quality.py`: 30 of 38 gates with the mocap (38 with the mannequin's own clips): the steady gaits' feet slide
  under 2 cm a stance; starting and stopping slide a foot 15-70 cm — start and stop clips next.

## Milestone 193 — An epic sky for the rooftops (2026-11-24)

- The showcase's rooftops (decision 0334; the owner: "more epic, as the Witcher 3's"): towering cumulus (bases at 1.5 km,
  2.2 km tall) in place of milestone 168's stratocumulus; the sky lit by a white sun (the scene's golden Sun's colour
  had been reddened twice, by the colour and by the atmosphere's air: the sky's blue cut to 0.57), its blue deepened in
  the sky shader (`sky_saturation`, the scene's light from the sky unchanged), three times the sun's energy instead of
  four; the depth fog off the sky again. The clear sky over the square 170, 176, 191 → 130, 160, 193.
- `sky_look.gd` and `weathering_look.gd` set the Environment's and the scene's properties (`--env`, `--scene`).
- Milestone 192 (Mixamo's motion capture for the character) waits for the owner's clips.

## Milestone 191 — Flicker under motion; the fountain, the controls and the camera (2026-11-24)

- Flicker measured along the scene's motion vectors (decision 0333): `showcase/tools/velocity_dump.gd` reads them
  back, `play_look.gd` plays a showcase demo's shot with one feature off, `benchmarks/tools/flicker/reproj_flicker.py`
  follows each pixel to the frames before and after and measures what does not move with its surface. On the RTX over
  the demo's run: TAA off 34 % of the pixels flicker by more than 3 levels (before milestone 189: 14.9 %; now 8.8 %);
  the sun's shadows, their cache, filter and contact shadows, the weathering, the parallax and LOD add nothing; SDFGI's
  screen gather is what a feature adds most (off: 7.4 %), in the shaded parts lit only by indirect light.
- `rendering/fellow/sdfgi/screen_gather_pixel_history` (new, 8 frames): the screen gather's resolve (and the ray-traced
  gather's) averaged per pixel over the frames its point stayed in view, followed by the camera's motion and kept only
  where the point lay at the same distance. Lavapipe: the shaded walls' flicker 11.2 → 10.5 % (> 3 levels), 4.1 → 3.9 %
  (> 8); the light's level unchanged. 50 MB at 1080p. On the RTX to be measured.
- The showcase's player walks off drops under 1.3 m (the fountain's rim had held it: the edge guard stopped at 0.7 m)
  and goes over a deeper one after pushing at it for 0.35 s; a jump buffer (0.15 s), coyote time (0.12 s), falls 1.45
  times the gravity of rises, a hard brake when turning back at speed. Its camera leans into turns, dips on landings,
  drops back as the body speeds up, levels itself when the mouse rests, and turns with a pad's right stick.

## Milestone 190 — Weathering (2026-11-24)

- `FellowWeathering3D` (new, module `fellow_fluid`; decision 0332): years of weather on a scene's walls from their
  shape, with no textures and no painting — streaks hanging from every sill, hood, cornice, balcony and eave (lanes of
  their own width, length and darkness, darker under a ledge's ends, none under a mass that shelters), damp at the walls'
  foot to a ragged tide line with salt above it and the splashes' grime, a patina. Albedo only, in the colour passes
  (Forward+); every pattern fades to its mean where it is finer than a pixel.
- The ledges and the ground are found in a stack of heightfields around the camera (16 layers of 1.75 m, 64 m wide,
  1024 texels: 64 MB), each layer its own highest surface — one heightfield sees only the cornice over a column, not the
  sills under it. The layers follow the camera one a frame (all at once after a cut); they draw into one 2D array
  texture (a heightfield can now draw into a layer of an array), bound at set 1's binding 55.
- The showcase's rooftops are weathered (their buildings, the fountain, the pavements and the paving on render layer 5);
  `showcase/tools/weathering_look.gd` looks at them with the node on and off. The editor's FellowEngine menu: **Add
  Weathering**. The regression suite's new scene `base/weathering`; every other scene unchanged.
- The showcase's rusticated ground floors (the owner: "more shadow than texture"): the photograph's rock-faced
  normals (31° on average) at 0.5 under the low sun had drawn every block as its shading; at 0.22, over a colour
  softened by 0.3 instead of 0.6, the stone's own colour shows (each other term of its relief off in turn changed
  nothing).
- Measured on lavapipe only (no GPU this milestone): the GPU's cost is to be measured.

## Milestone 189 — TAA that holds still (2026-11-24)

- The owner saw a lot of shadows flickering on the rooftops' buildings. Measured on the RTX at 1920x1080 with every
  shadow and lighting feature off in turn (soft shadows, the sun's size, contact shadows, the shadow cache, SSAO and
  SSIL, SDFGI and its screen gather): none of them. TAA v2 was: with TAA off a still view flickered less (2.2 % of the
  buildings' pixels by more than 3 levels, against 7.6 %); its feedback followed the jitter's sub-pixel aliasing
  (shutters' slats, rough stone, the joints' dark) and its motion softening pulled moving pixels to the frame's 3x3 mean.
- `postfx/taa_v2_stability` (new, 1.0; decision 0331): where the history is inside the neighbourhood's colour box, the
  more the frame disagrees with it (the tonemapped lumas' difference, stock's measure: `taa_v2_stability_contrast` 1)
  the more history is kept; `postfx/taa_v2_soften_untrusted` (new, 1.0): the motion softening only where the history
  was clipped. The rooftops: still 6.7 / 7.6 → 1.8 / 1.9 % (east / north), moving (motion-compensated) 8.0 / 9.6 →
  1.6 / 1.9 % — as steady as stock's TAA still (1.7 / 1.9 %), steadier moving (2.2 / 2.5 %), sharper than both moving.
  PBR Lab against its ground truth (references accumulated again): less flicker than milestone 188 where the camera pans
  and around a moving object, 0.1-1.5 dB further from the truth (foliage strafed the most).
- The showcase's facades: the parallax's height map read at the pixel's level of detail, faded where finer than it, the
  textures with the surface's gradients (`facade_pbr.gdshader`'s `filtered_relief`) — no flicker of its own measured.
- `showcase/tools/flicker_look.gd` (frames still and moving, a feature off per sequence, `--set`, `--sun`,
  `--shader_param`), `benchmarks/tools/flicker/flicker_metrics.py` (flicker, motion-compensated flicker, sharpness),
  `temporal_sweep.py --ref-session`.

## Milestone 188 — rooms behind the windows (2026-11-24)

- `FellowInteriorMaterial3D` (new, `fellow_world`; decision 0330): windows' glass with a room behind each window,
  interior mapping — walls with paper, panelling, pictures, doors, bookcases, wardrobes; cotto, boards, parquet or stone
  floors with rugs; beamed ceilings; furniture on two planes; a hanging lamp; drapes or nets; lit by the day through the
  window (and lamps in a share of the rooms), seen through Fresnel's law, grime, the sky's reflection and old panes.
  Each window its own room from its glass's UV2; every pattern filtered over the pixel's footprint. One shader for
  every instance, baked with the project's.
- The rooftops' windows (68 house meshes, `tools/window_uv2.gd`, `tools/rooftops_windows.gd`): rooms instead of dark
  glass; no curtains behind a shop's arch or a door. The RTX at 1080p: no measurable cost (5.3-8.2 ms against 5.4-8.5
  in four views), no added flicker.
- The regression suite's `base/interiors`; `windows_look.gd`, `interior_look.gd` (`--timing=1`).

## Milestone 187 — feet that step, not skate (2026-11-23)

- A stagger's feet still skated: a foot let go of to step where its animation had gone kept its contact on, and since
  milestone 185 the grounding took its step's arc back down to the ground — it slid there, 14-26 cm at 1-1.6 m/s.
- `FellowMotionMatcher3D.foot_skate_guard` (new, on; decision 0329): the grounding keeps a step's arc; a foot down but
  not held is lifted by its speed as it moves (0.12 s of it, at most half of `foot_step_lift`), whether the character
  stands or not. Jolt, standing, pushed at the chest: the feet over the ground (within 1 cm of standing) 20.8 → 3.2 cm
  at 20 N·s, 13.4 → 2.2 at 60, 11.7 → 5.7 at 80; after getting up 7-29 → 7-16 cm; walking and falls as before.
  Matching Lab's crowd: a foot in contact moving over the ground with it down 0.0312 → 0.0245 m/s (−21 %).
- `get_stats()`'s `foot_skim_distance`, `foot_air_time` (a foot in the air under 1 cm over the ground).
- `balance_check.gd` measures the feet's skating and five pushes while walking (`--skate_guard`);
  `balance_video.gd --program=staggers` films staggers with the feet in view; Matching Lab's `--matching_skate_guard`.

## Milestone 186 — a step before the fall, caught bodies put back (2026-11-23)

- Milestone 184's and 185's open items: a push it could not catch made the legs give way where it stood (no foot left
  the ground); a body caught near its place (a foot through a thin floor) stayed caught — only one 0.75 m away was put
  back.
- `FellowPhysicalAnimation3D.fall_step_time` (new, 0.4 s; decision 0328): a push whose capture point is beyond
  `fall_threshold` but within twice it is first stepped after (the motion matcher pushed that way as fast as the centre
  of mass would go, at most 2.5 m/s: the database's own step), then the legs give way from where the step took it; the
  feet land flat (a foot in the air turns flat about its ankle and comes down to the ground). Jolt, five 200 N·s falls:
  the fall begins 0.4 s after the push, after one step of 0.45-0.63 m by the foot on the side pushed; the hips reach the
  ground 1.0-1.2 s after the push. `get_balance_stats()`'s `fall_steps`.
- `FellowPhysicalAnimation3D.stuck_rescue` (new, on): a body held at full strength more than 5 cm from its place
  without coming nearer for 0.3 s is put there if the place is free (a shape query), while the animation is followed:
  a foot caught 8 cm under a 3 cm slab 74 mm from its place after a second → 0.4 mm. `get_stats()`'s `stuck_rescues`.
- `balance_check.gd` measures a fall's step and a foot caught under a thin floor (`--fall_step`, `--stuck_rescue`).

## Milestone 185 — a ragdoll with bones, feet on the ground (2026-11-23)

- The owner: "now the feet hang over the ground, and the ragdoll folds the body as if it were a soft body with no
  bones". Measured: every limp joint a 50° cone (knees folded through themselves, the trunk double), masses by the
  capsules' volumes (the neck 13 kg, the head 0.19) whose joints stretched 4-9 cm; half the planted feet 2-5 cm over the
  ground, the physical feet capsules 1-5 cm up.
- `FellowPhysicalAnimation3D.anatomical_limits` (new, on; decision 0327): the skeleton's trunk, limbs, legs and arms
  found; limp, six-degree joints as each part bends — knees and elbows hinges −3° … 145°, a hip −15° … 120° from the
  thigh's rest, the spine 12° a segment, the girdles' short bones 6°, joint friction; masses a person's (de Leva 1996);
  the feet soles. The joints open 1-3 cm at most (4-9), the knees stay within 112-153° as it lands, the trunk bends 58°
  at most (75). `get_joint_angles()`; `get_stats()`'s `limp`. `PhysicalBone3D.get_joint_rid()` (C++, one line).
- `FellowMotionMatcher3D.foot_grounding` (new, on): a planted foot lowered or raised so that its ankle or toe is as high
  as the database's are when down (`FellowMotionDatabase.get_foot_ground_height()`): Matching Lab's planted feet within
  −0.8 … +1.6 cm of the ground (−3.0 … +3.1), their slide on the ground 0.0366 → 0.0312 m/s.
- With balance off, `physical_check.gd`: tracking 3.4 mm; hits knock the heavier chest and head 58 and 134 mm (104,
  226); the ragdoll 30 mm into the floor (52).
- `balance_check.gd` measures the limp joints (`--anatomical`, `--grounding`); Matching Lab measures planted feet over
  the ground (`--matching_grounding`), its mannequin has soles; `physical_check.gd` reads a sole's depth.

## Milestone 184 — falls that buckle, feet that step (2026-11-23)

- The owner: milestone 183's character "sometimes slides unnaturally, and the falls are very sudden". Measured: the hips
  hit the ground 0.37 s after a push at 3.6-4.3 m/s (as fast as dropped from where they stood), the feet dragged 46-95 cm
  as the plank landed, the body slid 37-65 cm after getting up, a standing or staggering foot crept 14-21 cm.
- `FellowPhysicalAnimation3D`'s fall buckles (decision 0326) where the motion matcher's database knows the legs: after
  0.12 s the hips sink along the line from the feet as it leans about them like an inverted pendulum, the knees bent
  forward by IK over feet that stay, the arms reaching towards the ground; limp with the hips 0.38 m up, the knees at the
  ground or past `topple_angle` (now 60°). It starts with the speed left after the farthest step, not the push's.
  The hips now land 0.60-0.62 s after the push at 2.61-2.74 m/s (people: about 0.7 s, 2.75 ± 0.42 m/s), the feet
  slipping 5-10 cm (46-95); falling back it sits and rolls onto its back, forward it drops to its knees.
- `FellowMotionMatcher3D.play_from(frame, position, facing)` (new): getting up hands the clip's last frame over where the
  clip is played — the hips stay, the feet step into the new stance (their slip 4-33 cm, from 74-101).
- `FellowMotionMatcher3D.foot_step_lift` (new, on, 0.08 m): a foot lock let go of on the ground waits for its step
  (lifted on an arc) instead of creeping back in a ratchet; a foot dragged low while standing is lifted by its speed.
  Matching Lab's crowd: the feet move over the ground 41 % less (0.0625 → 0.0366 m/s; the rest of the motion in
  contact is now steps, `get_stats()`'s `foot_slide_raised`). Staggers' feet slip 1-19 cm (up to 56).
- `balance_check.gd` measures the feet's slip, the fall's timing and the hips' landing speed (`--trace` per frame);
  Matching Lab's `--matching_step_lift`.

## Milestone 183 — balance, falls and getting up (2026-11-23)

- `FellowPhysicalAnimation3D.balance` (new, off; decision 0325) with `motion_matcher_path`: at a hit the capture point
  (Pratt 2006) decides — under `step_threshold` (0.12 m) the drive takes it back, beyond it a stagger (the motion
  matcher pushed that way, as far as the capture point), beyond `fall_threshold` (0.7 m) a fall: stiff about the feet as
  an inverted pendulum until `topple_angle`, then limp. Lying still, it gets up with the database's clip tagged
  `get_up_tag` that starts on the face it lies on and fits its pose best (a least-squares fit from above), blended from
  the ragdoll, and the motion matcher takes over where the clip ends. `knock_down()`, `get_up()`, `get_state()`,
  `get_landed_face()`, `get_balance_stats()`; signals `staggered`, `fell`, `landed`, `got_up`.
- `FellowMotionMatcher3D.push(velocity, duration)`, `is_pushed()`: a stagger's velocity, decaying, the facing held.
- With balance a hit spreads over the body by mass (the struck part up to 1.5 m/s more); the joints made anew put the
  bodies back on their joints first.
- Jolt, CMU's walks with subjects 139 and 140's nine get-up clips: pushes of 40-160 N·s stagger 0.1-0.64 m, 200 N·s
  falls; from every side it lands on its back or face, lies still within 0.9-1.3 s, picks a clip whose start fits within
  7-12 cm and stands in 3-5.4 s, the bodies 2 mm from the animation after. Off, milestone 166's numbers.
- `bench/balance_check.gd`, `bench/balance_video.gd`; Matching Lab tags subjects 139 and 140 `get_up`;
  `get_cmu_locomotion.sh` fetches their trials.

## Milestone 182 — realistic clouds (2026-11-23)

- `rendering/fellow/post/clouds/realism` (new, on; decision 0324): the clouds no longer soft, smooth blobs — their
  edges sharp (the density ramp at a rim eight times steeper at the tops), detailed down to 10 m (the detail noise
  warped; two finer octaves bumping the edges in and out as far as they are a pixel or more), their outlines rough (the
  weather field's finer octaves, the shapes warped); lit as thick clouds are (multiple scattering by two-stream
  diffusion: a sunlit side 0.8 E / π, a billow turned from the sun dimmed, the sky's light diffused through the cloud
  above); hazed with distance by the atmosphere's tables (the aerial perspective, not a fade); upsampled by
  Catmull-Rom. Off: decision 0310's clouds.
- Lavapipe, the showcase's sky: the clouds overhead with edges 2.6 times as steep, twice the texture, brighter than the
  sky behind them (dimmer before), the same cover; about a level of change from frame to frame; three times decision
  0310's cost on lavapipe (the RTX not measured yet).
- `showcase/tools/sky_look.gd` (the showcase's sky in seven views, from the ground and from 20 km up) and
  `benchmarks/tools/sky/sky_metrics.py` (the clouds' cover, edges, texture, luminance, outlines' fractal dimension).

## Milestone 181 — footsteps (2026-11-23)

- `FellowFootsteps3D` (new, a `SkeletonModifier3D` last on a character's skeleton; decision 0323): footsteps from the
  feet as drawn — each touch down (at the speed the sole came down), the sole rolling onto the ball, the toe lifting,
  scuffs — on what the ray under the foot finds; `contact_height`, `heel_offset`, `collision_mask`, `body_mass`,
  `shoe` (sneaker, boot, hard heel, bare feet), `default_ground`, `sound_*`, the `footstep` signal, `get_ground()`,
  `get_foot_state()`, `get_sound_stats()`, the static `debug_render(events, seconds[, rate, seed])`.
- Thirteen grounds: stone, wood, metal, tile, carpet (the sole's contact through the shoe's and the floor's
  resonances), gravel, sand, snow, grass, leaves, dirt (grains crushed: Cook's PhISEM), mud (squelch, suction), water
  (splash, drips).
- `FellowContactSound3D.surface` and `get_ground()`; `FellowTerrainLayer.surface` (a terrain's layers mixed by their
  weights under the foot); a collider's `fellow_surface` metadata.
- `benchmarks/tools/world_sound/footstep_sound.gd` + `footstep_sound.py`;
  `benchmarks/tools/foot_placement/footsteps_demo.gd` (a CMU walk across the grounds, `--terrain`).
- 181b, the grounds' balance (the owner's ear: mud and the steel deck far louder than the rest): a ground's level is
  what it radiates, set against walking measured on stone, wood, gravel and grass (Aletta et al. 2016) and the
  physics elsewhere — a step over a step on stone (K-weighted): metal +19.5 → +12.0 LU, mud +19.9 → +5.9, water
  +21.9 → +12.0, gravel +8.0 → +11.9, grass +3.8 → −3.0; `footstep_sound.py` measures it.

## Milestone 180 — bodies' contact sound: modal synthesis (2026-11-23)

- `FellowContactSound3D` (new, a child of a `RigidBody3D`; decision 0322): the body heard from its own vibration
  when it strikes, slides or rolls — `material` (wood, metal, stone, glass, plastic, rubber, ceramic),
  `wall_thickness` (hollow), `ground_material`, `mode_count`, `sound_*`, the `impact` signal, `get_modes()`,
  `get_sound_stats()`, `debug_render(events, seconds[, rate, seed])`. On a static body it gives its material to what
  strikes it.
- Modes from the body's shape and material (a beam's, plates', a ring's bending; decay from the loss factor); strikes
  from the contacts (the impulse over the mass, the Hertzian contact's duration, each mode's shape where it lands, the
  body's own click); sliding and rolling from the surfaces' roughness; resting damps.
- `FellowDestructible3D`: its pieces sound like its body when it has a `FellowContactSound3D`.
- `benchmarks/tools/world_sound/impact_sound.gd` + `impact_sound.py` (offline: the modes against beam theory, decay,
  where it lands, speed, hardness, sliding) and `impact_demo.gd` (a yard of falling things with Movie Maker).

## Milestone 179 — fire's sound: the flames' roar, the wood's crackle (2026-11-23)

- A fire is heard where it burns (decision 0321), synthesised on the audio thread with no samples and placed by an
  `AudioStreamPlayer3D` its node owns while it sounds (decision 0320's voice, placed): `FellowGasVolume3D` and
  `FellowBurnable3D` `sound_enabled` (on), `sound_volume_db`, `sound_bus`, `sound_unit_size`, `sound_max_distance`,
  `get_sound_stats()`; `FellowBurnable3D.sound_crackle`, `get_fuel_release()`;
  `FellowGasVolume3D.debug_render_sound(keys, seconds[, rate, seed])`.
- The flames (the gas volume): the heat release from the simulated fire (its emission, the flames' volume, about 1.2
  MW a cubic metre; read back also with the fire light off) — a roar peaking at 160 / sqrt(D) Hz with the heat's root
  as its amplitude, puffing at 1.5 / sqrt(D) Hz with the simulation's own flicker, the flames' flutter and hiss, a
  low whoomp when the fire grows fast.
- The wood (each burning object): cracks where it pyrolyses — a snap and a short ring, energies a power law, runs of
  them, pops of sap — at a rate with the area of its front; the embers' ticks while its char glows.
- `benchmarks/tools/world_sound/fire_sound.gd` + `fire_sound.py` (offline: the roar's peak and puffing against their
  predictions, loudness against heat, the cracks' rate and power law, a flare) and `fire_demo.gd` (Burn Lab's campfire
  with Movie Maker; `--timing`, `--silent`, `--probe`).

## Milestone 178 — the weather's sound: rain, wind, thunder (2026-11-23)

- `FellowRain3D`, `FellowWind3D` and `FellowLightning3D` are heard (decision 0320), synthesised on the audio thread with
  no samples (`modules/fellow_fluid/fellow_weather_sound.*`: a stereo synthesis behind an internal `AudioStream`):
  `sound_enabled` (on), `sound_volume_db`, `sound_bus`, `get_sound_stats()`; `FellowWind3D.sound_whistle`,
  `sound_leaves`.
- Rain: distant drops as a filtered bed, near drops each its own (sized by Marshall and Palmer) — on water a tick and
  the small bubble of 0.8-1.1 mm drops (13-21 kHz), on the ground a click; under a cover the drops knock on it and the
  rain outside is muffled; rays probe the cover over the listener and the water round it every 0.2 s.
- Wind: the speed with the gust where the listener is — a rumble and a rush rising with it, edges whistling at the
  Strouhal frequency (0.2 v / d) from 5 m/s, leaves rustling.
- Thunder: the bolt's channel and its run through the cloud heard from the listener at the strike — each segment's
  N-wave arriving after its distance / 343 s (broadside claps, a near strike's crackle, the highs lost over distance),
  every stroke, an outdoor reverberation; built on a worker thread, heard from its first arrival.
- Measured (`benchmarks/tools/world_sound/`, new: `weather_sound.gd` + `weather_sound.py` offline, `storm_demo.gd` with
  Movie Maker): on water half the rain's sound is the bubbles' band above 9 kHz, under a roof its centroid falls from
  5.2 to 1.1 kHz; wind −45 → −19 dBFS from 3 to 20 m/s, its whistles within 10 % of 0.2 v / d; thunder heard 23 ms after
  distance / 343, rolling 3.5-6.4 s, −11 dBFS at 300 m to −20 at 3 km. 1.6-4 ms of the audio thread a second of sound
  each. The bolt's channels made by one function for the picture and the thunder (the lightning scene's golden
  unchanged).

## Milestone 177 — water's sound synthesised from its bubbles (2026-11-23)

- Water sounds as it is struck, with no samples (decision 0319): what strikes it entrains air bubbles, each ringing at
  its Minnaert frequency (3.26 m/s over its radius), decaying by its losses and rising in pitch (van den Doel 2005); a
  splash is a slap, a cloud of up to 300 bubbles sized by what struck and how fast, a large body's cavity closing;
  floating bodies lap where waves close over them; a wake rushes and bubbles. `modules/fellow_fluid/fellow_water_sound.*`
  (an internal `AudioStream`, its synthesis on the audio thread).
- `FellowWater3D`: `sound_enabled`, `sound_volume_db`, `sound_voices` (8 3D voices, made at the first sound; splashes
  within 2.5 m share one, the quietest is taken by a louder one), `sound_max_distance` (60 m), `sound_unit_size`,
  `sound_bus`; `play_splash(position, speed, size)`, `add_wake_sound(position, level)`, `get_sound_stats()`,
  `debug_render_sound(events, seconds)`. `FellowBuoyancy3D.sound` (its splashes, laps and wake;
  `FellowDestructible3D`'s debris too).
- Measured (`benchmarks/tools/buoyancy/water_sound.gd` + `water_sound.py`, `sound_timing.gd`, new): single bubbles
  within 0.01 % of Minnaert's frequency and 0.2 % of the model's damping; splashes 29 dB louder from 1.5 to 11 m/s and
  deeper with size; 0.1-0.9 ms of the audio thread a second of sound a splash, 4 ms for a crate's twenty pieces; heard
  2-9 ms into the frame a strike is drawn in. `interaction_demo.gd` records its sound with Movie Maker.
- `AudioServer::finish` frees the playbacks still listed at exit (stopped players waiting for a mix that no longer
  comes were reported as leaked).

## Milestone 176 — water interaction: debris floats, splashes and wakes (2026-11-22)

- `FellowDestructible3D.debris_floats` (decision 0318, on by default): while the scene has a `FellowWater3D`, each
  piece thrown out gets a `FellowBuoyancy3D` (its points a third of the piece apart, at most 16). The interaction
  course (`benchmarks/tools/buoyancy/interaction.gd`, new): a wooden crate broken over still water — 24 of 24 pieces
  afloat, the pile displacing its weight of water within 0.01 %; stone sinks, reaching the bottom at 3.4 m/s at most
  (14.4 m/s through the water as before).
- Foam made by what floats: `FellowWater3D.add_foam(position, radius, amount)` and `get_foam(position)` on a 256²
  grid within `body_foam_size` (64 m) of the camera, fading by `body_foam_decay` (0.3/s), drawn through the foam's
  noise (lace, not sheets); 15-38 µs of the main thread a frame while there is any, nothing otherwise.
  `FellowBuoyancy3D.foam`: splashes where its points strike the water (faster than 1 m/s), wakes where they cross the
  waterline moving (faster than 0.4 m/s); `water_entered(speed)`, `water_exited`, `is_in_water()`. A body found under
  the surface does not splash.
- The CPU's waves made on a worker thread after the frame's process while something floats: the main thread's time
  0.33 ms → 2-10 µs an update (4 ms of other work in the frame). `FellowWater3D.get_surface_ceiling()`: bodies above
  the waves' reach skipped (0.2 µs a tick). `get_cpu_wave_stats()` adds the worker's and the main thread's times.
- Pictures (`interaction_demo.gd`, lavapipe): crates broken over a sea, their pieces splashing in and floating, a
  barrel ringed with foam, a raft's wake. The buoyancy course and the water and rain goldens unchanged.

## Milestone 175 — buoyancy: bodies floating on the waves (2026-11-22)

- `FellowWater3D`'s waves on the CPU (decision 0317): the cascades of 10 m and longer evaluated from the GPU's own modes
  (the spectrum's per-mode code now shared with the GPU's upload), two inverse FFTs a cascade on a 16-64 grid, when a
  point is asked for at a new time: `get_surface_height(position)` (the choppy displacement inverted, the GPU's
  half-texel shift included), `get_surface_velocity(position)`, `get_cpu_wave_stats()`, `debug_compare_cpu_waves()`.
  Against the GPU's displacement on lavapipe: 1.3 cm rms off in a sea of 2.3 m significant height.
- `FellowBuoyancy3D`, a child of a RigidBody3D: its shapes filled with points (boxes, spheres, capsules, cylinders,
  convex hulls exactly), each pushed up by the water it displaces and dragged towards the water's motion. The buoyancy
  course (`benchmarks/tools/buoyancy/`, new): displaced volume at rest within 0.01 % of Archimedes'; a raft rights
  itself, a post lies down, a cube of half the water's density floats edge up; a buoy follows the surface in a 2.3 m
  sea (correlation 0.997); 4 µs a body a tick, the waves 0.3 ms an update.

## Milestone 174 — foot placement: the feet on the ground under them (2026-11-22)

- `FellowFootPlacement3D` (decision 0316), a skeleton modifier for characters animated on flat ground walking on
  slopes, stairs, roofs and rubble: rays under each foot's heel and ball, each foot raised or lowered onto the ground
  under it and turned to it while down, the hips lowered as far as the lower foot goes down and as far as a leg needs
  to reach; eased in the world (a foot down stays put while the body climbs over it), following moving goals with
  their velocity, a swinging foot looking 0.05 s ahead for step edges. After a `FellowFootLock3D` the held feet are
  placed where they are held. Nothing on flat ground.
- The foot placement course (`benchmarks/tools/foot_placement/`, new): CMU's walk and run driving a CharacterBody3D
  over eight lanes. Walking up 20°: the feet down sunk 10.9 → 0.8 cm, floating 8.6 → 0.8 cm (95th percentiles); up
  stairs floating 15.8 → 4.3 cm; a swinging foot in the ground 28 % → 0 of its frames on the ramp, 13 % → 1.2 % on the
  stairs; 4-7 µs a character.
- The rooftops showcase: its player has one after the foot lock, with the lock's weight (its 38 animation gates
  unchanged); `showcase/tools/foot_placement_lab.gd` pictures the mannequin across a roof and up stairs with and
  without it.
- The leg IK shared by `FellowFootLock3D` and `FellowFootPlacement3D` (`fellow_leg_ik.h`; the lock's results the same).

## Milestone 173 — the foot lock lets go without jumps (2026-11-22)

- Decision 0315, `FellowFootLock3D` (behaviour; no new settings):
  - A held point out of the leg's reach is let go from where the foot is shown (it was let go from the point and
    pulled within reach towards the animated foot: up to 17 cm in a frame).
  - Brought within 99 % of the leg's reach straight towards the hip where that is more than 2 cm shorter than towards
    the animated foot.
  - The knee's pole from the foot's forward where the animated leg is nearly straight (its side flipped: a bone turned
    85° in a frame).
  - The held offset's velocity measured over the time since the pose changed (zero when a script advances the player
    before the skeleton's own process).
- The transitions course, the inertializer with a foot lock: sliding everywhere 0.329 → 0.309 m/s (in transitions the
  same 0.785), the legs' acceleration's 95th percentile 40 778 → 38 268, every bone's 50 398 → 45 073, the largest
  turn in a frame 85° → 52°, planted feet no faster than 5.1 m/s (were 17). The showcase's 38 animation gates
  unchanged.
- Measured and rejected (decision 0315): dragging held feet along, easing the reach in after letting go, not holding
  a foot again until it lifts, slowing a foot coming down, a quintic return.

## Milestone 172 — feet held through transitions; decision 0313 corrected (2026-11-22)

- Decision 0313 corrected: the transitions course measured each character at each of its skeleton's updates, and a
  skeleton with modifiers updates twice a frame (the second time unchanged): the inertialized character's frames were
  half measured as standing still. Measured once a frame, against the cross-fade at 0.25 s: the bones' acceleration's
  median −41 % and 95th percentile −17 %, the feet sliding −10 % (not −18 %), the largest turn in a frame not better.
- Decision 0314: `FellowFootLock3D` on mocap rigs and after the inertializer.
  - The ground at rest is the feet's lowest joint when they rest more than 0.1 m below the origin (CMU's BVH rig rests
    on its hips: the lock had held nothing, 2 foot-frames in 4 800; now 3 857).
  - A held foot's velocity is kept through modifier passes with no time (zeroed, a foot let go then started back
    from standing still).
  - `release_extension` (1.0: as before): let go before the leg straightens to hold the foot.
  - The inertializer with a foot lock after it: 26 % less sliding in transitions than the cross-fade (0.78 against
    1.06 m/s), the held legs' acceleration's 95th percentile 4.2 times the inertializer's (1.7 times with
    `release_extension` 0.98, the feet held half as long).
- The transitions course: a game rig's root bone made from the mocap's hips (root motion across the ground and about
  the vertical only), the characters moved by it, every frame measured once from the pose drawn, the legs apart.

## Milestone 171 — inertialized animation transitions (2026-11-22)

- Decision 0313: `FellowInertializer3D`, a skeleton modifier. Godot cross-fades animation transitions: both animations
  evaluated for the whole fade and their poses mixed, the feet sliding and the bones' speed jolting at the fade's ends.
  With the node, the animation switches at once and is blended from the last pose drawn, carried on by its own
  velocity, to the new one's (Holden's dead blending, an inertialization): only the new animation is evaluated. Blends
  start on `blend()`, an AnimationPlayer's or AnimationTree's `animation_started` (`animation_mixer_path`), or a
  detected jump in the pose.
  - The transitions course (new, `benchmarks/tools/animation_transitions/`): 120 random switches between 128 CMU
    locomotion clips, root motion applied. Corrected in milestone 172 (the first numbers measured the inertialized
    character's frames half as standing still): at 0.25 s against AnimationPlayer's cross-fade, the bones' angular
    acceleration's median −41 % and 95th percentile −17 %, the planted feet slide 0.95 m/s instead of 1.06 (−10 %); the
    player's time 6.2 µs instead of 9.2, the modifier 2.8 µs.

## Milestone 170 — characters push rigid bodies and weigh on them (2026-11-22)

- Decision 0312: `CharacterBody3D.rigid_push_force` and `rigid_standing_mass` (0 by default: stock bit for bit). A
  kinematic character stopped at a crate or ball as at a wall and stood on a seesaw weighing nothing. With a push force,
  each rigid body a slide was stopped by gets the impulse that brings it to the velocity asked for — along the ground,
  at its centre of mass's height, its mass and inertia at that point — at most the force; with a standing mass, the
  rigid body stood on gets the character's weight.
  - The push course (new, `run_course.py --course push`, both engines; 500 N, 80 kg): 5 and 20 kg crates pushed at
    walking pace (1.47-1.50 m/s), 80 kg at 0.47-0.50 m/s against its 470 N of friction, 300 kg not at all, none
    tipped; a ball run into kicked ahead at 4.9-5.0 m/s (stock: stepped over, or shot to 8.9 m/s); a seesaw walked
    over tips ±12-14° (stock: level).
  - A step up (decision 0311) never lands on a rigid body while pushing: it is pushed instead.

## Milestone 169 — characters up and down steps (2026-11-22)

- Decision 0311: `CharacterBody3D.floor_step_height` (0 by default: stock bit for bit). Stock's capsule climbs only
  what its rounded bottom touches under the floor angle (8.8 cm at a 30 cm radius): every stair, kerb and doorstep
  above stopped it, and every step down was a fall. Above 0, a move stopped by a riser or a step's edge steps up onto
  the step (cast up, along, down; kept on a floor within the step height of the floor it stood on; `get_last_step()`
  for the camera to ease it), the floor snap reaches a step down, and a step's edge under the body counts as floor.
  - The character course (new, `benchmarks/tools/character_course/`, headless, both physics engines): stairs of
    10-30 cm walked and run up and down in 2 % more time than flat ground, never off the floor; rubble crossed; 40 cm
    stairs, a 50° slope and a ceiling too low for the first step still stop it; a 60 cm ledge is still fallen off;
    standing on the stairs the body stays (0-5.5 mm while stopping). Stock: stopped at the first riser or stone,
    9-14 ticks in the air off a 20-30 cm ledge.
  - `move_and_slide()` as fast on stairs as on flat ground; a failed step is not tried again from the same place.
- The editor's mantling character preset gets a 0.35 m step height.

## Milestone 168 — screen probes that keep their place; the clouds' detail (2026-11-22)

- Decision 0309: `sdfgi/screen_gather_persistent` (on). The screen gathers' probes keep their world point and their
  history while that point is still seen in their tile, instead of being placed again at their tile's centre pixel
  every frame. There the TAA's jitter moved an edge across that pixel on folds, leaves and slats, the probe landed on
  another surface and started over: the ray-traced gather's flicker on Sponza's curtains was white in time (lag-1
  autocorrelation −0.03 on the RTX, DDGI's +0.39).
  - GI Arcade on lavapipe: the flicker the gathers add 0.71 → 0.07 % (ray-traced) and 0.73 → 0.17 % (SDF) of a
    still view's calm pixels, the same as DDGI's (0.04 %) and SDFGI's (0.15 %); the light unchanged (0.01 stops).
- `raytracing/gi_screen_gather_feedback` (on): the ray-traced gather's hits take their further bounces from the
  previous frame's screen probes where they saw them, DDGI's probes elsewhere: GI Lab's room +0.35 → +0.25 stops
  against the path tracer on lavapipe (DDGI +0.86). In GI Arcade the ray-traced gather is 0.08 stops off a pixel.
- On the RTX (job f532, Sponza's curtains): the flicker the SDF gather adds 0.58 → 0.10 % of a still view's pixels
  (SDFGI's 0.10 %), the ray-traced gather's 7.62 → 3.44 % (DDGI's 1.55 %), its probes now keeping their history
  (lag-1 +0.38). Against the path tracer the further bounces from the probes take GI Lab's room +1.22 → +0.73 stops;
  the ray-traced gather is 0.26 stops off a pixel over 23 views (SDFGI 0.39, DDGI 1.05).
- Found: in shade (GI Lab's room, GI Arcade's gallery) the RTX's real-time GI is 0.4-1.4 stops brighter than
  lavapipe's (SDFGI, the gathers and DDGI alike) while their path tracers agree to 0.01 stops; not the resolution,
  the autotuner or FellowEngine (stock SDFGI the same on lavapipe). A GPU job is prepared (f533).
- GI Arcade (`--scene=gi_arcade`): a colonnade with folded double-sided curtains, a tree of 600 leaves and a shutter's
  slats, for the gathers' stability without Sponza's assets.
- Decision 0310: `post/clouds/detail` (on). The clouds' detail noise had eroded every edge alike (its octaves' sum
  varies by a tenth: now stretched to [0, 1]) at features of a pixel or less (now 150-600 m), under a march of 64
  even steps of several hundred metres: now coarse steps through clear air and fine ones inside the clouds (25 m near
  the camera), the billows shading one another and Schneider's powder term away from the sun.
- The showcase's look beside the owner's reference: the light's balance (the sky's own ambient light, a stronger sun,
  a quarter of the haze); a thin layer of stratocumulus (the owner's choice); a sky lit by a sun 10 degrees up over a
  square lit from 27 (a light only the sky sees: the golden hour's sky without the climb's wall falling into shade),
  four times as bright as the sun's energy made it (its light on the scene, its sun's disk and the light shafts as
  before), the square's sunlight coloured by the same air.

## Milestone 167 — diffuse light gathered per screen probe (2026-11-21)

- Every diffuse GI option measured against a path tracer (`debug/raytracing_gi_reference`) in Sponza, Bistro and the
  new GI Lab (`benchmarks/tools/gi_reference_compare.py`: linear EXR captures, the luminance's log ratio in stops).
  No GI is 1.6 stops too bright, SSAO and SSIL take back a tenth of it, ray-traced DDGI is a stop too bright (its 2 m
  probes interpolate light they see and the shaded point does not), SDFGI is right on average and 0.41 stops off a
  pixel.
- Decision 0308: `sdfgi/screen_gather`. Where the environment enables SDFGI, its diffuse light is gathered per screen
  probe instead of interpolated from its world probes:
  - a probe every 16 x 16 pixels traces 16 rays a frame from its surface through SDFGI's distance field cascades, and
    a hit takes the light of the voxel it reaches;
  - the probes are averaged over frames where their surface stays in view and over their neighbours on the same
    surface, and written into SDFGI's diffuse buffer (its reflections stay).
  - 0.34 stops off a pixel from SDFGI's 0.41; in GI Lab 0.10 from 0.41 (its room, lit through a window, 0.18 from
    0.76); a quarter of SDFGI's leak through 10 cm walls. +0.3 ms at 1080p; no ray tracing needed.
- `raytracing/gi_screen_gather`: with ray-traced DDGI, the same probes trace their rays against the ray tracing scene,
  the hits lit as DDGI's (DDGI's probes for the further bounces), without the sky leak. 0.29 stops off a pixel from
  0.94-1.10, +0.7 ms at 1080p; it still flickers on Sponza's normal-mapped curtains (a temporal filter of its resolved
  light is next).
- Tried and removed: DDGI's probes traced through SDFGI's fields (as bright as ray-traced DDGI).
- GI Lab (`--scene=gi`): a sunlit room with coloured walls, a sealed box, colour bleeding outdoors, a pan through the
  room.

## Milestone 166 — physical animation (2026-11-21)

- Decision 0307: `FellowPhysicalAnimation3D`, a new node. Placed on a skeleton after the modifiers that animate it, it
  builds the bones' rigid bodies at run time on the stock `PhysicalBoneSimulator3D` and drives them every physics step
  towards the animation: the animation's motion fed forward, half the error taken back, the gravity allowed for, the
  strength cubed as the step's share.
  - With nothing pushing, the bodies follow a walk within 3-4 mm.
  - `apply_hit()` knocks the struck part (10 cm for a 40 N·s push at the chest, 21 cm for 20 N·s at the head) and
    weakens it and its neighbours. The hips barely move, and every body is back within 3 cm in 0.3 s.
  - Strength 0 is a ragdoll that falls and lies still on Jolt Physics. Godot Physics' joints jitter: the node warns.
  - The joints are pins while driven and cones about the pose it went limp in. The bodies start at the first animated
    pose, and one held far from its bone is put back.
- `bench/physical_check.gd` (tracking, hits, ragdoll, cost), `bench/physical_video.gd` (a film).

## Milestone 165 — motion matching's orientation warping (2026-11-20)

- Decision 0306: `FellowMotionMatcher3D.orientation_warping`, on by default. When the clip found goes another way
  than the simulation (a strafe between the database's, a walk at an angle to the facing), the hips turn towards the
  simulation's way and the spine turns back over its bones, so the chest keeps the facing; the root motion turns with
  them. Matching Lab:
  - walkers strafing (facing the centre): the feet's sliding 0.158 → 0.127 m/s, the trajectory error 9.1 → 7.7 cm;
  - walking as before: the trajectory error 4.3 → 3.8 cm, the lean in turns 67 → 71 % of balance's.
- Matching Lab's `--matching_orient`, `--matching_orient_max`, `--matching_strafe=1`; `matching_video.gd
  --follow=walker`.

## Milestone 164 — motion matching's AAA layer (2026-11-20)

- The owner turned from the showcase to the engine ("the animations are not nice … we must work on the engine
  itself"), starting with animation, without the GPU. Decision 0305: `FellowMotionMatcher3D` gets what makes motion
  capture look grounded, on by default. Matching Lab, 16 characters on the CMU database:
  - transitions only when they are worth their blend (`transition_cost_bias`, `transition_jump_threshold`):
    4.9 → 2.4 a second;
  - the stride warped to the character's speed, the hips lowered to reach (`stride_warping`): the feet's sliding in
    contact 0.109 → 0.062 m/s, halved on slopes, stairs and uneven ground too;
  - the body leaning into turns and starts as balance asks, over planted feet (`lean_amount`): its lean 37 → 67 % of
    `atan(a / g)`, error 3.7 → 2.8°.
- The body's lean against balance's in the stats; Matching Lab's and `ground_check.gd`'s options; `matching_video.gd`
  films a character. The popping measure no longer counts a return from a lower LOD as a frame's jump.

## Milestone 163 — the reference's camera smooth over the eave; the tiles smooth clay (2026-11-20)

- Decision 0304, on the owner's word: "why are the tiles not smooth like the reference's? why does the camera jump
  while he pulls himself onto the roof?"
  - The camera: where it rises over the eave (frames 76-85) the matchmove's tracks hand over from the wall to the
    roof, and its free solve had jittered and jumped (8 m/s, 83°/s for a frame). It is re-solved against its own
    points, held still, its path held smooth. Those frames move onto the even path the video's background takes; the
    others stay. The background's motion now changes from frame to frame by at most 8.3 px, the video's 8.4 (51.8
    before). The climber is refitted through it, the scene's scale held.
  - The tiles: smooth fired clay (`clay_tile.gdshader`), with no photograph. Each tile has its own shade (its id in its
    UVs, from `Builder.coppo`) and a soft sheen. The valleys and the crevices under each course are dark, and the lower
    ends are rounded over. A coppo's lip is kept sharp against its arch.
  - 38 of 38 animation gates.

## Milestone 162 — the reference's ground, tiles and feet (2026-11-20)

- Decision 0303, on the owner's word from the reference's frames:
  - The ground: the square and the reference's street laid with oblong setts in running courses (Poly Haven's
    `square_cobblestone`, fetched as `setts`): warm, their courses straight, their grain softened, no travertine bands,
    running to the reference house's wall.
  - The tiles on every roof: wide, low rounded covers in columns with dark valleys and stepped courses, each tile one of
    three firings (`Builder.coppo`'s `flat`, `coppo_b`, `coppo_c`). Their geometry is halved where nothing shows.
  - The mannequin's feet: a slim slipper (9 cm across, the forefoot 6 cm high), the ankle smaller and half sunk.
  - 38 of 38 animation gates.

## Milestone 161 — the reference's surroundings opened (2026-11-20)

- Decision 0302: behind the reference shot's runner the open square, not the stall and its barrels (moved to the
  square's north-west side); south of the reference's house a low house, so that the roof's view goes over it. The
  video's low, grazing sun was tried from four directions: in our square its south side shades the house's front, so
  ours is kept. 38 of 38 animation gates.

## Milestone 160 — the reference matchmoved: its camera, its house, its climber (2026-11-20)

- Decision 0301: the reference video's camera solved from its own background — structure from motion (in the cloud):
  11 722 points over all 96 frames, 0.50 px. It cranes straight up 2.1 m out from the house's wall, where decision
  0297's camera had moved in along it; on the roof its turn is 30-40° off.
- The house measured through it, on its front rectified onto a metric grid: 6.64 m wide, an arched door under a tall
  shuttered window, the climbed window's sill 2.01 m up over a balconette on two corbels with a mask, the gutter
  3.85 m up. `casa_riferimento()` is built from those measures (`reference_performance.json`'s `"house"`).
- The climber fitted in the world through that camera, its holds on the replica's surfaces, the scene's scale against
  the mannequin solved. The street before the house is flagged, with no posts and no raised pavement.
- Beside the video, with its edges drawn over FellowEngine's frames: the windows, the balconette, the eave and the
  climber lie on the video's, frame by frame.

## Milestone 159 — the reference's light (2026-11-20)

- Decision 0300: the rooftops scene's light as the owner's reference video's — soft, warm, bright in the shade.
  - Measured against the video's frames: our luminance's percentiles 0.37-0.76 of the video's → 0.91-1.05, the fine
    detail's contrast 1.59 → 1.31 times, the saturation 1.27 → 0.97 times.
  - The light: a soft sun (2.5° across), the sky's and bounce's light doubled, exposure 1.3, less SSAO, contrast and
    saturation.
  - The ashlar dressed and warm (only its joints sunk by the parallax). The coppi are tapered tiles with lips over
    pan tiles, in smooth terracotta (`Builder.coppo`). The glass is dark (no direct specular, the sky's reflection
    mostly hidden, no lamps by day).

## Milestone 158 — the reference's house finished as the video's; its pelvis (2026-11-20)

- Decision 0298: the replica of the reference's house, and the square's houses, beside the video's frames.
  - Stone in relief: parallax occlusion mapping in `facade_pbr.gdshader` from Poly Haven's height maps
    (`fetch_textures.py` fetches them), with the blocks at the video's size.
  - Louvred shutters and casements on the windows; real coppi over every roof face, with their collision.
  - Carved scroll corbels under the balconette; a thin zinc gutter; dark glass.
  - A softer grade and the video's depth of field on its camera.
  - `tools/reference_look.gd` sets the shot beside the video's frames.
- Decision 0299: the reference's pelvis.
  - The fit's pelvis had drifted up to 52° from the trunk, since its two landmarks cannot tell its tip. Now the
    spine's bend and the hips' flexion are held to a body's reach: the bend is -7…+21° over the 96 frames, the hips at
    most 129°, and the landmarks fit as before.
  - The mannequin's pelvis is shallower behind, with smaller buttocks and the briefs cut higher.
  - 38 of 38 animation gates.

## Milestone 157 — the owner's reference performed 1:1 (2026-11-19)

- Decision 0297: the reference video's motion measured, not drawn by eye. In the cloud (MediaPipe Pose, OpenCV, SciPy;
  nothing of them in the repository): 33 landmarks a frame on its 96 frames; the camera's turn and focal length from
  the city's lines (1300 px, 52.4° across); the mannequin's own skeleton fitted to every frame at once through that
  camera (40 parameters a frame, the joints 7.2 px off on average); which hand or foot holds still from the optical flow
  around it; the hips' path from the holds (the run 3.4-3.6 m/s, the balconette 1.70 m up, the eave's lip 3.25 m).
- In the repository: `showcase/tools/blender/reference_performance.json` (the measured performance: every segment's
  rotation and the hips' place per frame, the camera, the holds) and `mannequin_reference.py` (the clip `reference` at
  60 Hz and the camera's path, `ReferenceShot.glb`: the holds kept still by IK smoothed over a twentieth of a second,
  the fastest joint 1517°/s); `ac_buildings.casa_riferimento()`, the video's house to its measures, closing the
  square's west street; the demo's `reference` shot plays it through its camera (`--demo_only=<shot>` plays one shot).
  The shot rendered by FellowEngine beside the video, frame for frame.

## Milestone 156 — the owner's reference video: the mannequin, its run, its scramble up the tiles; no pops (2026-11-19)

- Decision 0296: the rooftops showcase after a 4-second video the owner chose (a grey articulated mannequin running
  across a stone square, up a house's front, over the eave and up the tiles on hands and feet), compared frame by
  frame. The mannequin rebuilt on the same skeleton (`tools/blender/mannequin.py`): a breastplate, the abdomen and a
  pelvis cut like briefs with thin dark seams over a dark core, a large egg of a head with a face's plane, a dark neck
  and shoulder sockets, a grey ball for the knee between dark rings, heavier limbs, shoes, mid-grey. The run leaning
  as the reference's (the trunk 19.7° running, 5.8° before), the forearms in front of their own shoulders (the forward
  hand had been up by the face, across the chest); a new clip and controller state: up a roof on hands and feet. The
  houses of sandstone ashlar, the shade lighter. The demo's house filmed as the reference is (`orbit`: behind the
  runner as it comes at the wall, below the climber, beside the body on the tiles).
- No pops, measured: the quality loop reads the fastest joint each frame and the hips' acceleration; six new gates
  (the climbing's segments ≤ 2200°/s; the mantle's body ≤ 400 m/s²). The pops found and their causes fixed: the clips'
  rig blends a limb from FK to IK (it swapped halfway); `FellowTraversalPose3D.clip_blend` (a mantle fades in from the
  braced pose), `pole_follow` (the bend follows the clip's where the pole's turns over), `max_joint_speed` (no bone
  turned faster than this while the traversal poses the body) — all off by default; `FellowTraversal3D` lets a mantle's
  body go from the wall over 18 % of it (it had jumped 0.65 m in two frames over an eave); `FellowFootLock3D` never
  eases a foot back from beyond the leg's reach. The mantle's fastest joint 8863 → 2000°/s, hold to hold 4428 → 2087;
  38 of 38 gates pass (milestone 155: 29 of 32). `climb_check.gd` and `traversal_check.gd` value for value; the
  regression scenes exact.

## Milestone 155 — legs that bear weight; the showcase's animation measured in a loop (2026-11-19)

- A quality loop for the showcase's animation (`docs/showcase_animation_quality.md`): `showcase/tools/anim_quality.gd`
  reads the bones after the modifiers through fixed programs (the gaits and the changes between them, a stop, a turn,
  the climb up CasaCrema) and `anim_quality.py` holds 32 gates from gait analysis — the knee's, hip's and ankle's
  flexion over the stride, straight knees, the planted foot's skate, the feet in the ground, the joints' speed through
  a change, the climbing's knees — against a baseline build.
- Decision 0295: the owner's "over-straightened legs" measured (the walking knee within 5° of straight in 57 % of the
  frames, running 31 %, mantling 25 %) and their cause found (the stance ankle asked to go 1.0 m from the hip on a
  0.86 m leg); the gaits rebuilt from the supporting leg, soft IK, and `FellowFootLock3D` (a new node: each foot held
  where its sole comes down, only its slide taken out); `FellowTraversalPose3D.soft_ik` (off by default). Straight
  knees 0 % in every gait and in the mantle; the feet dragged 1.7-2.1 cm through a change of gait (7.7-20.6). 29 of the
  32 gates pass (14). `climb_check.gd`: events, places and times value for value on GodotPhysics3D and Jolt; the
  regression scenes exact.

## Milestone 154 — a camera that does not shake; gaits in step; no step off a roof; the eyes on the next hold (2026-11-19)

- Decision 0292: `FellowTraversalPose3D` places the hands and feet relative to the skeleton where it is drawn (its
  interpolated transform; with physics interpolation off, the same as before). The rooftops showcase interpolates its
  player between the physics ticks and advances its animation in the idle frames: at 144 Hz over 60 Hz physics the
  body and the camera move 3.06 cm every frame running at 4.4 m/s (before: 0 to 7.3 cm — the camera shook).
- Decision 0293: the traversal's hints say where the climber looks (`look`, `look_weight` in `get_pose_targets()`):
  the next hold from a move's start, along the ledge or up the wall the way the controller wishes while hanging, over
  the top through a mantle. The showcase turns the head to it with Godot's `LookAtModifier3D`, and on the ground to
  where the controller steers. `climb_check.gd`: `leap_style` checks the look; the 37 lanes value for value on
  GodotPhysics3D and Jolt; the regression scenes exact.
- Decision 0294 (the showcase): the gaits' cycles normalized and blended at the same moment of the stride, played at
  the cycle's rate for the body's speed — the planted foot slides half as much or less between gaits (walk to run 0.95
  → 0.50 m/s, run to sprint 1.29 → 0.35, stopping 1.44 → 0.73); the body leans into turns and with its speed's changes;
  walking or running it no longer steps off an edge (stopped at it, or along it at a slant; a beam walked along;
  sprinting still goes over).

## Milestone 153 — the body's weight while climbing; the city's houses built (2026-11-19)

- Decision 0290 (opt-in): a leap from a hold winds up, springs from rest and is caught with its speed, its hands thrown
  to the ledge ahead of the body at full IK weight and its feet pushing off the wall and braced again
  (`FellowTraversal3D.hang_leap_windup`); the hips on a damped spring behind the body — they swing on when a leap is
  caught and lag when it starts, never lower than the arms reach — and the limbs' targets eased
  (`FellowTraversalPose3D.body_sway`, `sway_frequency`, `sway_damping`, `sway_max`, `limb_smoothing`); a clip of its own
  for a mantle from a hang (`hang_clip`). `climb_check.gd`: a new lane `leap_style`; the other 36 value for value on
  GodotPhysics3D and Jolt; the regression scenes exact.
- Decision 0291 (opt-in): the hands on the stone — the traversal's hints say which hand grips its hold (`hand_grips`);
  `FellowTraversalPose3D.hang_fit` moves the hanging body until the shoulders are within reach of the gripped holds (the
  showcase's hands had been 20-35 cm short, floating before the stone). The showcase's demo no longer turns the climber
  round in the air, its back to the wall.
- The rooftops showcase: the hang braced lower (the feet under the hips, not drawn up to the chest) and its clips remade;
  leaps that wind up, fly with the legs together and swing in to the wall when caught, scaled to each move's time; a
  climb up from a hang (pulled up, a knee onto the top, standing up); a jump at a wall with the arms reaching for the
  hold; eased cross-fades. The city beyond the square rebuilt: 794 houses (30 prototypes, a near and a far set, as
  instances; 1.1 million triangles) with windows in their openings, shutters, sills, string courses, cornices, eaves on
  rafters, tiled hip and gable roofs with their ridges' tiles, terraces with altane, loggias, balconies and chimneys,
  each its own plaster's colour — in place of boxes with windows drawn on them; the golden hour's haze over the distance.

## Milestone 152 — climbing across, on narrow holds, over eaves and parapets onto the roofs; the RTX's rare failure narrowed (2026-11-19)

- Decision 0284: the hot workers' gate forced (`debug/gate_open_every`: one frame in N, 1 always open, -1 always
  closed) and its last 64 frames in a late fence's report. The nine failures of decision 0270 read again: each failing
  frame had the gate closed — its transparent pass replayed whole into the primary command buffer, not into secondary
  ones as decision 0283 had read it. `f516` (the gate held open): no failure in 30 runs. `f517` (stopped after 33
  runs each when the owner needed the laptop): held closed, 4 failures in 33, in runs where the gate never opened;
  as it is, none in 33. The failure is the closed frame's own path (cold workers, the whole replay, the render
  thread's submission); `f518` splits them when the GPU is free again.
- Decisions 0285-0289, climbing from hold to hold (`FellowTraversal3D`, opt-in): across a gap to a ledge to the side, or
  up and to the side, hand over hand (`hang_reach_side`, `TRANSFER_REACH_SIDE`); narrow holds held with the hands
  together (`hold_min_width`, `spread`); a hold under an eave caught and the eave's lip reached, near or far out, and over
  it onto the roof (the mantle's room on a sloping top had been wrong over 23°); a hold up and beside the hands reached
  across; holds close over each other found; a hold needs room for the hands; over a parapet from a hang onto the
  terrace behind it. `climb_check.gd`: 36 lanes (seven new), the 29 of milestone 151 value for value on GodotPhysics3D
  and Jolt; `--only` and `--times` for picture strips.
- The rooftops showcase: the pediments' bases and the eaves' fascia in the houses' collision (models and scene
  rebuilt); CasaCrema climbed from the street to its roof in 5 s; the player reaches across 0.8 m.

## Milestone 151 — climbing from hold to hold; the rooftops' people, photographs and ring of houses (2026-11-19)

- Decision 0282: climbing from hold to hold, as in Assassin's Creed (opt-in: `FellowTraversal3D.hang_reach_up`,
  `hang_brace_height`) — hanging, a ledge within `hang_reach_up` is climbed to hand over hand (`TRANSFER_REACH_UP`,
  0.75 s: the hands in turn, the body pulled up, the feet stepping up the wall) by pushing up or at the wall, one further
  up still leapt to; the body stands out from a ledge past a hold below it that stands out more (0.08 m steps to
  0.32 m) and stays out over its top; pushing up climbs onto what the hands hold; the feet braced on the wall found
  under the ledge; `hang_transfer_started` for the move's clip. `climb_check.gd`'s new `hold_climb` lane: caught, a
  reach, a leap, a reach past a corbel, over the top at 7.4 m, never in the wall (GodotPhysics3D and Jolt); the other
  lanes value for value; the regression scenes `climb`, `ledge_corners` and `traversal` exact.
- The rooftops showcase: the buildings climbed on their holds (sills and hoods, impost bands, the rustication's top,
  string courses, the bell tower's corbels and beams) with braced hanging, reaching and leaping clips — not free
  climbing; the square's people (passers-by, groups, people on the stone benches, stall keepers: tinted mannequins,
  robes, hats); a ring of houses round the square and along its streets; photographic materials from Poly Haven
  (CC0, `tools/fetch_textures.py`, outside the repository) in place of the procedural ones when fetched; the hay's exit
  on the physics ticks (no longer under the street), no screen-space reflections, SDFGI.

## Milestone 150 — climbing past courses and plinths; the rooftops showcase (2026-11-18)

- Decision 0281: free climbing past what stands out of the wall — an underside (a string course's, a cornice's) is no
  longer a face in the way, and the capsule stands out from the face as far as it must to be free (0.08 m steps up to
  0.48 m, for what is 0.3 m ahead too), eased back in. `climb_check.gd`'s `climb_course` and `climb_plinth` climb and
  mantle (they stopped at 0.9 m and 0.78 m); the other lanes value for value, on Jolt all pass; the regression scenes
  `climb` and `ledge_corners` exact.
- The showcase's rooftops (`showcase/rooftops/rooftops.tscn`): a Renaissance square at the golden hour in the manner of
  Assassin's Creed — its buildings, props and city modelled by code in Blender (`showcase/tools/blender`), a mannequin
  with 20 clips made there (gait cycles with IK-planted feet, mantles with root motion that `FellowTraversal3D`
  scales onto the ledge, hanging, climbing, the leap of faith), procedural materials, paving by zone, the Tuscan
  country with its trees, cloth, birds; the player on `FellowTraversal3D` climbing the 38 m bell tower to its belfry,
  a damped third-person camera, and a demo of shots (`-- --demo`).

## Milestone 149 — the head following the gaze; a jump round a corner; hair shadowed by lamps (2026-11-18)

- Decision 0278: `FellowHeadMotion3D.follow_gaze` (opt-in) — the head turns towards what its face looks at (past
  `gaze_dead_zone`, `gaze_follow` of the rest, up to `max_head_yaw` / `max_head_pitch`, eased over
  `gaze_follow_time`) and tells the face (`FellowFaceAnimator.set_head_turn()`), whose eyes turn the rest: a target
  60° to the left, the head 34.9° and the eyes 25.1° (without it the eyes stop at 30°). `face_check.gd`'s
  `head_gaze`; the earlier lanes and the regression scene `face` as before.
- Decision 0279: `FellowTraversal3D.hang_jump()` round a corner — hanging, the wish along and no edge along it: a ledge
  on the side of the wall past the corner, the body round it in the air (`TRANSFER_JUMP_CORNER`), turning a quarter,
  the wish held going on along the new edge. `climb_check.gd`'s `hang_jump_corner`; the other lanes and the regression
  scenes `climb` and `ledge_corners` as before.
- Decision 0280: `FellowHair3D.self_shadow_light` may be an omni or spot light — the hair's deep opacity map along the
  direction towards it, the material dimming that light: a lamp where the sun was, the same map and the hair dimmed as
  by the sun. `hair_check.gd --lamp=<m>`; the regression scene `hair` exact.

## Milestone 148 — free climbing; sound round edges (2026-11-18)

- Decision 0276: `FellowTraversal3D.free_climb` — a body pushing at a climbable face (`climb_mask`) with nothing to
  mantle onto climbs it: up and down, along it (the wish held turning with the face), round towers and corners, over
  its top (a mantle, or a hang with no room there), down to the floor, lunging over it with `hang_jump()`
  (`climb_jump_distance`, as far as the face goes); `climb_speed`, `climb_max_overhang`, `try_climb()`,
  `is_climbing()`, `climb_started` / `climb_finished` / `climb_jumped`. The mantle's path now keeps the capsule off a
  slab's face and on a sloping top's plane. `climb_check.gd`'s ten new lanes on both physics engines; the earlier
  lanes, `traversal_check.gd` and the regression scenes `traversal` and `climb` as before; 18 µs a climbing body a
  frame.
- Decision 0277: `FellowAcoustics3D.edge_diffraction` (opt-in) — a blocked source with no opening is heard round the
  edge of what blocks it (its side or its top) when louder that way, from the edge's direction; `edge_reach`,
  `edge_diffraction_db`. A source behind a 2 m pillar −21.3 dB with 46 % of its highs, from the right, instead of
  −40 dB through it; 64 sources +45 µs a frame.

## Milestone 147 — tracked vehicles and two-wheelers; the far shadow cascades without instances out of range; a garment's backstop (2026-11-18)

- Decision 0272: a directional cascade that begins beyond an instance range's end (the terrain's foliage, HLOD's
  instanced proxies and impostors) leaves those instances out — none of them is drawn that far (Frontier's and Slice's
  grass, to 80 and 90 m, no longer drawn into the cascades out to 400 and 300 m). Per cascade, so the shadow cache keeps
  it; `shadows/instance_range_cascades` (on); the statistic `shadow_range_skips`. Lavapipe: the same pictures; GPU
  timing pending. `terrain_check.gd --shadow_distance --foliage_kinds --grass_range`.
- Decision 0273: `FellowCloth3D.skin_backstop` / `skin_backstop_distance` — a skinned garment's free particles kept
  from going more than a distance behind their skinned places along the skinned normals: `cloth_check.gd`'s skirt
  without the hips' collider 5.9 cm into the hips, with the backstop (5 mm) none, at no measurable cost.
- Decision 0274: `FellowVehicle3D.steering_mode` `STEERING_SKID` (a steering gear holding the inner side's speed at a
  ratio of the outer's: straight, about the inner side, on the spot; at speed a share of the tightest turn the grip
  holds), `tracks` (each side's wheels turning together), `skid_turn_drive`; the FellowEngine menu's "Add Tracked
  Vehicle". `vehicle_check.gd`'s tracked vehicle: straight to 0.000°, 26°/s on the spot, 0.43 g at 30 km/h with full
  steering; the car's lanes as before.
- Decision 0275: `FellowVehicle3D.balance` / `max_lean` / `is_fallen()` — a two-wheeler balanced by its rider: the
  steering asks for a lean (within the grip and the lock), held by a torque about the forward axis, the front wheel
  turned to the turn the lean balances; upright at a standstill. The FellowEngine menu's "Add Motorcycle".
  `vehicle_check.gd`'s motorcycle: the lean as asked (19.35° for 19.33°, 38.66° for 38.66°), the turn's g the lean's
  tangent within 3 %, righted after a push that topples it without balance; GodotPhysics3D and Jolt alike.
- Decision 0270 continued: GPU checkpoints (`debug/gpu_checkpoints`) and the render graph's reordering and full
  barriers as settings (`debug/graph_reorder`, `debug/graph_full_barriers`); the hang caught again with the reordering
  off and with checkpoints — the GPU stopped inside one draw list (command 69 of its frame); a draw list's checkpoint
  now names its region, size and whether worker threads recorded it. The GPU paused before the next catch.

## Milestone 146 — a late fence reported; the terrain holes on Intel fixed (2026-11-18)

- Decision 0271: the terrain's holes' material discards at the end of its fragment, after its texture fetches and
  derivatives (undefined in a quad with a discarded fragment) — the holes' rims on the Intel GPU differed by 3-5
  levels from frame to frame and run to run; now every frame is the same. `terrain_holes`' golden blessed again (the
  rims, 0.08 % of the picture).
- Decision 0270: a frame's fence not signalled within `debug/late_fence_report_s` (2 s) is reported — the frame slots,
  the present and submit thread's jobs, the transfer workers, the Vulkan driver's swap chain semaphores, which of the
  frame's pass timestamps the GPU wrote — then waited for as before; a fence wait that finds the device lost prints
  `VK_EXT_device_fault`'s report. Diagnostics, off: `debug/sync_log` (the Vulkan driver records every submission,
  presentation and acquisition in order and checks each semaphore wait against the signals before it and each fence
  wait against the submissions; acquisitions get a fence that says whether the image was released; `regression.py run
  --sync-log`), `debug/gpu_checkpoints` (NVIDIA's markers before each command of the frame), `debug/graph_reorder` and
  `debug/graph_full_barriers` (Godot's compile-time switches of the render graph). FellowEngine's statistics count
  `late_fences`, `sync_log_anomalies`. Milestone 145's hang caught three times: at the same frame of Bistro's flight,
  every wait signalled, the GPU stopped inside the frame's work; none without the present thread or with the pass
  timestamps (too few runs to tell). Open.
- Decision 0268 on the RTX: the hair's self-shadowing costs the GPU nothing measurable (24 heads), +0.23 ms on the
  main thread's hair group. `hair_check.gd --scalp_mesh=1 --sun_turn=<degrees>`; `hair_crowd_check.gd` times the GPU.
- FellowBench: the stats' differences no longer fail on a boolean statistic (`memory_budget_from_driver`).

## Milestone 145 — Bistro streamed: the longer rare frames, and a hang (2026-11-18)

- Decision 0269: Bistro exterior's streamed textures' churn (4 800 loads and 2 200 releases in a 30-second flight,
  each swap remaking its materials' uniform sets) made its rare frames longer; releases held 10 s instead of 2 s:
  p99 7.3 → 5.9 ms, the render thread's 3.6 → 2.7 ms, 50 MB more video memory. Not the swaps' bursts (a per-frame cap
  tried and removed) nor the evaluation. The default stays 2 s: three of 28 runs held 10 s hung (a frame's fence never
  signalled, the GPU idle), under investigation. FellowEngine's statistics count `material_uniform_sets_created`;
  `benchmarks/tools/crash/minidump_stacks.py` reads every thread's call chain from a crash or hang report's minidump.
- The terrain holes' differences on Intel are from frame to frame within a run too, with FellowEngine on only.

## Milestone 144 — hair shadowing itself (2026-11-18)

- Decision 0268: `FellowHair3D.self_shadow` (opt-in; on in the "Add Hair" preset) — the hair shadows itself from a
  directional light: each frame its guides' points splatted into a deep opacity map across the light (cells twice the
  guides' spacing, 32 slices along it; what each point's strands cover, by the segment's sine to the light), each
  point's share of the light `exp(-self_shadow_density × the strands in front)` in the guides' texture, the strands
  dimming that light's diffuse, specular and transmitted light by their guides' shares. On the worker threads with the
  simulation, about 75 µs a head; without it the material and the pictures as before (the regression suite exact).
  `hair_check.gd --self_shadow=1`, `hair_crowd_check.gd --self_shadow=1`.

## Milestone 143 — milestones 137-142 on the laptop's GPUs (2026-11-18)

- On the RTX: Bistro exterior's DDS textures streamed (decision 0264) load in 1.5-1.7 s instead of 2.9-3.4 s with
  1.70 GB of video memory instead of 3.08 GB, the frame +2 % (the rare long frames 2 ms longer: next); Crowd Lab with
  `animation/update_lod` (0265) −32 % frame time; Frontier Lab's groups in two levels (0262) the same draws in its
  flight (the second level shows from outside the world); milestone 33's device loss (0133, 0267) no longer happens
  with the clouds' shadow map written and read in one frame — with a build from before milestone 142's fixes too: the
  double buffer kept.
- On the Intel GPU: City Lab 13 % faster than stock once the GPU's clock has risen (milestone 136's +7 % was its ramp);
  `run_benchmarks.py`'s heat soak runs the first build as it will be measured (it had heated the RTX). The terrain
  holes' run-to-run differences there narrowed to FellowEngine's renderer and the patches over the holes, none of 23
  settings off alone removing them.

## Milestone 142 — the frame under Vulkan's validation (2026-11-18)

- Decision 0267: the image regression suite, PBR Lab and five labs run under the Khronos validation layer's core and
  synchronization validation on lavapipe; four invalid synchronizations fixed, the same pictures bit for bit — the
  bloom's mips' first transition each frame without the stage of the clear that preceded it, the terrain virtual
  texture's sRGB view of an atlas created without it, an upload's transition to the shaders' read layout with no
  destination access (stock Godot's code: a read-after-write hazard), and a buffer's read-to-read barrier with a
  shader's read as source access and a copy's stage (the graph's code is stock's: a MultiMesh copied into the culling's
  pool). Afterwards nothing but the layer's own message. `debug/cloud_shadow_same_frame` (diagnostics) for milestone
  33's device loss: no hazard on lavapipe, the double buffer stays. The suite's README: its run under validation.

## Milestone 141 — streamed meshes in three levels (2026-11-17)

- Decision 0266: `bake_proxies()`'s `mesh_middle_ratio` (0: none) saves a middle level of each streamed mesh;
  `FellowWorldStreamer3D.mesh_middle_distance` shows it between `mesh_distance` and that distance, loaded and swapped
  as the full mesh is. World Lab with curved props, seen over the roofs: the full meshes within 20 m and the middle
  level within 70 m 25.1 MB of buffers instead of 33.3 MB (full within 70 m), 91 more of 518 400 pixels off the world
  all loaded. `world_proxies_check.gd --mesh_middle_ratio --mesh_middle_distance --rocks --ground`.

## Milestone 140 — far characters animate less often (2026-11-17)

- Decision 0265: `animation/update_lod` (opt-in) — an AnimationPlayer or AnimationTree in the idle or physics process
  evaluates every frame within `update_lod_distance` (20 m) of its camera, every 2nd, 4th, … frame farther (at most
  every `update_lod_max_interval`-th, 8), every `update_lod_offscreen_interval`-th out of view, each on its own frames,
  a skipped frame's time added to its next evaluation. Crowd Lab's 256 characters on a 120 m field: 50 evaluations a
  frame instead of 256, the main thread's process step 3.4 → 1.2 ms; the near characters unchanged.
  `bench/animation_lod_check.gd`, Crowd Lab `--crowd_process=1`.

## Milestone 139 — DDS textures streamed (2026-11-17)

- Decision 0264: with `streaming/textures`, a 2D `.dds` file of a compressed format with its full mip chain (loaded by
  Godot itself, as Bistro's) reads only its tail and registers its chain with the RenderingServer, streamed like an
  imported texture. Streaming Lab as DDS: the same residency as its `.ctex` files at every camera (13.5-42.9 MiB of 384
  MiB at street level), loaded in 11 ms instead of 1 077 ms. Streaming Lab `--streaming_dds=1`,
  `world_proxies_check.gd --dds=1`.

## Milestone 138 — proxies' textures streamed (2026-11-17)

- Decision 0263: `bake_proxies()`'s `texture_files` (on) writes each textured proxy's, group's and level's texture
  beside it as `<proxy>_albedo.ctex`, a `CompressedTexture2D` its material reads — streamed with `streaming/textures`
  like any imported texture. World Lab's 16 × 16 cells from outside: 6.9 MB of the proxies' 24.2 MB of textures
  resident, the same picture; every lane bit for bit the same as with the textures whole (without TAA).
  `world_proxies_check.gd --texture_files`, `--taa=0`, `proxy_textures` with streaming on.

## Milestone 137 — levels of proxy groups (2026-11-17)

- Decision 0262: `bake_proxies()`'s `group_levels` (1: as before; at most 4) groups the groups' proxies again, level by
  level, each set with one coarser proxy baked from the proxies below it (their meshes and textures; a terrain's edges
  kept), drawn from where all of them would be, their visibility parent, hidden while any of them is. Its objects keep
  at least what an error of `terrain_error` pixels needs there, its texels take the surfaces facing them. World Lab's
  16 × 16 cells seen from outside with three levels: 8 draws and 31 k triangles instead of 128 and 67 k, as close to
  the world all loaded. Every proxy's faces now face the right way (a simplified triangle's normal had taken its side
  from one of its welded corners' faces: walls lit from behind) — World Lab's streamed view 1.05 → 0.42 % of the
  picture off the world all loaded. The editor's dialog has the levels; `world_proxies_check.gd --group_levels
  --far=1` (the far views without TAA), Frontier Lab `--frontier_group_levels`.

## Milestone 136 — a second GPU: the laptop's Intel GPU (2026-11-17)

- FellowEngine's first runs on another vendor's GPU and driver (the Core Ultra 9 275HX's Intel GPU, `--gpu-index 1`).
  A crash found and fixed (decision 0261): Intel's driver crashed reading the Vulkan pipeline cache for its periodic
  save while other threads created pipelines — stock Godot 4.7.2 too; `frame/pipeline_cache_exclusive` (on for Intel
  GPUs) reads it only while none is being created (`bench/pipeline_cache_stress.gd`: 10 of 10 runs crashed without, 0
  of 10 with). The regression suite's 38 scenes on Intel within a level of lavapipe's on average; FellowEngine's
  defaults faster than stock in 8 of 9 scenes at 720p (Sponza −49 %), City Lab 7 % slower. `debug/wait_pipelines` and
  the suite's `--wait-pipelines`; `FELLOW_GODOT_ARGS` for the agent toolkit.

## Milestone 135 — fading instances' shadows fade (2026-11-17)

- Decision 0260: the shadow passes dither the fades the view does — by distance with `geometry/dithered_fade`, and the
  shares of decision 0258's cross-overs — by the main camera, with the same noise and side: a fading caster's shadow
  fades with it and two handing over cast one shadow (directional cascades, spot lights, omni lights' dual paraboloids;
  an omni light's cube map whole while fading). Fading casters leave the directional caches meanwhile and redraw their
  positional lights' shadows; a caster faded out entirely is not drawn. A streamed mesh's swap keeps one shadow. The
  image regression suite exact. On the RTX: 8 000 casters mid-fade the same GPU time (+0.6 ms of the renderer's CPU);
  Frontier Lab crossing over 4.15 ms against 4.24 ms. `bench/dithered_fade_check.gd` section 8 (`--only=shadows`).

## Milestone 134 — streamed cells and meshes cross over (2026-11-17)

- `FellowWorldStreamer3D.crossfade` (decisions 0258, 0259): a streamed cell's content and its proxy cross over when it
  loads and unloads (the content kept as a ghost fading out, then freed), terrain regions included, and its streamed
  meshes' swaps between stand-in and full mesh too — dithered (`fellow_instance_set_dither_alpha()`), no hole halfway.
  Frontier Lab crossing over in 0.5 s: the same frame time as switching. `bench/dithered_fade_check.gd` sections 6-7;
  Frontier Lab `--frontier_crossfade`.

## Milestone 133 — hand-overs per instance dithered (2026-11-17)

- `FellowTerrainFoliage.impostor_fade` and `FellowHLOD3D.fade` for the instanced proxies (decision 0257): the hand-overs
  made per instance on the GPU — a tree to its impostor, a repeated mesh to its HLOD proxy — dithered over a band
  instead of switching. The MultiMesh culling writes each instance's fade after its data
  (`fellow_instance_set_instance_range_margins()`), the scene shader dithers it as decision 0256's fades, the side
  coming in keeping the other pixels: no hole (the check's foliage and HLOD). Frontier Lab's forests faded over 20 m:
  4.21 ms against 4.25 ms switching.

## Milestone 132 — dithered fades (2026-11-17)

- `rendering/fellow/geometry/dithered_fade` (off; decision 0256): an opaque instance fading at its visibility range
  (its own fade or its visibility parent's) is drawn in the depth pre-pass and the opaque passes with a share of its
  pixels kept by a dither moving with TAA's frames, instead of blended in the transparent pass — solid instead of
  see-through, instanced, lit as opaque; the level coming in keeps the other share, so two levels crossing over cover
  every pixel once. Two specialization bits, set only on fading instances' draws (the regression suite exact).
  `FellowHLOD3D.fade` and `bake_proxies()`'s `group_fade` fade their hand-overs instead of popping. On the RTX: 4 000
  balls all mid-fade +0.9-1.7 ms of GPU against blending, −0.7 ms of the renderer's CPU; City Lab's HLOD fading the
  same GPU time either way. `bench/dithered_fade_check.gd`; City Lab `--city_hlod_fade`, `--city_hlod_margin`.

## Milestone 131 — milestones 124-130 on the RTX; terrain proxies by error (2026-11-17)

- `bake_proxies()`'s `terrain_error` (decision 0255): a terrain's streaming proxies are simplified apart from the rest
  as far as 2 pixels of error allow where they are first drawn, not to `ratio` — 5 % of a region's triangles had left
  a fan from its locked edges over the valleys, and Frontier Lab's far groups buried a town. World Lab with ±60 m
  hills: the groups' ground 9.4 → 0.5 m off on average. The editor's dialog has the error; Frontier Lab bakes at the
  distances it streams at (version 8).
- The laptop's measurements of milestones 124-130 in their decisions (0248-0254): the hair's GPU cost and level of
  detail, its crowd on 24 threads (10.4×), World Lab's groups (347 → 107 draws, a tenth of a millisecond), the textured
  proxies' bakes, the HLOD bakes (the town's build 1.7 s → 7 ms, the forest's impostors at once).

## Milestone 130 — HLOD merged proxies baked into files (2026-11-16)

- `FellowHLOD3D.bake_merged_proxies()` (decision 0254): the merged proxies and their detail levels baked into files
  under a signature of each cell's members; `build()` takes a cell's mesh when its members are as baked, else merges
  it (a stale bake can only miss). A town of 1 600 houses builds in 9 ms instead of 2.5 s. Project > Tools > Bake HLOD
  (was Bake HLOD Impostors) bakes the merged proxies and the impostors. `bench/hlod_merged_files_check.gd`.

## Milestone 129 — HLOD impostors baked into files (2026-11-16)

- `FellowHLOD3D.bake_impostors()` and Project > Tools > Bake HLOD Impostors (decision 0253): the impostors baked ahead
  into files beside the scene, kept in the node's `impostors` (by their meshes' files) and taken by `build()` at once —
  a forest's impostors from the first frame instead of after 68 frames of baking; the picture as the run-time bake's
  (within lavapipe's frame-to-frame floor). The impostor baker asks for frames while it runs (in the editor it waited
  for a redraw between views). `bench/hlod_impostor_files_check.gd`; the editor check's HLOD step.

## Milestone 128 — one proxy for a group of far cells (2026-11-16)

- `bake_proxies()` groups the cells 4 × 4 (`group_cells`) and bakes one proxy of each group's content, drawn beyond the
  distance at which none of its cells can be loaded as its cells' proxies' visibility parent and hidden while one of
  them is loaded (decision 0252): World Lab's view 347 → 107 draws, 0.43 → 0.65 % of the picture off. A terrain's
  outer edges stay locked across a group. The editor's dialog has the group size; `stream_back.gd` checks the groups.

## Milestone 127 — textured streaming proxies (2026-11-16)

- `bake_proxies()` bakes a texture for a cell's proxy where its materials have textures (decision 0251): the proxy
  unwrapped (xatlas), each texel the colour the cell's surface under it draws (material colour, vertex colours, the
  albedo texture at the level of the texel's size), BC1 with mipmaps in the proxy's file; `texel_size` 0.5 m,
  `max_texture_size` 512. A village of atlas-textured houses from 300 m: 50 → 11 % of the picture more than 16 levels
  off, about 30 KB a cell. Proxies are now simplified by meshoptimizer without locked borders or pruning (Godot's LODs
  had deleted nearly all of the village's 144 houses), vertex-coloured ones coloured per corner. The editor's dialog
  has the texel; `bench/proxy_texture_check.gd`.

## Milestone 126 — hair on the worker threads (2026-11-16)

- Every `FellowHair3D` of a frame stepped on the worker threads at once (decision 0250): 24 heads' 5.8 ms of steps in
  3.5 ms of the main thread on two cores (1.9×); `get_global_stats()`. `bench/hair_crowd_check.gd`.

## Milestone 125 — hair on a head's mesh; fewer, wider strands far away (2026-11-16)

- `FellowHair3D.scalp_mesh` (decision 0249): roots on a head mesh's painted faces (an egg-shaped head: within 0.4 % of
  its surface, none on the face). `lod_distance`: beyond it a share of the strands by the square of the distance, each
  wider in proportion (at 8 m 2 398 strands, lavapipe's frame 773 → 259 ms, the hair looking the same);
  `simulation_distance`. `bench/hair_lod_check.gd`.

## Milestone 124 — hair of strands (2026-11-16)

- `FellowHair3D` (decision 0248): guide strands on a head's scalp simulated on the CPU (lengths exact, a pull to the
  styled shape, gravity, damping, the scene's wind, the scalp's sphere and sphere or capsule colliders), and many more
  strands drawn between them on the GPU as camera-facing ribbons at least a pixel wide with a hair shading model
  (Kajiya-Kay, shifted highlights, light from behind); motion vectors follow the strands. "Add Hair" in the
  FellowEngine menu; `bench/hair_check.gd`, the regression scene `hair`.

## Milestone 123 — the parts that fall break where they land (2026-11-15)

- `FellowDestructible3D.landing_break_speed` (decision 0247; 0 by default): a part a structural object drops breaks
  where it lands hard enough — the pieces near the contact each a body, the rest split along the bonds that hold (a
  toppled pillar in pieces where it struck, a balcony fallen 3 m broken at its edge). `bench/landing_check.gd`.

## Milestone 122 — destruction under load: bonds that carry the weight, and crack (2026-11-15)

- `FellowDestructible3D.strength` (decision 0246; 0 by default): a structural object's touching faces are elastic
  bonds; at each blow and `update_structure()` the structure's stresses under its weight (and `add_load()`'s loads) are
  solved and the bonds past the strength crack, the worst first — an overhang breaks off at its root, a span over a hole
  falls, a balcony gives way at the wall; the forces balance to 10⁻⁷ of the weight, the root stress of a cantilever
  near a beam's. A collapse goes on over frames within a deterministic work budget (a 128-piece wall: 22 frames).
- `anchor_mode` Static Bodies: the pieces touching another static body stand on it (a balcony on a building's wall).
- `bench/stress_check.gd` (ten lanes, both physics engines), the regression scene `stress`.

## Milestone 121 — any frame's GPU passes in the editor; a span of frames as a graph (2026-11-15)

- The debugger's FellowEngine Hitches tab's **Capture GPU Frame** (decision 0243): the running game's next frame's GPU
  passes, longest first and on the time line, a row per queue, with the hitch sampler on or off; the game captures its
  pass timestamps only until that frame is read back.
- **Record GPU Frames** (decision 0244): every frame of the next seconds as a graph (the time since the frame before,
  the GPU's passes), any frame's passes on the time line.
- The agent toolkit's `run --passes` (decision 0245): the GPU's time by render pass, longest first, in `report.json`.

## Milestone 120 — asynchronous compute off by default; the driver's video memory budget (2026-11-15)

- `rendering/fellow/frame/async_compute` off by default (decision 0241; it was on for NVIDIA GPUs): measured again on
  four scenes with the passes timed by queue — 1.5-3.7 % of the GPU's time in Bistro and Frontier Lab, none in Sponza,
  and about once in two to five minutes the main queue waiting 13-18 ms at its join (a missed frame at 60 Hz; Sponza 8
  in 30 minutes on, none in 15 off).
- The operating system's video memory budget and the process's usage read from the driver every frame
  (`VK_EXT_memory_budget`, decision 0240): FellowEngine's statistics, Performance monitors; `streaming/texture_budget_auto`
  (off) makes the streamed textures' budget follow it.
- The hitch sampler's GPU hitches say when the asynchronous part began into the frame and how long it took; in the
  debugger's FellowEngine Hitches tab a GPU hitch's passes are drawn on a time line, a row per queue (decision 0242).

## Milestone 119 — downloads returned whole; the GPU's hitches, scripts' frames and hitches in the editor's debugger (2026-11-15)

- `RenderingDevice.buffer_get_data_async()` and `texture_get_data_async()` return every byte with FellowEngine on
  (decision 0236): stock left a texture that is not square without its last mips, and dropped the parts of a download
  copied before the download staging ring's wait (a 144 MiB buffer came back 89 % wrong). `bench/readback_check.gd`
  checks uploads and downloads byte for byte.
- The hitch sampler's GPU side (decision 0237): the renderer's pass timestamps captured every frame; a GPU frame whose
  passes, or the gap before them, exceed the threshold is reported with the passes longest past their averages.
- The debugger's FellowEngine Hitches tab (decision 0238): a game run from the editor lists its hitches as they happen,
  named, with the exit report's text; Record starts the sampler in a running game.
- Script frames (decision 0239): in GDScript's debug builds a hitch names the script functions and lines it ran.
- Frontier Lab (the 4 km open world streamed at 45 m/s) on the RTX with the sampler: no frame step and one GPU frame
  over 16.7 ms in three 90-second flights (3.9 ms frames, p99.9 6.0 ms).
- The GPU's rare 21-23 ms frames placed (job f460): about one in five minutes of Sponza streamed, all with asynchronous
  compute on (the GPU stalled about 15 ms where its part runs); none in 15 minutes with it off.

## Milestone 118 — compressed uploads staged as they are copied; cloth edges kept apart (2026-11-15)

- `rendering/fellow/frame/transfer_tight_staging` (decision 0234, on): a block-compressed texture's upload reserves
  staging for its rows of blocks — stock reserved its rows of pixels, 4 times the data with 4x4 blocks. Sponza streamed's
  transfer workers end with 160-192 MiB of staging instead of 512; the same copies, pictures and frames.
- Decision 0233 confirmed on an idle GPU; the optional staging trim now frees on the render thread (a run with it on had
  hung at exit waiting for its free task).
- `FellowCloth3D.self_collision_edges` (decision 0235): the cloth's edges kept off its other layers' edges — a towel
  dropped across a bar of the same cloth between their particles held 3 cm above it instead of passing through.

## Milestone 117 — a hitch sampler, and the rare long frames it found; a garment's distance shaped (2026-11-14)

- `rendering/fellow/debug/hitch_sampler`, `hitch_sampler_ms` (decision 0231): a watchdog thread samples the stack of a
  frame step that runs past half the threshold (about every millisecond, with the thread's CPU time, the other threads
  in turn) and reports the steps over it, named, when the engine exits — in a release template too (Windows x86-64:
  names from a PDB or a linker map, `linkflags=/MAP`; Linux: the executable's symbol table, `FELLOW_KEEP_SYMBOLS=1`).
- Sponza streamed's rare 25-46 ms frames found: the render thread in `vkQueueSubmit()` waiting for a lock the NVIDIA
  driver held while a worker freed a 256 MiB block of the memory allocator (30-34 ms), after decision 0225's staging
  trim had emptied it. `rendering/fellow/frame/transfer_staging_trim` is now off by default (decision 0233): no such
  frame in eight flythroughs (three of 32-36 ms in eight with it on); it keeps up to 512 MiB of host memory.
- FellowEngine's statistics count the driver's device memory allocations and frees with their time (`memory_*`).
- `FellowCloth3D.skin_distance_mode` (decision 0232): a garment's distance from the skin a share a particle, growing
  along the cloth from its pins (a skirt's waist on the hips, its hem free) or painted in the vertex colours' green.
- FellowBench `--vsync=mailbox` (diagnostics); the present thread named in thread lists.

## Milestone 116 — cloth following the skin; no frame waits for a large copy (2026-11-14)

- `FellowCloth3D.follow_skin`, `skin_max_distance`, `skin` (decision 0230): a source mesh with bone weights skins each
  particle with the skeleton as Godot skins the mesh; the pinned particles follow their skinned places (a skirt's
  waistband 51.5 mm → 0 from the body's skin), the free ones within a distance of theirs; past the simulation distance
  the cloth is skinned.
- `rendering/fellow/frame/transfer_large_own_submit` (decision 0227) measured on the RTX and on by default: Sponza
  streamed no longer makes the frame wait for copies over 4 MiB (22-24 a flythrough, 54-60 with a 256 MiB budget, then
  0-1); the GPU's frame the same. New statistics: `transfer_frame_large_submits`, the render thread's worker acquisitions.
- The build without a warning (`FellowTerrain3D`'s locals no longer shadow `Node::data`).

## Milestone 115 — the frame's waits on uploads; cloth layers thin and with friction (2026-11-14)

- The frame's end counts the transfer workers it found held by another thread's upload and its time waiting
  (`transfer_submit_waits`, `transfer_submit_wait_usec`). `rendering/fellow/frame/transfer_large_own_submit` (decision
  0227, off until measured on the RTX): uploads above 4 MiB off the render thread submit their worker's earlier work and
  their own copy themselves; lavapipe's Streaming Lab: 73 → 17 ms of waits in a flythrough, the same pictures.
- `FellowCloth3D.self_collision_triangles` (decision 0228): particles kept off the other layers' triangles too, layers a
  quarter of an edge apart without passing through each other (a heap's particles through a layer 71 → 0 at 2.8 cm).
- `FellowCloth3D.self_collision_friction` (decision 0229): friction between a cloth's layers (a heap on a 25° slope held
  by its own layers).
- The regression suite's captures with Godot's separate render thread read the frame drawn last (`render_thread/rain`
  differed under load: a frame early or late).

## Milestone 114 — the upload workers' staging; FSR 3.1's accumulation stays in full precision (2026-11-14)

- Video memory as the driver counts it (every heap) split in FellowEngine's statistics and the debugger's Monitors tab:
  `FellowEngine/Video memory (device)` (the GPU's own heaps) and `Upload staging` (RenderingDevice's transfer workers'
  staging buffers, host memory); FellowBench samples them every 30 frames along a run. Sponza streamed ended with four
  workers of 128 MiB each — 512 MiB of the 2 854 MiB reported — the device's heaps 127 MiB lower than without streaming.
- The workers' staging released when uploads pause (decision 0225, `rendering/fellow/frame/transfer_staging_trim`, on;
  `transfer_staging_trim_idle_s`, 5 s; the largest buffer kept, the frees on a worker thread): the same frames, their
  times within the runs' spread. Shorter idle times made frames wait for fresh buffers (p99.9 +3-8 ms): rejected.
- Rejected after measurement: FSR 3.1's accumulation in half precision on NVIDIA GPUs (decision 0224: no faster on the
  RTX at 4K, its pictures 42-50 dB from full precision's); large uploads reusing a big worker (decision 0226).

## Milestone 113 — Sponza streamed on the RTX; FSR 3.1's passes (2026-11-14)

- Texture streaming measured in Sponza on the RTX (milestone 45 measured Streaming Lab only): with a 256 MiB budget video
  memory's peak 1 626 MiB against 2 597 without streaming, the GPU's frame the same (6.17 against 6.16 ms), the first
  frame 20-25 % sooner, the cameras' captures 36-47 dB from streaming off.
- A streamed texture's swap no longer invalidates the directional shadow caches through materials whose shadows cannot
  read their textures (decision 0222, `rendering/fellow/streaming/texture_swaps_keep_shadows`, on, exact): Sponza's
  invalidations 71 → 32 a run (the alpha-tested materials' left), the cascades built 262 → 214 times.
- The streaming budget's bias coarsens the level each texture would use, not its estimate under magnification, and the
  budget is then filled, levels first to the textures furthest from what the cameras need (decision 0223,
  `rendering/fellow/streaming/texture_budget_from_used_level`, on; no change without a budget): Sponza's 256 MiB budget
  held 255 MiB instead of 129, half the swaps, camera 03 43.2 → 46.8 dB.
- FSR 3.1's passes timed one by one in the profiler (`FSR 3.1: accumulate and sharpen`, …): at 4K (50 %) the
  accumulation is 1.40-1.45 ms of the upscaler's 2.31-2.38 on the RTX.

## Milestone 112 — cloth that tears and keeps off itself (2026-11-14)

- `FellowCloth3D.tear(position, radius)` and `tear_strain` (decision 0220, 0: off): edges break — cut, or stretched past
  that fraction of their length; their triangles go (a hole), the tethers are found again (a part cut from its pins
  falls); the signal `torn`, `reset()` makes it whole. A ball through a sheet held at its corners tears it open; a flag
  cut off its pole falls to the ground.
- `FellowCloth3D.self_collision` (decision 0221, off): no two particles closer than `self_collision_distance` (0: three
  quarters of the mean edge) but neighbours at rest — a sheet falling in a heap lies in folds (the nearest two 8.5 cm
  apart, against 0.65 cm without); +22 % of the cloth's worker time for flags in the wind.
- FellowEngine's stats split GodotPhysics3D's broadphase update (the tree's optimisation, the culls, the pairs' loop) and
  count the pairs made and freed.

## Milestone 111 — FSR 3.1 at 1440p and 4K; each source's own room; the broadphase's pairs (2026-11-14)

- FSR 3.1 measured at 2560 × 1440 and 3840 × 2160 on the RTX (FellowBench's new `--render_size=WxH`): at 50 % the
  frame 44-48 % shorter than TAA's at native resolution (Bistro 4K 13.50 → 7.24 ms, Sponza 18.43 → 9.57 ms), at 33 %
  55-61 %; the pass 0.92-0.98 ms at 1440p and 2.31-2.36 ms at 4K at 50 %; half precision gains nothing on NVIDIA.
- `FellowAcoustics3D.source_rooms` (decision 0218, 0 by default; "Add Acoustics" sets 2): a source in another room
  than the listener's is sent to a reverb of its own room's (a hall heard from the open keeps its 1.35 s decay, a
  closet its 0.29 s); +15 µs a frame for 64 sources on the laptop.
- GodotPhysics3D's broadphase drops on the worker threads the culls' hits that are pairs already (decision 0219,
  `rendering/fellow/physics/pair_prefilter`, on): the pile −9.6 % at 2 000 bodies, −13.3 % at 5 000, −14.0 % at 10 000,
  the same hashes as stock's; FellowEngine's GodotPhysics3D 3.3 × stock's at 5 000 and 10 000 bodies.
- "Add Car" gives the car two doors on hinges (opening outwards, 70° at most), detachable with the bumper.
- Thirty minutes of the slice on the RTX: 239 fps, 0.21 hitches a minute, none compiling, nothing growing.

## Milestone 110 — rigid bodies by the thousand (a measurement, 2026-11-13)

- Physics Lab's pile at 2 000, 5 000 and 10 000 bodies on the laptop, stock against FellowEngine (the same results):
  GodotPhysics3D 26.5 → 12.2, 106.8 → 40.0, 395 → 144 ms a tick (× 2.2-2.75); Jolt the same as stock (3.1, 10.3-10.5,
  24.3-24.4 ms). At Godot's default Jolt limits 10 000 bodies in contact overflow its buffers (contacts ignored, the
  runs no longer repeatable, in stock too): `physics/jolt_physics_3d/limits/*` raised, they repeat.
- The regression suite's scene `vehicle_damage`: a car dented, a wheel bent, its bumper hanging, its mirror off.
- `FellowVehicleDamage3D.engine_smoke` (on): with `engine_power_loss` set, a hurt engine smokes — dark smoke from
  above `engine_position`, as much as the dent there is deep (from a tenth of `max_depth`); `is_engine_smoking()`.
- `FellowVehicleDamage3D.suspension_damage` (m, 0: off): a dent reaching a wheel shortens its suspension's travel (a
  bent strut): 0.06 m at a side hit by the front-left wheel took 3.0 cm, that corner 2.3 cm lower, the diagonal one
  0.8 cm higher; `get_wheel_sag()`; `repair()` gives it back.
- Hinged parts: a detachable part with the metadata `fellow_hinge_axis` hangs on a `HingeJoint3D` along it, limited by
  `fellow_hinge_limits` (a door hit at its rear end hangs from its front edge and swings open in a right turn at
  25 km/h: 95° without a limit, 74° with (0, 70)).
- The FellowEngine menu's "Add Car" makes a car that takes damage: its body subdivided for dents, a bumper, and a
  `FellowVehicleDamage3D` (`wheel_bend` 4°, `engine_power_loss` 0.4, the bumper hanging at 6 cm and off at 16 cm).

## Milestone 109 — parts that hang before they come off (2026-11-13)

- `FellowVehicleDamage3D.hang_depth` (decision 0217): a part dented that deep hangs from the vehicle on a `PinJoint3D` at
  its end farthest from the hit (a bumper hit at its right end swings down from its left end), then comes off at
  `detach_depth`; `part_hanging(part, body)`, `is_part_hanging()`; 0 by default.

## Milestone 108 — parts that come off (2026-11-13)

- `FellowVehicleDamage3D.detachable_paths` (decision 0216): a part dented `detach_depth` deep (0.12 m, added up over
  impacts at its point nearest each) falls away as a `RigidBody3D` of `detach_mass` (8 kg) that does not collide with
  the vehicle; the signal `part_detached(part, body)`, `is_part_detached()`; `repair()` puts it back. A bumper kept
  after a light hit, off in a 30 km/h crash, lying still by the wall.

## Milestone 107 — dents that reach the running gear (2026-11-13)

- `FellowVehicleDamage3D` (decision 0215): `wheel_bend` — a dent reaching a wheel bends its toe the way the push turns
  it (a side hit ahead of the front-left wheel: +2.5°, the car pulls 24.5° right in 6 s at 40 km/h); `engine_power_loss`
  at `engine_position` — a front-end hit takes the engine's torque (74 % left: 0-100 km/h 6.27 → 7.63 s); both 0 by
  default, `repair()` puts them back; `get_engine_power()`, `get_wheel_toe_change()`.
- `FellowWheel3D.toe`: the wheel's alignment (degrees, + in).

## Milestone 106 — Windows: a refused connection seen at once (2026-11-13)

- A stock bug fixed in `drivers/windows/net_socket_winsock.cpp` (decision 0214): Godot polled a connection in progress
  by calling `connect()` again, which starts another attempt after a refusal, so a refused TCP connection was reported
  only at the 30 s timeout; the socket's error is now checked first. `StreamPeerTCP` to a closed port: 30 s → 2.05 s;
  crash reports to a collector that is down, or to `localhost` whose IPv6 address refuses: 30 s → 2.05-2.08 s.

## Milestone 105 — vehicles dented where they hit (2026-11-13)

- `FellowVehicleDamage3D` (decision 0213): a child of a `FellowVehicle3D` reading its body's contacts; an impact past
  `impulse_threshold` (2 500 N·s in a step) pushes the vertices of the vehicle's meshes (not the wheels') near it into
  the body, `softness` deep for the excess, falling off over `radius` (0.7 m), at most `max_depth` (0.3 m); the meshes
  copied at the first impact, their normals recomputed; `repair()`, `apply_impact()`, `get_damage()`, `impacted`. A wall
  at 30 km/h: the front 9.3 cm, the rear untouched; at 5 km/h and over ten bumps nothing.

## Milestone 104 — the head moving with what the face says (2026-11-13)

- `FellowHeadMotion3D` (decision 0212): a skeleton modifier following a `FellowFaceAnimator` — a nod at each of the
  voice's stressed syllables (6°, its lowest point 0.12 s after it, a critically damped pulse), a sway of the three
  axes (0.5° at rest, up to 2° more while the face speaks), shared between the neck and the head, over whatever the
  animation plays. `FellowFaceAnimator.get_emphasis_count()`, `get_last_emphasis_strength()`, `get_speech_activity()`.
  Three lanes (six nods at six sounds, the bones as the angles say; the sway at rest and speaking; untouched at 0); a
  head 0.38 µs a frame.

## Milestone 103 — far from the origin: double precision (2026-11-13)

- FellowEngine builds and runs with `precision=double` (decision 0211): GCC and MSVC; 103.68 km out the terrain and
  lights identical to the near picture, the fire within one level, characters and cars within 0.1-0.2 % of the pixels
  (single precision: 6.6-7.2 %). Fixed: the camera's position kept negated for shaders in double builds (stock: the
  water vanished, the snow and the rain's wetness wrong even near the origin); the terrain's collision heights in
  double builds; the gas volumes, clouds, atmosphere and rainbow traced relative to the camera (single precision too);
  the clouds' camera kept on top of the planet (it rose 1.7 km at 100 km). `regression.py far` checks it. Cost: Frontier
  Lab +0.8 %, City Lab +3.8 %, Crowd Lab +13 % (the CPU). Six regression goldens within 1-4 levels or changed by the
  cape scene's script.

## Milestone 102 — crash reports sent to a collector (2026-11-13)

- `FellowCrashReporter.upload_reports()`, `debug/fellow/crash_reports/upload_url`, `upload_automatically`,
  `upload_minidumps` (decision 0210): the reports waiting on the machine sent on a thread, oldest first, as
  `multipart/form-data` with the minidump in `upload_file_minidump` (Sentry's, BugSplat's and Backtrace's form) and
  the kind, reason, project, version and commit as fields; accepted ones moved into `sent/`, refused or unanswered ones
  kept; `report_uploaded`, `uploads_finished`; HTTPS with the certificate checked. Six lanes against a collector on the
  machine (refused, unreachable, accepted, TLS trusted and not, on their own).
- A stock GDScript bug fixed (marked in `modules/gdscript/gdscript.cpp`): a lambda connected to a module singleton's
  signal (`NavigationServer3D`'s too) corrupted the heap at exit; `GDScript::~GDScript` now lets go of the lambdas
  that outlive it.

## Milestone 101 — wheels that meet the ground with their shape (2026-11-13)

- `FellowWheel3D.contact_shape` and `width` (decision 0209): a wheel's ground found by sweeping a sphere or a cylinder
  of the tyre down its suspension instead of a ray — a curb met by the tyre's front and climbed over several steps
  (0.12 → 0.05 m a step, the body's jolt 0.70 → 0.47-0.53 g), a trench narrower than the tyre bridged (0.085 →
  0.015-0.021 m). Rays by default; a car's step 9 → 32 µs (GodotPhysics3D), 11.5 → 87 µs (Jolt) with cylinders.

## Milestone 100 — faces with expressions (2026-11-13)

- `FellowFaceAnimator.set_expression()`, `clear_expressions()`, `expressions`, `speech_brows` (decision 0208):
  expressions faded in and out and layered — happy, sad, angry, surprised, afraid, disgusted built in after FACS's
  action units, and the game's own — on seventeen new channels (the brows, the mouth's corners, the cheeks, the eyes'
  squint and widening, the nose; ARKit's shapes by default); the brows raised on the voice's stressed syllables, the
  signal `emphasized` for the game's nods and gestures. Two lanes; a face's frame 0.37-0.43 µs.

## Milestone 99 — sound through openings (2026-11-13)

- `FellowAcousticPortal3D` and `FellowAcoustics3D.portals` (decision 0207): a source behind a wall is heard through
  the nearest open doorway or window between it and the listener when that path is clear and louder — from the
  opening's direction at the path's length (`AudioStreamPlayer3D`'s hook takes a position), its level and highs
  lowered by the bend there (`portal_diffraction_db`) and the portal's `transmission`; a door in the doorway closes it.
  Six lanes on both physics engines, under Movie Maker 14 dB louder and brighter than through the wall and from the
  doorway's side; the gizmo, handles and a ready-made doorway in the editor.

## Milestone 98 — hang reports (2026-11-13)

- `debug/fellow/crash_reports/hang_seconds` (decision 0206, 10 s with the crash reports on): a watchdog writes a
  `hang_*.json` report when the main thread makes no progress — its frames (on Linux and macOS its GDScript frames,
  taken by the main thread in a signal; on Windows from its suspended context, and a minidump) — without stopping the
  game, and how long the stall lasted when it goes on. Not with a debugger attached or while the machine sleeps.
- Milestone 97 on Windows (job f397): every crash's report and minidump as expected but a stack overflow's; fixed (a
  64 KiB stack guarantee for the filter, its frame kept small) and a worker thread's unwinding (jobs f398-f399: every
  crash and hang lane passes on Windows).

## Milestone 97 — crash reports (2026-11-13)

- `FellowCrashReporter` and `debug/fellow/crash_reports/*` (decision 0205, a new module `fellow_diagnostics`): a crash
  — in a release template too, where Godot's own handler is compiled out — writes a JSON report (the reason, the
  faulting thread's frames as module and offset, the last lines of the log, the game's breadcrumbs and values, the
  machine, GPU and scene, GDScript's backtrace) before the process ends, written without the heap; a minidump beside it
  on Windows; the next run finds it pending. `tools/fellow_crash/`: the check (six kinds of crash and a late one, on
  the editor build and the release template), a symbolizer. Off by default.
- `FellowAudioDirector`: a virtual voice's tests in the order of their cost (decision 0204's follow-up): 4 400 virtual
  voices 204-224 → 57-73 µs a frame.
- Milestones 77-96 on the laptop (job f396): every check passed on the RTX with both physics engines.

## Milestone 96 — voice limits by bus (2026-11-12)

- `FellowAudioDirector.bus_voice_limits` (decision 0204): a bus's own budget of voices, handled as the director's
  before it (the bus's least important, quietest giving way, or the new sound virtual or refused). One lane under
  Movie Maker, the earlier thirteen unchanged.

## Milestone 95 — a jump back to the wall behind (2026-11-12)

- `FellowTraversal3D.hang_jump()` with the wish away from the wall (decision 0203): a ledge on the wall behind is
  jumped to, turning round (`TRANSFER_JUMP_BACK`). One lane on both physics engines, the earlier fourteen unchanged.

## Milestone 94 — eyes that converge (2026-11-12)

- `FellowFaceAnimator.eye_spacing` (decision 0202): each eye turns in by half the angle a target subtends between
  them — the eyes converge on a near target (0.6 m: 15.8° each with the test face's 0.34 m). 0 by default (parallel).

## Milestone 93 — diagonal jumps (2026-11-12)

- `FellowTraversal3D.hang_jump()` with the wish along and up or down (decision 0201): the nearest edge past this one's
  end at another height is jumped to and caught (`TRANSFER_JUMP_DIAGONAL`). One lane on both physics engines (across
  a gap and up), the earlier thirteen unchanged.

## Milestone 92 — the highs blocked apart (2026-11-12)

- `FellowAcoustics3D` (decision 0200): a collider's `fellow_occlusion_highs` blocks a path's highs (the shelf and the
  cutoff) apart from its level — a curtain dulls a sound without silencing it. A curtain lane on both physics engines
  and in the mix; the earlier lanes unchanged.

## Milestone 91 — occlusion through several things (2026-11-12)

- `FellowAcoustics3D` (decision 0199): a path through glass goes on to what lies behind it — up to three colliders
  add their `fellow_occlusion` (at most a full block); a plain wall ends the path at once as before. Two panes 0.6, a
  pane and a wall 1.0, on both physics engines; the earlier lanes and the listened mix unchanged.

## Milestone 90 — occlusion by material (2026-11-12)

- `FellowAcoustics3D` (decision 0198): a collider's metadata `fellow_occlusion` (0 to 1) is how much it blocks a path —
  glass, curtains and thin walls muffle less than a wall. A glass lane on both physics engines and in the mix under
  Movie Maker; decision 0186's lanes unchanged.

## Milestone 89 — eyes that look (2026-11-12)

- `FellowFaceAnimator` (decision 0197): the eyes look at `look_target_path` through eight gaze channels on ARKit's
  `eyeLook*` shapes (clamped to their range, eased), with saccades at random intervals. A target in five directions
  read as expected, decision 0191's lanes unchanged; the regression scene `face` re-blessed (pupils, a gaze).

## Milestone 88 — vehicles on loose ground, marks that fade (2026-11-12)

- `FellowVehicleEffects3D` (decision 0196): on colliders in `loose_ground_group`, dust from the rolling wheels (more
  with the speed and the sliding; its colour the ground's metadata) and ruts as they roll, no tyre smoke there;
  `mark_lifetime` fades skid marks out. Two lanes on both physics engines, decision 0187's five unchanged.

## Milestone 87 — low-passes in mix snapshots (2026-11-12)

- `FellowMixSnapshot.bus_lowpass` (decision 0195): a snapshot muffles buses — the director's own low-pass at the end
  of each, its cutoff faded from 20.5 kHz in octaves with the snapshot's weight, turned off when no snapshot filters
  the bus. Measured on the master bus under Movie Maker (a 4 kHz tone −36.6 dB under a 500 Hz cutoff and back).

## Milestone 86 — down to a ledge below (2026-11-12)

- `FellowTraversal3D.hang_jump()` with the wish down (decision 0194): a ledge within `hang_jump_depth` (2.6 m) under
  the edge — both hands on it, room for the body — is dropped to and caught, the body going out to its face first (a
  ledge standing out of the wall passed); none found, the wish down lets go as before. One lane on both physics
  engines, the earlier twelve unchanged.

## Milestone 85 — virtual voices (2026-11-12)

- `FellowSoundEvent.virtual_voice` and `steal_oldest` (decision 0193): a sound with no voice for it, giving its voice
  up or out of its reach goes on unheard as a virtual voice and is resumed where it would be when within reach and a
  voice is free (a one-shot that ends meanwhile is let go); an event's oldest instance can give way to a new one. The
  director keeps its count of voices as they change (4 400 virtual voices 62 µs a frame). Four lanes under Movie
  Maker, decision 0190's eight unchanged.

## Milestone 84 — over an edge into a hang (2026-11-12)

- `FellowTraversal3D` (decision 0192): `try_drop()` and `drop_to_hang` (off by default) — walking slowly over the edge
  of the floor, the body goes out over it and down into a hang from it, facing back (both hands on the edge, room
  below); the wish that walked it there does nothing until it changes. Two lanes on both physics engines (into the
  hang, along it and down; running over without one), the earlier ten unchanged.

## Milestone 83 — faces that speak and blink (2026-11-12)

- `FellowFaceAnimator` (decision 0191): the mouth's blend shapes (ARKit's names by default) from the voice a player
  plays — analysed as it plays (five bands every 10 ms, shared by every face playing it) into the jaw open, the mouth
  wide, round or closed and the lower lip under the teeth, read 40 ms ahead of what is heard and eased — or from a
  timeline (`voice_stream` at `voice_time`); blinks at random intervals. Synthesised vowels read as expected at two
  pitches, the face following a played voice under Movie Maker, a regression scene (`face`); a face 0.24 µs a frame.

## Milestone 82 — sound events, voices and mix snapshots (2026-11-12)

- `FellowAudioDirector`, `FellowSoundEvent`, `FellowMixSnapshot` (decision 0190): sounds played as events — a
  variation picked (at random without repeats, at random, in turn), the level and pitch varied, instance limits,
  cooldowns, sounds beyond their distance not started — from a pool of players within a budget of voices, the least
  important and quietest at the listener giving its voice to a more audible new one (faded out); voices that follow
  nodes; mix snapshots fading buses' levels in and out, pushed by the game or while a voice plays on their trigger bus
  (ducking). Eight lanes under Movie Maker (the duck measured on the master bus), the release template the same; 64
  voices 12-16 µs a frame.

## Milestone 81 — round corners and across gaps (2026-11-12)

- `FellowTraversal3D` (decision 0189): a hanging body goes round the corner where its ledge ends (`wrap_corners`, on)
  — an outside corner onto the wall's side, swinging wide of it, or an inside one onto a wall meeting the ledge — when
  both hands fit on the new edge and the body has room; the wish held round the corner goes on along the new edge.
  `hang_jump()`: across a gap to the next ledge along the edge (`hang_jump_distance` 1.6 m) or up to a ledge over it
  (`hang_jump_height` 1.3 m), the hands letting go and catching the new edge. `is_transferring()`, the signal
  `hang_transferred`. Four lanes on both physics engines (round a block, round an inside corner, across a gap, up to a
  beam), decision 0183's six unchanged; a regression scene (`ledge_corners`).

## Milestone 80 — destruction that holds (2026-11-12)

- `FellowDestructible3D.structural` (decision 0188), with `break_radius` and `anchor_height`: a static object stands in
  its pieces after its first break; each blow knocks out the pieces near it (thrown out, passing through their
  neighbours while they leave), and each part that no longer reaches the ground through the pieces that touch (found
  from their shared surface points when the fracture is prepared) falls as one rigid body; its own debris does not
  strike it. `get_standing_pieces()`, `get_structure()`. Four lanes on both physics engines (a hole punched in a wall,
  a pillar falling whole, a wall cut across, the whole break unchanged), a regression scene (`structure`), "Add
  Destructible Wall".

## Milestone 79 — vehicles' marks, smoke and sounds (2026-11-12)

- `FellowVehicleEffects3D` (decision 0187), a child of a `FellowVehicle3D`: skid marks where a tyre slides past its
  grip (a ribbon a wheel in one mesh in the world, each segment written into its buffers in place, the oldest reused),
  tyre smoke (GPU particles at the sliding wheels), and its sound synthesised in a 3D player from its state — the
  engine's firing frequency and harmonics with the revolutions and throttle, the tyres' squeal, the road's rumble —
  silent beyond `sound_distance`. Five lanes on both physics engines (no marks cruising or with the anti-lock brakes;
  marks and smoke in a handbrake turn, a burnout and with locked wheels), the sound measured under Movie Maker (the
  tone at the firing frequency at idle and at 70 km/h, the squeal in a slide); "Add Car" includes it. The wheel's
  `get_slip_speed()`, `get_contact_normal()`.

## Milestone 78 — sound through the scene's geometry (2026-11-12)

- `FellowAcoustics3D` (decision 0186): every `AudioStreamPlayer3D` heard through the physics world — rays from the
  listener to each playing source and to points round it give the share of its paths blocked (walls, past an edge,
  not the bodies it is in), which lowers its direct sound and cuts its highs (eased); rays round the listener measure
  its room (enclosure, the walls' distance, the nearest) for a reverb (Sabine's decay, the nearest wall's predelay) on
  a bus it makes, every source sent to it. Through a small hook in `AudioStreamPlayer3D` (its defaults stock's). Eight
  lanes on both physics engines and the mix itself measured (a wall −27 dB on noise and its highs cut; a room's
  reverb tail); 256 sources 0.18-0.25 ms a frame; the monitor "FellowEngine/Acoustics time", "Add Acoustics".

## Milestone 77 — vehicles (2026-11-12)

- `FellowVehicle3D` and `FellowWheel3D` (decision 0185): cars and trucks on GodotPhysics3D and Jolt — a ray per wheel,
  springs, dampers, anti-roll bars and bump stops; tyres with a combined-slip curve times the ground's friction; the
  wheels' spin solved implicitly (stable at walking pace); a hold at a standstill (slopes, turntables, moving
  platforms) and moving or rigid ground; an engine with its torque curve, limiter, braking and inertia; an automatic
  gearbox (earlier shifts at part throttle, kickdown, reverse from the brake), open or locked differentials, traction
  control, anti-lock brakes, eased steering, drag and downforce. Fifteen lanes (0-100 km/h 6.3 s, 100-0 in 40 m,
  0.96 g, a jump, a turntable, a slab pushed back, slopes, ice, coasting), many cars (64 in 0.65-0.80 ms a frame), a
  regression scene (`vehicle`); the FellowEngine menu's "Add Car", the wheel's gizmo.

## Milestone 76 — cloth on bones (2026-11-12)

- `FellowCloth3D` (decision 0184): `skeleton_path` and `pin_bones` — the pinned particles follow a skeleton's bones
  (each bound to the nearest allowed bone when built or reset, kept in its space, interpolated over the substeps): a
  cape on a character's chest turns and bends with it; capsules on the bones (`BoneAttachment3D`s) in `colliders` keep
  the cloth out of the body. Checked on a cape on a twisting chest of a circling body (the pins within 0.02 mm, nothing
  in the body), a regression scene (`cape`).
- Destruction (decision 0182): fractures are low-priority tasks on the worker pool (high-priority ones delayed the
  engine's own work: 19-86 ms frames while 64-256 crates broke on the laptop; 8-15 ms as low-priority ones, job f395).

## Milestone 75 — hanging and ladders (2026-11-12)

- `FellowTraversal3D` (decision 0183): in the air, a ledge the body cannot climb (no room on its top) — or with
  `hang_first` any it could — is hung from when its edge is about `hang_reach` (2.05 m) over the feet (`hang`,
  `try_hang()`). Hanging, the body moves along the edge as the intent asks (`shimmy_speed`), the ledge found again a
  step along: round walls are followed, its end, a gap or something in the way stops it; pushing at the wall again,
  up or `climb_up()` climbs (a high mantle from the hang), pulling away, down or `release()` lets go. The pose: hands on
  the edge stepping along it, feet on the wall.
- `FellowLadder3D`: a ladder marker (`height`, `width`, `rung_spacing`, `rung_offset`, `exit_at_top`; the editor draws
  its rails, rungs and climbing side). A traversal with `ladders` takes one the body walks at, or walks off its top
  over it; climbs at `ladder_speed` as asked (`set_climb_input()`, or the intent), steps off at its foot, mantles off at
  its top. The pose: hands and feet on the rungs. Signals `hang_started`, `hang_finished`, `ladder_started`,
  `ladder_finished`; the FellowEngine menu's "Add Ladder".
- Checked on six lanes with GodotPhysics3D and Jolt (`bench/climb_check.gd`: a hang moved to a ledge's end and let go,
  a climb from a hang, a round tower's rim followed 120°, a gap stopped at, up and down a ladder; no frame of the capsule
  in the world), milestone 72's course unchanged, a regression scene, the editor.
- Destruction (decision 0182): a break's meshes and shapes are built within the frame's budget of pieces; the bench's
  `--many=N` waits until every crate has broken.

## Milestone 74 — destruction (2026-11-12)

- `FellowDestructible3D` (decision 0182): a child of a body (static, rigid or animatable) that breaks its mesh into
  rigid pieces — on `break_apart()`, when `damage()` takes `health` to zero, or on a blow of `break_impulse` N·s (a
  rigid body's change of velocity in a step less gravity's, times its mass; a rigid body striking a static one). The
  fracture runs on a worker thread: `piece_count` Voronoi sites inside the solid (`impact_focus` of them around the
  blow; a thin object cut across), each cell's share of the surface clipped out and its faces capped with the mesh's
  own cross-sections (holes and all), so every piece is closed and the volumes add up to the source's. Pieces: the
  mesh's materials outside, `interior_material` on the cuts (planar UVs), mass from volume and `density`, convex hulls
  (a piece far from convex: its parts'), the body's velocity plus a burst and the blow's impulse. `prefracture`
  (computed at ready, shared by the same mesh, seed and count: breaks at once); budgets of pieces spawned a frame (128)
  and of debris kept (256, the oldest shrinking away; `debris_lifetime`); the monitor "FellowEngine/Debris pieces"; the
  FellowEngine menu's "Add Destructible Crate".
- Checked on thirteen lanes with GodotPhysics3D and Jolt (`bench/destruction_check.gd`): a crate, a pillar knocked
  apart by a 20 kg ball (and one a 2 kg ball leaves standing), a crate shattering when dropped (and a 600 kg one under
  a 900 kg one that stays), a pane of glass, a wall with a window, a ring, a 4 000-triangle sphere in 32 pieces — every
  piece closed, the volumes exact; a regression scene; the editor.

## Milestone 73 — cloth (2026-11-12)

- `FellowCloth3D` (decision 0181): flags, banners, curtains, awnings and capes — a generated rectangle or a source
  mesh, pinned by an edge, corners or vertex colours — simulated on the CPU by position-based dynamics in fixed
  substeps (480 Hz, two stretch passes, bending, tethers to the pins), blown by the active `FellowWind3D` (drag along
  each triangle's normal, lift across it, turbulence), kept out of spheres, capsules, boxes, cylinders, planes and
  height maps (`colliders` followed as they move, the physics world's bodies under the cloth), with friction. Every
  cloth of a frame on the worker threads at once; drawn with motion vectors (a blend shape gives each instance vertex
  buffers swapped every frame). `lod_distance` (half the substeps), `simulation_distance` (carried, not simulated),
  `apply_impulse()`, `set_particle_pinned()`, the monitor "FellowEngine/Cloth time"; the FellowEngine menu's "Add
  Flag" and "Add Curtain".
- Checked on ten lanes (`bench/cloth_check.gd`: a curtain hangs 2.40 m below its rail, sheets rest on a sphere, a box
  and a height map with nothing inside them, a cape stays out of the capsule it is pinned on), a regression scene, the
  editor. On the laptop a 400-particle flag costs 0.4 ms of a thread; 64 flags in the wind 1.4-1.6 ms of the frame,
  256 5.6-6.0 ms (`--many=N`).

## Milestone 72 — mantling and vaulting (2026-11-11)

- `FellowTraversal3D` (decision 0180): a character's body finds ledges in its way with the physics server's queries —
  a wall in reach facing the way it goes, a top within `min_height`-`max_height` (0.5-2.3 m; 0.5 m more in the air),
  room for its capsule on the top, above the body and over the edge — and climbs them: a low mantle (to 1.3 m), a high
  one pulled up from a hang, or a vault over a thin obstacle. The body moves along a path built from that room (the
  capsule never enters the world); moving platforms carry the ledge; ledges are grabbed in the air; a ceiling bounds the
  search and a beam the body could walk under is left to `try_mantle()`. Clips per kind (`low_clip`, `high_clip`,
  `vault_clip`) set the mantle's time and, with `clip_root_bone`, their root motion warped onto the ledge is the path.
  `find_ledge()`, `set_intent()`, `get_pose_targets()`, signals for an `AnimationTree`, `get_global_stats()` and the
  monitor "FellowEngine/Traversal time", `check_interval`, `debug_draw`.
- `FellowTraversalPose3D`: the pose over the character's animation — the torso leaned in, the hips lowered until the
  arms reach the edge, the hands and feet placed by two-bone IK (bones found by name in Godot's humanoid, Mixamo,
  Unreal and Blender rigs) — or the traversal's clip played with its root's motion out.
- Checked on nineteen obstacles with GodotPhysics3D and Jolt (`bench/traversal_check.gd`), a regression scene, the
  editor (a gizmo, icons, "Add Mantling Character"). On the laptop: 200 characters mantling and vaulting all the way
  cost 0.32 ms of the CPU a frame with Jolt, 0.49 ms with GodotPhysics3D (`--crowd=N`).

## Milestone 71 — the terrain's virtual texture on the RTX (2026-11-11)

- Measured in Frontier Lab on the RTX 5070 Ti Laptop GPU (decision 0179, jobs f386-f389): with every terrain region
  drawn from its pages the GPU's frame is 5-10 % shorter at the still cameras (1080p) and 5 % in the 4K flight (92 →
  98 fps, 1 % low 62 → 67); the bakes cost the GPU 0.015 ms a frame. Where the frame is the CPU's (1080p, 230 fps) the
  pages first cost more than they saved (the flight's frames over 7 ms 2-10 → 45-75); now about even.
- The bakes reuse each terrain's uniform sets, overview views and a buffer updated in place (the render thread's time
  18 → 3.6 µs a page); a terrain keeps its page choice while its view barely changes, far ones revisit less often (the
  main thread's choice 0.32 → 0.14 ms a frame in the fast flight, 0.27 → 0.08 ms in play); regions enter with their
  pages set up, without a second material update.
- `rendering/fellow/terrain/virtual_texture_all`: every terrain drawn from its pages. Frontier Lab: `--frontier_vt=1`.
  Counters `terrain_vt_update_usec`, `terrain_vt_setup_usec`; GPU timestamps around the bakes;
  `get_virtual_texture_stats()` gains `updates`, `visits`, and the atlas's count is `atlas_wanted`.

## Milestone 70 — terrain virtual texturing (2026-11-11)

- `FellowTerrain3D.virtual_texture` (off; decision 0178): the terrain's material baked once into pages of a virtual
  texture — 128 × 128 texels, `virtual_texture_texels_per_meter` (64) at the finest mip — by a compute kernel with the
  layers' own arithmetic, into an atlas every terrain shares (`rendering/fellow/terrain/virtual_texture_atlas_size`,
  4080: 900 slots), found through a page table per terrain; the coarsest mip is the terrain's overview, with its own
  mips, read far away and until a page is baked. The pages a camera wants are chosen on the CPU each frame and the
  missing ones baked within `rendering/fellow/terrain/virtual_texture_pages_per_frame` (16), coarsest and nearest
  first; the least recently wanted give their slots up, and a nearly full atlas makes every terrain's pages coarser.
  Edits and layer changes bake the pages over them again; regions have their own pages; `debug_view` Virtual Texture.
  Lavapipe (no GPU run yet): five views of a 513 m terrain within 41.0-43.6 dB of the layers' pictures, a frame in
  software 19-36 % shorter (the fragments' work: a proxy, not a GPU's time); a flight of 301 frames with one frame
  missing pages.
- Fixed: the terrain layers' colours were converted from sRGB twice since milestone 67 (a `Color` in a `vec4` uniform
  is converted by the renderer): layers drew darker than their colour. They reach the shader as vectors now; the
  regression scene, the editor's terrain preset and the showcase's builder have their colours back as before
  milestone 67 (the same look), Slice Lab and Frontier Lab draw their linear colours as written (brighter than in
  milestones 67-69, as their proxies).

## Milestone 69 — the rare frames attributed, an hour of play (2026-11-11)

- Counted per frame (decision 0177): the RenderingServer's queue where it runs (`rs_queue_flush_usec`), the main
  loop's sync, the draw by phase (`draw_*_usec`), the RenderingDevice's pending frees and uploads, mesh surfaces and
  MultiMesh buffers; `FellowWorldStreamer3D.get_stats()`: its update by step. An hour of Frontier Lab with them: of
  fourteen frames over 15 ms, eight were terrain regions entering.
- Terrain regions enter cheaply: a region's neighbours found once per border refresh (not once per border texel), and
  a neighbour refreshes only the border facing it — an entry on the RTX p50 2.6 → 0.78 ms, p99 4.4 → 1.5 ms; the
  flight at 1080p p99 6.5 → 5.3 ms, 1 % low 135 → 175 fps. An hour of play: 254 fps, p99.9 10.2 → 6.5 ms, frames
  over 15 ms 0.24 → 0.15 a minute, none from a region (the rest the GPU, its driver, or a lost scheduling quantum).
- Fixed: terrain regions instanced on pool threads waited there for their normals' group task (a hang with every pool
  thread waiting); the rows are built inline on pool threads.

## Milestone 68 — what Frontier Lab found (2026-11-10)

- `FellowGasVolume3D.sleep_distance` (decision 0176, 0: never): beyond it from the camera a gas volume takes no steps —
  its smoke and fire kept and drawn — and its burning objects wait with it. Frontier Lab's campfire sleeps past 250 m:
  the gas simulation over the flight 0.93 → 0.18 ms of GPU; the flight at 1080p 5.06 → 3.9-4.3 ms (198 → 234-259 fps
  over seven flights, with the laptop's power state).
- `rendering/fellow/frame/lazy_shader_variants_fill` (on): the variants a shader-cache load leaves for later (decision
  0061) made one by one on a worker thread after it, outside the version's lock; the snow tracks' kernel made when the
  rain node is set up. Twenty minutes of play: no shader variant or kernel made in play (10 variants and a kernel
  before), the largest frame 92 → 21.5 ms, frames over 15 ms 9 → 5 (none in the first minute).
- Fixed: "Attempting to use an uninitialized RID" (MultiMesh), printed in some flights: MultiMesh culling's pool looked
  up members freed since (the result right, the error false); in three of seven flights before, none of nine after.
- `FELLOW_LOG_COMPILES=1` prints each shader variant made at its first use and each kernel compiled from GLSL, with
  its frame.

## Milestone 67 — Frontier Lab: an open world at AAA scale on the RTX (2026-11-10)

- Frontier Lab (`--scene=frontier`, decision 0175): a 4 km world generated once into `external/frontier_<size>/` —
  terrain at 1 m in 256 streamed regions with forests (impostors) and meadows, 1 024 streamed cells of towns
  (buildings, 145 142 windows of a modular kit as instances, 2 123 street lights, props), villages and the wild (17 354
  rocks), proxies for what is not loaded, the slice's fire, crowd, lake and weather in the first town. About 64 M
  triangles and 13 000 nodes; generated in 81 s on the laptop (291 MB).
- On the RTX: its 154 s flight at 198 fps at 1080p (GPU 3.70 ms), 162 at 1440p, 186 at 1440p with FSR 3.1 at 67 %, 94
  with the 3D frame at 3840 × 2160; 761-1 354 MB of video memory. Twenty minutes of play: 248 fps, p99 6.3 ms, 0.4
  frames over 15 ms a minute, nothing growing.
- Fixed: `FellowTerrainLayer.albedo_color` is sRGB in the shader and the proxies, as documented (layers drew brighter
  than their colour; the editor's preset, the showcase and the regression scene keep their look); baked proxies, their
  material and foliage impostors are referenced by their files in saved scenes (they were copied in: a level file
  5.7 MB → 32 KB); a bake's texture averages keyed by file (a region's bake 2.3 s → 14 ms on lavapipe).
- Found for milestone 68: the gas simulation's 0.93 ms of GPU at any distance, shaders and a kernel made in play, main
  thread and GPU spikes.

## Milestone 66 — proxies for unloaded cells, streamed meshes (2026-11-10)

- `FellowWorldStreamer3D.bake_proxies(directory, options)` (decision 0174): each cell's meshes, MultiMesh instances (up
  to 256 a node) and terrain regions (`FellowTerrain3D.make_proxy_arrays()`) merged, simplified to 5 % with
  meshoptimizer and coloured per vertex by their materials' mean albedo, saved and added as the cell's `FellowProxy` —
  shown while the cell is unloaded, hidden in the editor while the cell's scene is shown. Lavapipe, 12 × 12 cells of
  64 m streamed to 160 m: 7.8 % of the picture off the whole world's (the horizon empty) → 2.0 %, for 2 MB of meshes
  and 63 k triangles; 1.7 M triangles baked into 58 k in 4.7 s.
- Streamed meshes: with the bake's `stream_meshes`, a cell's meshes of 2000+ triangles become stand-ins (15 % of their
  triangles, their materials kept) in its scene, their full meshes saved apart and loaded on the ResourceLoader's
  threads within the streamer's `mesh_distance` (`max_mesh_loads` at once), freed beyond it. A flight across the world:
  mesh memory 42.2 → 24.6 MB on average, 51.4 → 28.2 MB at most. On the RTX (job f373): 62.0 → 44.4 MB, frames 1.8 →
  1.6 ms at the 99th percentile, a swap 18 µs on average; the picture 7.6 → 1.9 % off with proxies.
- Project > Tools > Bake Streaming Proxies; the editor check bakes the split level's proxies and a game shows them.
- Milestones 64-65 measured on the RTX (job f372): a terrain region enters in 1.07 ms of the main thread (2.67 at most),
  a flight across a 4 km map at 1.91 ms a frame at the 99th percentile.

## Milestone 65 — terrain regions streamed with the world's cells (2026-11-10)

- `FellowTerrain3D.region_group` (decision 0173): terrains of one group are tiles of one height field, joined without a
  seam — the same levels of detail along an edge, the border vertices from the exact heights, the border normals from
  the neighbours' heights, the layers' textures and macro variation in the group's space, the foliage on the group's
  grid; the brushes reach the regions under them and make the shared edges equal, and the editor's undo restores every
  region a stroke changed. Lavapipe: along 474 shared edges of a 4 km map both sides' heights within 7.6 µm, no crack.
- `split_into_regions(region_quads, directory, streamer)`: a terrain cut into regions, each a streaming cell;
  `FellowWorldStreamer3D.split_into_cells()`'s option `split_terrains` (the editor's Split into Streaming Cells). A 4 km
  map at 1 m keeps 17.6 MB of terrain textures around the camera instead of 213 MB.
- A streaming cell's terrains build their data (heights, mips, normals, splat maps, textures) on the worker thread that
  instances the cell: a region enters the world in 2.4 ms of the main thread (6.2 at most) instead of 46-60. On the
  RTX (job f372): 1.07 ms on average, 2.67 at most; a flight across the 4 km map at 1.91 ms a frame at the 99th
  percentile.

## Milestone 64 — the terrain's holes, foliage fading out, tree impostors in files (2026-11-10)

- Holes in `FellowTerrain3D` (decision 0172): `hole_map` (an image of the heightmap's size, a texel above half marks a
  vertex). A triangle touching a marked vertex is not drawn — the patches over holes are drawn with a second material
  that discards it, the rest of the terrain keeps its material and early depth test — does not collide (NaN heights in
  the height map shapes; Godot Physics and Jolt) and has no foliage; `get_height()` is NaN there, `is_hole()`.
  `paint_holes()` and `blit_hole_region()` update only their region; the editor's terrain toolbar has a Holes tool
  (Shift fills, undo). Lavapipe: a ball over a hole falls through, one beside it rests; no crack.
- `FellowTerrainFoliage.fade_distance`: plants shrink into the ground over their range's last metres instead of popping
  out — each instance scaled by the GPU's MultiMesh culling (`fellow_instance_set_instance_range_fade()`), meshes and
  materials unchanged. 0 (the default): as before.
- Tree impostors baked into files: `FellowTerrainFoliage.impostor` and `impostor_distance` — the meshes to the distance,
  the impostors from it, per instance on the GPU, the shadows per directional cascade;
  `FellowTerrain3D.bake_foliage_impostors()` (and the toolbar's Bake Impostors) renders decision 0122's octahedral
  impostors and saves them as `.res` with lossless atlases. Lavapipe: 323 trees to 400 m, 78.9 → 49.2 ms a frame (the
  RTX: 0.60 → 0.57 ms of GPU time, little to save with 323 trees).
- The regression suite's `terrain_holes` scene; `bench/terrain_holes_check.gd`.

## Milestone 63 — recorded pipelines, the burning material baked (2026-11-10)

- Recorded pipelines (decision 0171, `rendering/fellow/pipelines/record`, `replay`, `path`): a run with `record` on
  writes every pipeline the Forward+ scene shaders compile to `res://fellow_pipelines.json` — each under its material
  shader's code hash, with its key and its vertex and framebuffer formats described (their IDs depend on the run) —
  merged with what the file holds, written three seconds after something new and at the end (a game stopped from the
  editor is killed); `user://` when `res://` is read-only, nothing in the editor itself. With the file (`replay` is on
  by default) a shader's recorded pipelines are compiled in the background when its code is set at load, and again
  after the default specialization clears them. The file is tied to the scene shader's source and the project's
  defines, not to the engine's commit. The states check: 28 pipelines after the warm-up → 0, the 21 pictures the same
  bit for bit; Slice Lab's 8-minute soak on lavapipe: 18 pipelines compiled in play → 0, ubershader draws 268 → 7;
  on the RTX (20 minutes): load 1251 → 947 ms, the warm-up's 82 pipelines → 0, 67 → 33 compiled after it, the first
  frame's ubershader draws 22 → 0. Without the file nothing changes.
- The burning material baked into exports: Godot's shader baker now asks each node of an exported scene for the
  shaders it will make from its setup (`FellowBakeShaders::register_object_provider()`); `FellowBurnable3D` gives its
  burning materials' codes. A baked export with a burnable compiles no shader at its first start (1 before), also for a
  burnable a script adds with the same mesh's materials.
- `RenderingServer.fellow_get_stats()`: `pipelines_recorded`, `pipelines_replayed`.

## Milestone 62 — milestone 61's open topics, without a GPU (2026-11-09)

- The pipelines the slice still compiled after its warm-up, named (decision 0167): Slice Lab's soak on the RTX's
  timeline on lavapipe with `FELLOW_SPECIALIZATION_LOG=1` — of milestone 61's 20 draws that asked for a pipeline not
  compiled yet, 15 were a lightning's flash at night (the only directional light, without an angular size: Godot's
  soft-shadow bit fell), 2 a burnable's ash heap at its first ash, 3 autotune's evaluations. `frame/stable_scene_bits`
  keeps the soft-shadow bit with directional lights without a size (their soft path is the hard one: the same image;
  `pipeline_states_check.gd --flash=1`: the flash at night 3 → 0 pipelines, 27 pictures identical), and the warmer's
  shelf copies hidden meshes their nodes mark with the metadata `_fellow_shelf` (FellowBurnable3D's ash heap,
  FellowLightning3D's bolt — a degenerate triangle in its format until the first strike — and glow). After the warm-up
  37 → 20 pipelines (autotune's evaluations, prepared ahead), 2 with autotune off; draws that asked 20 → 3.
- The rain's particle process materials baked into exports (decision 0169): `FellowRain3D`'s baking provider gives
  the particles shaders of its four process materials (made by one function for the node and the provider); a baked
  rain export compiles no shader at its first start (3 before).
- A playable showcase, `showcase/` (README.md): a 512 m valley built by code — `FellowTerrain3D` with six painted
  layers and its foliage (grass, flowers, bushes, broadleaf trees, pines, rocks), a lake (`FellowWater3D`), a village
  of six houses round a campfire (`FellowGasVolume3D`, a log burning with `FellowBurnable3D`), the weather from sun to
  blizzard (`FellowWeather3D`, keys 1-7), a 12-minute day with the atmosphere's sky, clouds and stars, lamps and lit
  windows at night, `FellowPipelineWarmer3D` at the start — and a third-person character: NVIDIA's SOMA mannequin moved
  by `FellowMotionCharacter3D` (MotionBricks on the GPU, no clips) when its weights and mannequin are in
  `showcase/external` (not part of the repository), else a humanoid made in code with blended clips.
- `FellowMotionCharacter3D.set_ground_height()` / `get_ground_height()`: the network's motion is on a plane; a game
  sets the ground's height under the character every frame to walk it over uneven ground (the showcase's terrain).
- `FellowGasVolume3D.edge_fade` (metres, 0 by default: the same pictures): the smoke drawn faded out near the box's
  faces (all but a closed floor) — where it leaves through an open face or piles against a wall the box no longer
  shows as a hard edge. Only the drawing and the smoke's shadows; the simulation is unchanged.
- The bench's and the showcase's atmosphere sky shaders draw the sun's disk only outside the radiance pass
  (`AT_CUBEMAP_PASS`): in the radiance map the moving disk was caught or missed by its roughest layer's filtering, and
  with the day's clock running the ambient light jumped by about half every second (decision 0108).
- `FellowGasVolume3D.fire_light_smoothing` (seconds, 0 by default: as before): the fire light eased towards the
  simulated emission, its range four times slower, instead of following every step's sum of the turbulent flames.
- `FellowGasVolume3D.prewarm_steps` no longer overflows the GPU's queue of steps when several physics ticks come
  before a frame (a slow first frame, Movie Maker below the physics rate): a tick prewarms what the queue still holds.
- The showcase after a first play (report 62, section 6): the campfire's smoke rises 6.5 m through open sides and
  top, thinning out and faded at the box's faces, burning from the start; the cameras keep 0.9 m over the terrain (looking
  up had swung them into the grass: one-frame dark flashes); F3 turns the effects off one at a time; MotionBricks'
  character plays the network's motion 1.3 times faster while it moves (walking about 2 m/s, running 4.3 m/s), jumps
  (Space) and rolls (C) — both drawn over the network's motion, which has neither — and the README tells where its
  files come from.

## Milestone 61 — what the CPU could still do without a GPU, then the RTX's measurements (2026-11-09)

- Fewer pipelines compiled after the warm-up (decision 0167). `frame/stable_scene_bits` also keeps Godot's directional
  soft-shadow bit and the sun's traced and contact shadow masks' bits in frames without a directional light (the sun
  set: the directional loops run no iteration), and light tile culling's kept bit only while tile culling is on
  (autotune's choice off: the frames with and without omni lights share pipelines). `FellowPipelineWarmer3D.shelf`
  (on): after its six directions the warmer draws a copy of each distinct mesh and material set of the world's
  visible MeshInstance3D, MultiMeshInstance3D and terrain foliage from a view 4 km above the camera, 36 a page, the
  copies hidden from every other camera by a 40 m visibility range and following their sources' meshes and materials
  while shown. Slice Lab's 4-minute soak on lavapipe (weather every 10 s, fire every 15 s, an 80 s day): the draws
  that waited for a pipeline after the warm-up 9 → 1, pipelines compiled after it 23 → 9 (8 of them autotune's,
  prepared ahead), the same image (decision 0161's 21 states with soft and contact shadows: 21 of 21 identical). On
  the RTX laptop the slice's 20-minute soak compiles 88 pipelines after its warm-up instead of 151 (f364).
- The terrain's edits upload only the texels they changed (decision 0168): `RenderingDevice::
  fellow_texture_update_region()` and `RenderingServer::fellow_texture_2d_update_region()` write one mip's rectangle;
  `FellowTerrain3D` uploads the edited region of its heights, normals and splat maps and the mips over it
  (`streaming/terrain_region_uploads`, on). A 2049² map's update after a stroke 8.78 → 0.36 ms (heights and normals),
  4.62 → 0.03 ms (a splat map) on lavapipe; every texture bit-exact with a rebuilt terrain's. On the RTX laptop a
  4097² map's frame while sculpting 63.3 → 0.9 ms, while painting 29.2 → 1.0 ms.
- Compiling less at load (decision 0169): FellowEngine nodes' compute kernels (water, rain, snow tracks, shallow
  water) kept as SPIR-V in `user://fellow_kernel_cache` after their first compilation (`frame/kernel_spirv_cache`):
  glslang runs once per machine and build, not once per session (28 → 0.5 ms on the cloud's CPU, on the thread adding
  the first such node); the same pictures. And Godot's shader baker now finds FellowEngine's effects, which are made
  when first used, and the materials its nodes make from code (water, rain, snow, lightning, shallow water, ash,
  terrain): an export starts by making them (`RendererSceneRenderRD::fellow_create_versions_for_baking()`,
  `fellow_bake_shaders.h`), so baked exports of the fire and water scenes compile no shader at their first start
  instead of 3 and 1 (70-72 without the baker). The rainbow, the one effect first used in the middle of a game, is
  made as soon as a rain node that may show one is active, its shader compiled on the worker threads
  (`ShaderRD::fellow_version_compile_start()`): compiled at the first bow, it was the RTX soak's one long frame (89.6
  ms at the first rain of a new build, whose shaders miss Godot's shader cache).
- ThreadSanitizer over milestone 60's threading (decision 0170; a debug template with `use_tsan`, lavapipe): the crowd in
  process groups with the separate render thread, water, rain and fire with it, Jolt's and GodotPhysics' piles, the
  slice. Three data races, all in stock Godot code, fixed — the RenderingServer's change counter (now atomic),
  ProjectSettings' flag setters (now under the settings' lock), Jolt's job timings (reset under their lock); none in
  FellowEngine's own threading.
- `fluid/gas_mg_fine_sweeps` (2, as before): the campfire's multigrid with one sweep at its finest level keeps the
  flame within 0.2 % of the reference after 180 steps (lavapipe), its residual 20 times decision 0117's; on the RTX
  the pressure solve 0.654 → 0.572 ms, under 2 % of the GPU's frame — the default stays 2. FellowEngine's stats report
  the driver's pipeline cache (`pipeline_cache_bytes`), the soak its size a second: on the RTX it stays flat (370.7 →
  371.2 MB in 20 minutes) while the process grows by about 2.7 MB a pipeline compiled, level without — the soaks'
  memory growth is the pipelines compiled, not a leak (decision 0166).
- The image regression suite: a skinned crowd, the separate render thread's group (lights, water, rain, fire, the
  crowd) and the crowd in process groups, each the same picture as the default's; 24 pictures exact.
- On the RTX laptop the slice's frame with milestone 61's template is milestone 60's (f365, interleaved: 5.05 against
  4.99 ms, inside the runs' noise).

## Milestone 60 — the main thread's CPU, and the hitches it waited through (2026-11-07)

- `rendering/fellow/animation/shared_no_override_pose`, `animation/lazy_simulator_poses` (on, exact), decision 0163:
  a skeleton without overrides copies each bone's global pose into the deprecated one without overrides instead of
  multiplying again; the compatibility PhysicalBoneSimulator3D of a skeleton without physical bones copies the bones'
  poses only when one is bound or read. Crowd Lab headless (128 characters, release template): the main thread's
  instructions −10.4 % (AnimationTrees blending −6.4 %), its CPU time a frame −7.3 % (−4.4 %), the same bone poses bit
  for bit. Rejected: the keys' part of each rotation track's slerp kept per thread — fewer instructions, but more CPU
  time (its table's cache misses cost more than the `acosf()` it saved).
- The main loop's frame step split in FellowEngine's stats (`main_frames`, `main_process_usec`, `main_draw_usec`):
  `Performance.TIME_PROCESS`, which the bench reported as the main thread's process time, is the largest of each
  second's steps with the RenderingServer's sync and draw — the frame's rendering and its waits for the GPU with the
  default thread model. `run_benchmarks.py` reports `scene_process_ms` and `main_draw_ms`.
- Crowds on worker threads: Crowd Lab `--crowd_groups=N` (Slice Lab `--slice_crowd_groups`) puts the characters in N
  sub-thread process groups (Godot's `Node.process_thread_group`), each posing its characters and updating their
  skeletons on a worker thread. The same bone poses bit for bit as on the main thread (AnimationPlayers and blending
  AnimationTrees, every FellowEngine animation shortcut on; `animation_check.gd --groups=N`), the same pictures on
  lavapipe, no error in a debug build.
- With the separate render thread (decision 0165): `FellowWater3D`, `FellowRain3D` and `FellowShallowWater3D` free their
  RenderingDevice resources on the render thread (before: 80 errors and leaked textures, uniform sets and shaders at
  the slice's exit, and the same for any of them freed during play). And a deadlock in Godot's shader compilation
  fixed: a thread waiting for a version's compile group while holding the version's mutex, with every worker blocked on
  that mutex or busy (the cloud's two-thread pool, one of them the render thread: two runs of four hung); the waiter now
  compiles the group's variants no task has started itself. The same shaders; the image regression suite exact with
  its shader cache warm and cold.
- The pipeline cache's size queries and saves off the RenderingDevice's lock (decision 0166): a save copies and
  checksums the whole Vulkan pipeline cache (hundreds of MB in FellowBench) and held every thread's device calls while
  pipelines compiled in the background. The slice's 20-minute soak on the RTX: the largest frame 397 → 20 ms, hitches
  16 → 4, none over 30 ms, with more pipelines compiled than before.
- Measured on the RTX laptop: decision 0163's settings −8.5 % of Crowd Lab's scene process (256 characters), −9 % in
  the slice; Crowd Lab in 8 process groups 3.07 → 1.04 ms of scene process, the frame −33 % (blending −53 %); the
  separate render thread −32 % in Crowd Lab, nothing in the GPU-bound slice; 10 minutes of the slice with both, no
  error, the largest frame 22 ms. The slice's scene process is 0.66 ms a frame (its "5.3 ms" was the draw's).

## Milestone 59 — pipelines compiled ahead (2026-11-06)

- `rendering/fellow/frame/stable_scene_bits` (on, exact), decision 0161: the colour passes' specialization bits that
  follow what a frame holds (absent decals, probes and lights, the positional lights' loop variants and tile culling,
  the weather's wetness, the clouds' shadow) keep the feature's code once the feature exists or has been in a frame.
  lavapipe: a scene's 21 changes (rain, lights, decal, probe, night) compile 5 specialized pipelines instead of 28,
  every state's picture bit-exact; the image regression suite exact. `FELLOW_SPECIALIZATION_LOG` lists the pipelines
  a draw asked for before they were compiled.
- `FellowPipelineWarmer3D`, decision 0162: while a scene loads, its world drawn from the camera's place in six
  directions into a small viewport set up as the game's, until nothing more compiles. lavapipe: a camera turning to
  24 unseen objects compiles 0 pipelines instead of 7 (MSAA: 0 instead of 13, 6 of them compiled while the frame
  waited). The FellowEngine menu's "Add Pipeline Warm-up"; Slice Lab `--slice_warmup=node`.
- `bench/pipeline_states_check.gd`, `bench/pipeline_warmup_check.gd`. The RTX's measurements (the general pipelines'
  cost, the slice's soak) wait for the GPU.

## Milestone 58 — sculpting and painting the terrain (2026-11-06)

- `FellowTerrain3D.sculpt()` (raise, lower, smooth, flatten) and `paint()` (a layer's weight, the weights still adding
  up to 1; the splat maps made when there are none), decision 0160: only the region under the brush is updated — the
  queries at once, the textures and collision shapes once at the frame's end, the foliage over it scattered again —
  and the result is the terrain a rebuild from the edited images makes, every texture and mip bit for bit (lavapipe,
  read back). `blit_heightmap_region()`, `blit_splat_region()` write rectangles back (undo, stamps). A dab costs 0.02-0.08 ms of the main thread on the cloud CPU whatever the
  map's size (a rebuild, what an edit cost before: 28-455 ms for 1-4 km); the RTX's measurement is still to run.
- In the editor: a selected terrain's toolbar in the 3D view (Raise, Lower, Smooth, Flatten, Paint, the layer, the
  brush's size and strength), the brush drawn on the ground, one undoable action a stroke; the FellowEngine menu's
  "Add Terrain (256 x 256 m, to sculpt)".
- Fixes found with it: a data rebuild of a drawn terrain freed the patches' mesh under them (errors, nothing drawn);
  the foliage cells' tasks now read their own copies of the heights and weights, so edits never race them and a
  rebuild no longer waits for them (a first paint stroke over grown foliage: 3.6 s → 9 ms on lavapipe).
- `bench/terrain_edit_check.gd`; the editor check's terrain brush and setup.

## Milestone 57 — terrain and foliage (2026-11-06)

- `FellowTerrain3D` (decision 0158, module `fellow_world`): a height field (an `Image` of metres) drawn with
  continuous levels of detail — patches whose vertices morph onto the next coarser grid, reading a coarser mip as they
  do: no cracks, no popping — as one MultiMesh the GPU culls patch by patch, written into a second hidden one when the
  selection changes (TAA and FSR see a static ground). Up to 9 `FellowTerrainLayer` materials blended by two splat
  maps and their heights, triplanar per layer; collision (height map shapes, the finest level's triangles); height,
  normal and weight queries; a level-of-detail debug view; the editor's camera in the editor. Slice Lab's 1 km valley at
  1 m (16 times its 4 m chunks' vertices near the camera) on the RTX at 1080p: GPU 3.36 → 3.59 ms (+0.23), the render
  thread 0.16 ms shorter, the terrain's own main-thread time 17 µs a frame; no crack in any view of a 1 km or a 4 km
  map, physics rays within 0.08 mm of `get_height()`.
- `FellowTerrainFoliage` (decision 0159): plants and rocks scattered by the terrain over a layer, its slopes and
  heights, in cells around the camera made on worker threads, each its own MultiMesh culled per instance by distance:
  Slice Lab's trees and grass scattered by the terrain cost the same GPU time as placed by its script, the render thread
  0.12 ms less.
- Exact fixes found with the terrain: `FellowGasVolume3D` no longer copies the data of height map and concave shapes in
  its box every step; the directional shadow cache ignores changes of instances that cast no shadows.
- Slice Lab `--slice_terrain=node`, `--slice_foliage=node`; `bench/terrain_check.gd`; the image regression suite's
  `terrain` scene.
- After milestone 55 (decision 0156): the first snow's pipelines and particles shader and a relit burnable's mesh
  readbacks moved to the nodes' setup — on the RTX the first snow's worst frame 51 → 10.1 ms, a relighting's 17-22 →
  6-9 ms, 2 hitches in 5 minutes (both the GPU's fence).

## Milestone 56 — motion matching on uneven ground; mirrored and tagged clips (2026-11-06)

- `FellowMotionMatcher3D.ground_adaptation` (decision 0157, off by default): rays under the root and each foot's heel
  and toe; the root follows the ground, the feet are placed on it by the legs' IK, the hips lowered for the lower foot,
  a foot that is down turns to the slope. Against the root alone following the ground, a walking character's stance
  feet: 8° slope 28 -> 3 mm off (in the ground in 49 % -> 0 % of the frames), stairs 56 -> 13 mm, uneven ground
  27 -> 10 mm.
- `FellowMotionDatabase.build()` options `mirror` (each clip mirrored, left and right swapped: Matching Lab's foot
  sliding -18 %, trajectory error -6 %, a search twice as long) and `tags`; the matcher's `tags_required`,
  `tags_excluded`.
- Checks: `bench/ground_check.gd`, `bench/matching_tags_check.gd`.

## Milestone 55 — a vertical slice played for an hour (2026-11-06)

- Slice Lab (`--scene=slice`, decision 0156): a 1 km valley with a town of 711 buildings under HLOD and its street
  lights, a campfire with a burning log, a crowd, a lake, 9 000 trees and grass in the wind, weather turning through
  rain, storm and snow, a day turning to night. The bench's `--mode=soak` plays a scene in real time for minutes or
  hours: per second the frame times, the GPU's and render thread's time, memory and counts, pipelines compiled; the
  hitches with what compiled in them; growth per hour. `benchmarks/tools/soak/run_soak.py` samples the process's and
  the GPU's memory from outside, `soak_report.py` writes the CSV, a chart and the summary.
- The first hour on the RTX at 1080p: 251 fps, Godot's video memory 394 -> 395 MB, objects +2 — and 61 hitches, an
  error every four minutes and a 4.8 s freeze at the first start, all from the burning log. Fixed in
  `FellowBurnable3D`: lit again, it freed invalid texture IDs (new texture objects now) and compiled its shaders anew
  (from `FellowSharedShaders` now); its ash heap made its material at the first ash (now when it is configured,
  hidden). The hour again: 252 fps, 25 hitches (2 compiling pipelines, 31 before), no error, no frame over 21 ms in
  the first 25 s.

## Milestone 54 — an image regression suite (2026-11-06)

- `tools/fellow_regression/regression.py` (decision 0155): FellowEngine's features in twelve scenes (lights, shadows,
  materials, water, rain, snow, lightning, fire, HLOD and MultiMesh geometry, sky and clouds, ray tracing) rendered on
  lavapipe and checked against goldens, the release template against the editor build, and FellowEngine off against
  on; every picture bit-exact between runs and between the two builds. `--goldens` keeps another GPU's own.
- Found and fixed: a FellowGasVolume3D's gizmo and handles showed its box centred on the node (its floor is there);
  the FellowEngine menu's Fire, Smoke and Burning Box put their emitters below the box, emitting nothing. An emitter
  that does not reach into its volume's box now has a configuration warning. The clouds traced a quarter of the
  pixels per frame showed a checker of noise (each pixel's history lost): fixed, 45.3 -> 51.5 dB against the full
  trace (a pan 44.4 -> 47.5 dB).
- fellow_agent seeds the global random sequence (`--seed`): two captures of a scene are the same picture.

## Milestone 53 — the editor: scene opening, ready-made setups, grouped inspectors (2026-11-05)

- FellowEngine's nodes make the shaders, compute kernels, meshes and textures they all share once per session
  (`FellowSharedShaders`, decision 0154): a scene with water opened again in the editor 492 -> 4.9 ms, a second water
  body 270 -> 0.1 ms; rain, lightning, shallow water likewise. Exact.
- A FellowEngine menu on the 3D editor's toolbar: Weather, Fire, Smoke, Burning Box, Ocean, Lake, Flowing Pool, added
  wired up (no configuration warning), undoable.
- Inspector groups for shallow water, lightning, the world streamer, the motion matcher and the motion character.
- Measured: FellowEngine adds nothing to the editor's start (15.1 s on, 15.3 s off, lavapipe).

## Milestone 52 — the editor: idle, warnings, handles, tooltips (2026-11-05)

- An untouched editor draws nothing for FellowEngine's nodes unless they move (decision 0153): values written to the
  RenderingServer only when they change (lightning no longer redraws between strikes, rain no longer rewrites its
  drops' positions), passes not dispatched again with the same inputs, simulations asking for a frame per step
  instead of piling up work the editor never drew. The 3D toolbar's **Animate** toggle (editor setting
  `editors/3d/fellow/animate_nodes`) stills water, rain, lightning, wind, gas and shallow water in the editor.
- Configuration warnings for FellowEngine's nodes; `FellowEditorTools.get_configuration_warnings()`; fellow_agent's
  `check` reports every node's warnings.
- Handles (undoable) for emitters, water extent, shallow-water domain, streaming cell bounds, snow trackers and
  lightning; gizmos redraw when their properties change.
- Tooltips for all 296 `rendering/fellow/*` project settings (`doc/tools/fellow_settings_docs.py`).
- Fixed: the rain's shelter heightfield bound in the pass rendering it (debug builds skipped those draws: no shelter in
  the editor); shallow water's timestamps overflowing between frames; Update Continuously set in Editor Settings
  applying only after a restart (stock); a still capture hanging in a project with low processor mode.

## Milestone 51 — tools for AI agents (2026-11-05)

- `tools/fellow_agent/fellow_agent.py` (decision 0152): `capture` (a scene to PNGs from its camera or framed views,
  lit where it has no light, with image and rendering statistics and the share of the picture the scene covers),
  `describe` (the node tree as data), `check` (every scene and script loaded, instantiated and run), `run` (frame time
  percentiles), `compare` (two PNGs), `import`, `api` (the class reference), `init` (an `AGENTS.md` for a game
  project). JSON out, exit codes 0/1/2, errors with file, line and the script's backtrace (a `Logger`).
- `AGENTS.md` (and `CLAUDE.md`) at the root: where things are, how to build and check, the fork's rules and scope.
- A self-test with planted faults: 26 of 26 checks on the cloud's CPU, 22 of 22 on the RTX.
- Fixed: debug builds — the editor's viewport, debug exports — drew no omni lights, spot lights, decals or reflection
  probes since milestone 10 (the element-parallel cluster pass bound with the stock variant's uniform set; release
  builds unaffected).
- A Linux editor build in the cloud.

## Milestone 50 — tools (2026-11-05)

- An editor module (`fellow_editor`, editor builds only; decision 0151): gizmos for FellowEngine's nodes — a gas
  volume's box with resize handles, emitters' shapes, water extents, shallow-water domains, streaming cells' bounds,
  the wind's arrow, lightning's distance band, snow trackers — and their icons as billboards; `.bvh` motion capture
  imported as `Animation` resources (scale, the T-pose frame; a CMU preset); Project > Tools > **Split into Streaming
  Cells** for the selected `FellowWorldStreamer3D` (`split_into_cells()`: the level's nodes grouped on a grid, saved as
  cell scenes, replaced by `FellowStreamingCell3D`s).
- `FellowWorldStreamer3D.editor_preview` (on): the cells show their content in the editor, not saved with the level.
- Icons for the 17 FellowEngine classes; Performance monitors for texture streaming, world streaming and motion
  matching (the debugger's Monitors tab); the class reference complete (184 entries of the nodes were missing or
  empty; three classes outside the module's documented list).
- Checks: an editor check (`benchmarks/tools/editor_check/`: an editor plugin exercises all of it, then the split
  level is streamed back in a game; on the RTX with the editor's window and headless: every check passes), and the
  web template in headless Chromium (`benchmarks/tools/platforms/web/`).
- Android's (NDK r29, arm64) and the web's (Emscripten 4.0.10, threads) templates built; the web one runs with its
  cells streamed on worker threads and desktop OpenGL's image.
- Fixed: `FellowWeather3D.weather` missing in the editor (a two-argument setter, refused by debug builds); the pipeline
  cache's limit read before its setting existed (64 MiB, not 1024: caches over it discarded at start since milestone
  9); the water invisible with the Compatibility renderer (OpenGL's depth read as Vulkan's, an unbound wave array
  lifting it), and the shallow water's refraction there; a streaming cell's double free at exit; the web image's
  missing `libatomic`; the platform builds' copies of the host's generated sources.

## Milestone 49 — platforms without their hardware (2026-11-05)

- `FELLOW_VULKAN_PROFILE` (a diagnostic, decision 0150): the Vulkan driver presents its device as another — Android's
  2022 and 2025 baselines, Intel UHD 620 and Arc A770, GTX 1060, RTX 4070, RX 580, RX 7800 XT, Apple M1 through
  MoltenVK, or with ray tracing, half floats or subgroup operations removed — from the Khronos Vulkan-Profiles data;
  every shader checked against it and what the device could not run reported with the pipeline.
- Checks (`benchmarks/tools/platforms/`): every lab with Godot's three renderers (lavapipe, llvmpipe; `renderer_matrix`
  in bash and Python), eight labs on the nine devices, the Windows template built with MinGW and run under Wine, the
  Linux arm64 template cross-built and run under qemu, a clang build. No crash; Linux's images everywhere.
- Fixed: a crash on GPUs without buffer device addresses (index buffers' uninitialized creation flags); the Mobile
  renderer losing positional lights (Lights Lab 9.3 → 36.6, stock's); stock's DirectInput hook calling
  `VirtualProtect()` with a null pointer (a crash under Wine); fragment-to-light varyings counted as interpolants (stock)
  and the water's two in one; gas volumes dense where the sparse kernels' 11 storage images do not fit, the trace pass
  on textures and one sampler (27 samplers before); the glow's 16 × 16 tiles only on devices with 256 invocations a
  workgroup; MultiMesh culling's buffer leaked at exit; MinGW's and clang's build errors and warnings; warnings instead
  of errors from FellowEngine's nodes with the Compatibility renderer.
- On Android's 2025 baseline and every desktop profile FellowEngine needs nothing the device lacks; ray tracing falls
  back to the same image without it.
- On the RTX: the Mobile and Compatibility renderers give stock's images in every lab; milestones 45-49 cost nothing
  in frame time (the 9 standard scenes against milestone 44). Milestones 45-48 measured there: FSR 3.1 at FSR 2.2's
  cost and **on by default** (`upscaling/fsr3`) after a crash at its first frame was fixed (an ODR violation between the
  two FidelityFX SDKs' `FfxResourceDescription`); texture streaming's per-view memory as on lavapipe (video memory
  377-457 instead of 667 MiB, the first frame 838 → 103 ms); motion matching 0.12-0.89 ms a step for 16-256 characters
  on the laptop's CPU.

## Milestone 48 — motion matching (2026-11-04)

- `FellowMotionDatabase` and `FellowMotionMatcher3D` (new module `fellow_animation`, decision 0149): clips sampled into
  a database of poses, foot contacts and 27 features a frame (feet, hips, the trajectory 1 s ahead), searched every
  0.1 s with bounding boxes; inertialized transitions, the root's motion pulled towards a spring simulation, foot
  locking with two-bone IK, LOD by camera distance, `advance_group()` on the worker threads; BVH import; the database
  saved as a 16-bit resource.
- Matching Lab on 27 minutes of the CMU motion capture database: 16 characters follow their paths within 3.9 cm, feet
  sliding 0.11 m/s in contact (0.32 without locking and IK), popping's p99 36 mm (174 with hard cuts), 15 µs a
  character a frame; 256 characters 4.5 ms, 3.0 ms with LOD.
- FellowBench: Matching Lab (`--scene matching`), `bench/matching_eval.gd`, `scripts/get_cmu_locomotion.sh`.

## Milestone 47 — FSR 3.1 upscaler (2026-11-04)

- `rendering/fellow/upscaling/fsr3` (opt-in, decision 0148): a viewport in the FSR 2 scaling mode runs AMD's FSR 3.1
  upscaler instead of 2.2 — the FidelityFX SDK 1.1.4 (MIT) built from source, with a RenderingDevice backend
  (`effects/fsr3.{h,cpp}`) and the SDK's Vulkan GLSL through Godot's shader builder; Godot's FSR 2.2 options kept
  (motion vectors derived from the depth where there are none, the reactive mask clamp); half precision where the GPU
  has it; the SDK's tunables and debug view as settings.
- PBR Lab on lavapipe at 960 × 540 against an accumulated ground truth: at 2× upscaling less error in motion (−9 to
  −24 %) and flicker (−10 to −14 %) than FSR 2.2, +0.6 to +1.0 dB; in quality mode +0.7 to +0.9 dB, within 0.4-1.1 dB
  of native TAA; as native AA +1.3 dB over TAA in three of four sequences. Still views at 2× softer (−1.3 dB in two of
  three). 8.5 MiB less memory than FSR 2.2 at that size; no validation message of its own.
- FellowBench: `tools/lavapipe/upscaler_check.sh` (TAA, FSR 2.2 and 3.1 at three scales against a ground truth).

## Milestone 46 — world streaming (2026-11-04)

- `FellowWorldStreamer3D` and `FellowStreamingCell3D` (module `fellow_world`, decision 0147): a level in cells, each a
  PackedScene loaded on the ResourceLoader's threads when the camera or a target comes within its distance, its nodes
  built on a worker thread, a few cells a frame entering or leaving the tree (the nearest in first, the farthest out
  first), with hysteresis, `prefetch()`, `load_now()`, `is_settled()` and statistics; the cell's own children are its
  proxy while it is unloaded.
- Texture streaming: a texture not used yet keeps its small mips (a cell's, loaded before the cell enters the tree);
  2D, the decal and area light atlases and materials whose UVs it cannot estimate pin a texture at full resolution.
- A `.ctex` loads where a `Texture2D` is expected (stock: no loader).
- World Lab (lavapipe): at 1080p 289-612 MiB of video memory a view instead of 740 MiB with world and texture
  streaming, the start 4.09 → 2.55 s, the same images (one pixel by one level at 1080p); over a flythrough the peak
  708 → 321 MiB.
- FellowBench: World Lab (`--scene world`, `--world_streaming=1`, generated cells), the streamer's state in results.

## Milestone 45 — texture streaming (2026-11-04)

- `rendering/fellow/streaming/textures` (opt-in, decision 0146): VRAM-compressed `CompressedTexture2D` with a full mip
  chain load only their mips at or below 128 px; the RenderingServer estimates the finest level each texture can need
  (the cameras, the instances' boxes and scales, the surfaces' texel densities, BaseMaterial3D's `uv1_scale`, the
  samplers' bias), loads it on worker threads, swaps it in under the same RID and releases it when no longer needed,
  within `texture_budget_mb`. `RenderingServer.fellow_get_texture_streaming_info()` reports it.
- Streaming Lab at 1080p (lavapipe): 3-77 MiB of its 384 MiB of textures resident in a view (all texture memory 221-295
  MiB instead of 602), the textures loaded in 7-9 ms instead of 460 ms, the same images bit for bit once loaded.
- FellowBench: Streaming Lab (`--scene streaming`; textures from `benchmarks/scripts/make_streaming_textures.py`),
  waits for streaming before captures (`--streaming_fixed_wait`, `--streaming_prepass`), the streamer's state in every
  result; `tools/lavapipe/streaming_check.sh`.

## Milestone 44 — neural motion's CPU side and faster tensor-core products; readiness for AAA (2026-11-04)

- `fellow_motion` off the main thread (decision 0144): the service encodes the requests and decodes and
  endpoint-corrects the results on the WorkerThreadPool, one task per request; a character interpolates, crossfades
  and poses only the 26 joints the model drives, with a ring history and no per-frame allocation. The characters'
  main-thread work a step: 64 characters 0.888 → 0.212 ms on the laptop's CPU (16 on the cloud's: 0.611 → 0.204 ms);
  the same motion within 8.3e-6 m.
- The tensor-core products (decision 0145): the activations loaded four at a time (`vec4`), the epilogue's addresses
  and mask a row at a time — the same results bit for bit, 13-22 % faster from 2 requests on (RTX: 16 at once
  15.23 → 12.60 ms, 64 at once 51.55 → 40.95 ms; a request 4.03 ms). Six other designs measured and not kept.
  `FELLOW_MOTION_GEMM=scalar` (diagnostic) takes the scalar loads.
- Motion Lab on the RTX (milestone 43's build alternating with this one): 64 characters 8.52 → 7.33 ms a frame in
  flush mode, 4.30 → 3.56 ms asynchronous (the 99th percentile 11.6 → 6.1 ms); 16 characters 3.51 → 3.43 ms.
- `docs/fellow_aaa_readiness.md`: an assessment of FellowEngine's readiness for AAA production — a scorecard of 14
  areas, what an AAA project would hit first, what it is ready for now, a path in seven steps. Verdict: not AAA-ready as
  an engine (streaming, platforms and GPU breadth, upscaling, animation, tools); a renderer and simulation close to
  AAA-class on Windows/Vulkan/NVIDIA, ready for PC indie and AA games with a high-end look.

## Milestone 43 — neural motion: MotionBricks on the GPU (2026-11-03)

- New module `fellow_motion` (decision 0143): `FellowMotionModel` runs NVIDIA's MotionBricks SOMA model (a root and a
  pose transformer and a VQ-VAE decoder, 188 M weights) on a RenderingDevice of its own — a plan of 251 GPU ops that
  `tools/fmb_convert.py` writes from the released checkpoints into an `.fmb` file, checked against NVIDIA's PyTorch
  model (`tools/fmb_plan.py` executes the same plan in NumPy). The weights are NVIDIA's (NVIDIA Open Model Agreement)
  and are not in this repository.
- Tensor cores: `VK_KHR_cooperative_matrix` enabled in the Vulkan driver when the device has it
  (`RD::SUPPORTS_FELLOW_COOPERATIVE_MATRIX_F16`); the products run on it with fp16 weights (`cooperative_matrix`, on),
  fp32 elsewhere. RTX 5070 Ti Laptop (in use): a request 4.3 ms, 16 at once 18 ms, 64 at once 62 ms (the first
  version: 32, 68 and 171 ms).
- `FellowMotionCharacter3D`: a desired velocity in, a walking, jogging, running, turning, stopping and standing
  character out, with no animation clip (root-only targets from a relaxed stance; MotionBricks' runtime glue ported);
  one batched service per model (async, flush or immediate); a skinned SOMA mannequin (`tools/fmb_usd.py`). Falls
  (the training data has lying and crawling): the hips' target at a standing height, `get_up` (a standing target on
  the ground), `max_speed` 3.5 m/s — 32 characters for 40 s: 8 falls, all back up within 0.4 s.
- FellowBench: Motion Lab (`--scene=motion`, `--motion_model`, `--motion_body`, `--motion_crowd`, `--motion_mode`,
  `--motion_rewind`): 64 characters 9.4 ms a frame waiting for their requests, 5.0 ms with a worker thread running them.

## Milestone 42 — the weather's own rain in thin streaks (2026-11-03)

- A rain node a FellowWeather3D creates (`create_missing`) draws its drops as thin streaks (`streak_width` 0.004 m,
  decision 0142); a scene's own rain node is left as it is.
- The final check of milestones 36-42 (`m41_f317_final`, stock against fellow229 and fellow236, the nine scenes, 3 runs):
  fellow236 faster than stock in every scene (Stress Lab within its spread, its frame bound by the render thread), and
  against fellow229 each scene within its runs' spread. The README's table is from it.

## Milestone 41 — thin rain streaks (2026-11-03)

- `FellowRain3D.streak_width` (decision 0141, 0: off): each drop drawn at its own width or a pixel at its distance,
  whichever is wider, its opacity scaled by their ratio — near drops thin, far ones faint, instead of `drop_size`'s
  bars (heavy by day against the sun). FellowBench: `--weather_streaks`.
- Milestone 36's frozen puddles: white only at their edges (the rims had turned whole puddles white in Bistro).

## Milestone 40 — slush (2026-11-03)

- `FellowRain3D.slush` (decision 0140): melting snow soaks with its meltwater — greyer, glossier, without glints, its
  thin parts first. A FellowWeather3D raises it while snow lies above 0 °C (fully at 3 °C or in the rain) and lowers it
  below freezing and under fresh snow. `--weather_ground` takes a fifth value, the slush.

## Milestone 39 — wind-driven rain (2026-11-03)

- `FellowRain3D.wind_driven` (decision 0139, 1): in a wind the shelter follows the drops' slant — the heightfield
  looked up back along their drift as well — so walls facing the wind get wet under their eaves (and as wet as the
  ground), the rain reaches in under an awning on the windward side and the lee stays dry beyond it. Nothing changes
  below a drift of 0.2 m per metre of fall (a breeze of 1.8 m/s); not for snow. FellowBench: `--weather_wind_driven`.

## Milestone 38 — wetting and drying in patches (2026-11-03)

- `FellowRain3D.drying_patches` (decision 0138, 1): between dry and wet the surfaces are wet in patches — the puddles'
  noise taken as the ground's lows and highs, a broad and a fine noise with it: the highs dry first and wet last — and
  the puddles shrink to their deepest instead of fading. At a wetness of 0 or 1 the image is the same bit for bit.
  FellowBench: `--weather_patches`.

## Milestone 37 — showers (2026-11-03)

- `FellowRain3D.showers` (decision 0137, 0 by default): with the volumetric clouds on, it rains at the camera only as
  the clouds above let it — under their dense parts, as the rain shafts hang — so showers pass over with the clouds'
  wind: the drops, the ripples, the wetting and the settling snow follow; the shafts and the rainbow keep the rain set.
  A one-thread probe of the clouds' layer at the camera, read back asynchronously (0.010 ms on the RTX, `m37_f310`).
  FellowBench: `--weather_showers`. Showcase: a shower passing over Bistro.

## Milestone 36 — ice and hoarfrost (2026-11-03)

- `FellowRain3D.freeze` and `.frost` (decision 0136): the water on the ground frozen — no ripples, the puddles dark
  clear ice with white rims, the wet film a glaze — and hoarfrost on what faces the sky where the rain would reach, fine
  grey-white grains growing into a veil the surface shows through, glinting in the sun; under the snow cover.
- A FellowWeather3D's ground model below 0 °C freezes the water and, when nothing falls, grows the frost (slower under
  clouds), in the rain node's `freezing_time` (600 s) at −5 °C; above 0 °C both thaw. It creates its rain node in the
  cold; ready below 0 °C it settles the ground frozen and frosted under a clear sky.
- FellowBench: `--weather_temperature`, `--weather_ground=<wet,snow,freeze,frost>`, `--weather_drops` (0: none drawn).

## Milestone 35 — rain shafts (2026-11-03)

- `FellowRain3D.shafts` (decision 0135): while it rains under the volumetric clouds, grey curtains of rain hang below
  their dense parts (local coverage 0.7 to 0.95), streaked along the fall and drifting with the clouds, beyond 2 km of
  the camera and fading out from 25 to 40 km; snow's are brighter. Without rain the clouds' trace is the same bit for
  bit (lavapipe).
- Cost on the RTX (Water Lab in showers, `m35_f307`): the clouds' pass +0.05 ms; the frame within noise.

## Milestone 34 — rainbows (2026-11-03)

- `FellowRain3D.rainbow` (decision 0134): while it rains or lately rained (fading over 90 s once it stops, none once it
  snows) and the sun shines on the rain, the primary and secondary bows around the point opposite the sun — from each
  wavelength's refraction in water through the CIE matching functions, the sky brighter inside the primary and darker
  between the two — over the sky and over what stands behind the rain, dimmed by the clouds' shadow at the camera.
- Off is the previous image (lavapipe). Cost on the RTX (Bistro raining, `m34_f305`): the pass 0.045 ms, the frame
  +0.07 ms. FellowBench: `--weather_rainbow`. Showcase: a double rainbow over Bistro as the rain clears.

## Milestone 33 — the clouds' shadows and the sky's light under them (2026-11-03)

- `post/clouds/shadows` (decision 0133, on with the clouds): a map of the sun's transmittance through the cloud layer,
  512² over 16 km around the camera (the clouds' own density, eroded edges included), multiplied into the sun's shadow
  in the colour passes — moving shadows on a cloudy day, sunny gaps under an overcast; a FellowWeather3D's `sunlight`
  factor steps aside while they are on.
- `post/clouds/sky_light`: where the clouds cover the sky, its ambient light and reflections turn grey (no clear-sky
  blue on a wet street under rain clouds).
- Fixed before release: with ray-traced GI on, reading the map written earlier in the same frame lost the device on the
  RTX; the map is double-buffered (read a frame later).
- Off is the previous image (lavapipe: Rain Lab without drops, Water Lab, Rain Lab under clouds with both off, bit for
  bit). Cost on the RTX (Bistro under clouds, `m33_f305`): the map 0.12 ms, the frame +0.17 ms.
- `Light3D::get_light_rid()` serves the sun's identification; `light_storage.cpp` skips the weather's sun factor
  under the clouds' shadows.

## Milestone 32 — a weather controller (2026-11-03)

- Added `FellowWeather3D` (decision 0132): the weather from one node — presets (clear, cloudy, overcast, rain, storm,
  snow, blizzard) or a custom state of wind, rain or snow, lightning, cloud coverage and density, sunlight, sky light,
  fog and temperature — changed smoothly with `set_weather(weather, seconds)` (rain and snow hand over at the
  transition's midpoint). It drives the scene's `FellowWind3D`, `FellowRain3D` and `FellowLightning3D` (creating the
  missing ones), the volumetric clouds through a render-side override, the sun on the scene's surfaces only (the sky
  and the clouds keep the full sun), the environment's fog and background energy, and the ground: wet in the rain,
  drying after it, covered by falling snow below freezing, melting above it. Nothing in the editor.
- `Light3D::get_light_rid()` (C++): a light's RenderingServer RID (`VisualInstance3D::get_base()` is not set for lights).
- Off is the previous image (lavapipe: Rain Lab without drops, Water Lab bit for bit). Cost on the RTX (Bistro
  exterior, `m32_f297`): the controller not measurable, its weathers the cost of their parts (rain +0.5 ms).
- FellowBench: `--weather`, `--weather_cycle`, `--weather_times`. Showcase: Bistro under each weather, a time-lapse.
- The decision index lists records 0127-0132.

## Milestone 31 — lightning lights the clouds (2026-11-02)

- `FellowLightning3D.cloud_glow` (decision 0131): while a flash lasts, the volumetric clouds glow around it — by how
  near the view passes to the flash and how opaque they are — added in the clouds' composite at full resolution every
  frame (their traces, accumulated over frames, would smear a flash of a few frames). Without a flash the clouds are
  bit for bit milestone 30's (lavapipe). Showcase: the thunderstorm in Rain Lab under a cloud deck.
- Snow tracks: a new `track_window` starts the tracks afresh; a one-step parallax for them was tried and reverted.
- The defaults are not slower (`m30_f294_final`, stock / fellow212 / fellow220, 3 runs): fellow220 faster than stock in
  every scene (Sponza −54.2 %, Bistro exterior −33.4 %, City Lab −25.8 %, Crowd Lab −24.0 %, Bistro interior −23.6 %,
  Lights Lab −23.4 %, Foliage Lab −17.8 %, PBR Lab −16.4 %; Stress Lab −2.7 %, within its spread this time). Against
  milestone 26's build within the spread (`m30_f296_order`, the order reversed).

## Milestone 30 — snow tracks (2026-11-02)

- Added `FellowSnowTracker3D` and `FellowRain3D.stamp()` (decision 0130): feet, wheels and runners press tracks into
  the snow while they touch the ground (the shelter heightfield, eroded); the cover shows their walls, packed snow at
  their bottom, a rim beside them and the ground where they cut through; the falling snow fills them back. The
  tracks live in a world-anchored, wrapping R16F window around the camera (48 m, 2048², `tracks`, `track_window`,
  `track_resolution`, `snow_depth`, `track_refill_time`), updated only where something changed.
- Cost on the RTX (Rain Lab snowing, a cart's wheels pressing every frame, `m30_f292`): not measurable. Rain Lab
  without drops and Water Lab bit for bit on lavapipe.
- FellowBench: `--weather_snow_footprints`, `--weather_snow_ruts`, `--weather_snow_depth`; Rain Lab `--rain_tracks=1`.

## Milestone 29 — lightning (2026-11-02)

- Added `FellowLightning3D` (decision 0129): strikes at random around the camera (`strikes_per_minute`,
  `distance_range`) or on `strike()`; two to four return strokes, each a flash decaying over about 40 ms — a
  directional light from the bolt's direction with shadows (no sun disc, not taken for the sun by `FellowWater3D`), a
  branching bolt of a constant width on screen, a lit cloud. The same clock gives the same storm; `struck(position,
  distance)` for the thunder.
- Cost on the RTX (Rain Lab at dusk, `m29_f290`): +0.04 ms of GPU time on average with a strike every 2 s; nothing
  between strikes.
- FellowBench: `--weather_lightning`, `--weather_lightning_flash` (captures), `--weather_lightning_frames`
  (sequences). Showcase: a thunderstorm in Rain Lab.

## Milestone 28 — snow (2026-11-02)

- `FellowRain3D.precipitation` = Snow (decision 0128): flakes drift down in a box around the camera, take the
  scene's wind where they are (gusts included, the particles' Wind group), swing about their paths, stop on the
  shelter heightfield and receive shadows; drawn in the opaque pass with hashed alpha so that TAA reprojects them
  (blended, TAA wiped them out).
- `FellowRain3D.snow`: a snow cover on what faces up where the snow falls — patchy with ragged edges while thin,
  everything facing up once deep, nothing on slopes over 60°, bare under roofs and canopies (the shelter eroded by
  35 cm, so wires and lamps overhead leave no bare spots); smooth with gentle undulations, glinting
  (`snow_sparkle`); `snow_follows_precipitation` grows it in `snowing_time` and melts it in `melting_time`.
- The rain unchanged: Rain Lab without drops and Water Lab bit for bit on lavapipe. Cost on the RTX (Rain Lab,
  `m28_f289`): snowing on a covered street +0.37 ms of GPU time (raining +0.34).
- FellowBench: `--weather_snow` in any scene, Rain Lab `--rain=snow`. Fire Lab's embers are round.
- Class reference for the new members and for milestone 27's water and particle wind members.

## Milestone 27 — the scene's wind for water, gas and particles (2026-11-01/02)

- `FellowWater3D.wind_from_scene` (decision 0127): the spectrum follows the active `FellowWind3D`'s speed and
  direction, and its gusts roughen the shortest waves — darker, rougher water in a gust, a mirror in a lull, the
  "cat's paws" running over a lake (`gust_ripples` scales them).
- `FellowGasVolume3D.wind_from_scene`: the gas's wind each step is the scene's wind at the box's centre, gusts
  included; flames and smoke lean and waver with the gusts.
- `ParticleProcessMaterial` gets a Wind group (`wind_enabled`, `wind_influence`): the particles' horizontal velocity
  relaxes towards the wind at their position, gusts included. Particle shaders read it as `WIND_VELOCITY` (zero
  without a wind and on the Compatibility renderer).
- Off is the previous image: Water Lab and Fire Lab without a wind bit for bit on lavapipe. Cost on the RTX
  (`m27_f287`, `m28_f288`): the water's gust ripples and the gas's wind not measurable, Particles Lab's update +0.04
  to +0.15 ms, its frame +0.09 ms.
- Fixed: Water Lab with contact shadows crashed — the depth pre-pass bound per-render masks that did not exist yet
  (`84f3a8e`).
- FellowBench: `--weather_wind=<m/s>` in any scene (Water, Fire and Particles Lab hand it on), `--wind_leaves=<n>`
  falling leaves in Wind Lab.

## Milestone 26 — wind in the forest (2026-10-29/30)

- Added `FellowWind3D` (module `fellow_fluid`, decision 0125): the scene's wind with gusts, a noise field travelling
  with it that rolls over a meadow in waves. Each plant bends with the wind's force towards its top, sways at a
  frequency of its size, its branches at their own phases, its leaves flutter; normals turn with the bend and bent
  grass brightens (a sheen). `BaseMaterial3D` gets a Wind group (`wind_height`, `wind_bend`, `wind_flutter`,
  `wind_sheen`); a `ShaderMaterial` uses the render mode `fellow_wind` and the vertex built-ins `WIND_HEIGHT`,
  `WIND_BEND`, `WIND_FLUTTER`, `WIND_SHEEN`. Shadows and motion vectors follow (TAA and motion blur see it);
  `FellowRain3D`'s drops follow the same wind.
- New bench scene Wind Lab (`--scene=wind`: about 40 k grass clumps, 700 broadleaf trees, 500 bushes). Without a
  `FellowWind3D` and without wind materials, City Lab, Water Lab, Rain Lab `--rain=off` and Foliage Lab with its
  TIME-based sway render bit for bit the images of `d8f2909`.
- The wind's cost is in the shadows. MultiMesh culling now uses the wind's bound on the displacement, and the far
  cascades (from the third, `shadows/wind_cached_from_cascade` = 2) are cached with the plants' pose of their last
  build: lavapipe Wind Lab −41 to −63 % GPU time against the first build, 32-58 % less than the TIME-based sway
  projects write. RTX (`m26_f275_wind`): still 3.566 ms of GPU time, `FellowWind3D` 4.122 ms (+0.56: the near shadow
  cascades +0.33, the opaque pass +0.23, the pre-pass +0.06), the TIME-based sway 5.372 ms (+1.81); the wind with
  gusts is 1.25 ms (23 %) cheaper than what projects write.
- Optimizations of the features of milestones 24-26 (2026-10-29, lavapipe):
  - rain: the ripples' compute works out the 75 cells' drops once per group in shared memory instead of 27 times per
    texel (exact): 14.1 → 9.4 ms on lavapipe (−33 %; on the RTX it is 0.04 ms) (0124);
  - water: reflections traced over a Hi-Z pyramid of the depth texture (`postfx/depth_copy_nearest_mipmaps`, on,
    0126): on the RTX the reflections 0.99 → 0.61 ms (−38 %), Water Lab's GPU time 3.128 → 2.762 ms (−12 %; shore
    −29 %, pier −24 %, glint −36 % of the water's pass, aerial +26 %); the far shore reflected at its true parallax,
    without jitter;
  - tried and not kept: a Fresnel-scaled step count for the reflection march (+2-9 %, the spread; reverted).
- On the RTX, the night of 2026-10-29/30 (rows 5-14 of the report's table):
  - row 5, rain, the ripples' cells shared: the ripples' compute −0.025 ms; Rain Lab's frame unchanged (the basin's
    depth pyramid +0.047 ms); kept;
  - row 6, water, the rays towards the camera bounded by `reflection_distance`: aerial −0.01 ms, the rest within the
    spread (`m26_f276`); not kept;
  - row 7, water, the depth pyramid asked for only while reflections are traced (`560d36c`): without reflections the
    depth copy 0.079 → 0.026 ms (`m26_f278`); exact; kept;
  - row 8, wind, the shadows cached from the second cascade: −0.11 ms more than from the third, but only the nearest
    cascade's shadows sway; the third stays;
  - row 9, depth texture, the single-level copy skipped where the pyramid replaces it (`e99e5db`): the depth copy
    −0.023 ms in Water Lab and Rain Lab (`m26_f280`); exact (lavapipe: Water Lab bit for bit); kept;
  - row 10, water, where the shading without reflections goes (`m26_f281`): of the 0.46 ms, the cascades' lookups
    0.21 ms (their anisotropic filtering 0.10), the foam's noise 0.013, the caustics 0.02, the refraction 0.01; the
    rest the lighting;
  - row 11, the labs the final run does not cover, before / after milestone 26 (`m26_f283`, fellow207 / fellow211):
    frame time Fire Lab 2.914 / 2.950 ms, Burn Lab 3.669 / 3.628, Fluid Lab 2.315 / 2.311, Particles Lab
    2.946 / 2.921, Blend Lab 2.008 / 2.033, within the runs' spread;
  - row 12, burning (milestone 22), where its drawing goes (`m26_f284`): +0.84 ms of GPU time against the original
    meshes (the opaque pass +0.43, the depth pre-pass +0.28, the shadows +0.16); the crack cells 0.19 ms of it, the
    vertices' march into the voxels 0.37 ms (it ran in every pass drawing the mesh);
  - row 13, burning, the crack cells skip the neighbours that cannot be nearer (exact): no gain (the pre-pass
    0.358 ms with and without, the opaque pass +0.02 ms, `m26_f285`); reverted;
  - row 14, burning, the vertices march into the voxels once per frame with steps, in a compute pass, the materials
    reading them by `VERTEX_ID` (`fluid/burn_vertices_cached`, on, 0120): Burn Lab's GPU time 2.634 → 2.139 ms
    (−19 %; the frame −13 %): the shadows −0.14 ms (−65 %), the opaque pass −0.27, the pre-pass −0.13, the compute
    pass +0.03; at 48 voxels per object −24 % (`m26_f285`); as shipped (fellow213) 2.638 → 2.134 ms, Fire Lab
    unchanged (`m26_f286`); the images alike (at most 151 pixels per 1080p view differ, PSNR ≥ 81 dB).
- Final check against stock (nine scenes, three runs each after a pass filling the shader caches; frame time):
  `m26_f279_final` (fellow210) faster in every scene and every pair of runs — Sponza −52.8 %, Bistro exterior
  −29.6 %, City Lab −27.4 %, Bistro interior −24.1 %, Crowd Lab −23.0 %, Lights Lab −22.9 %, Foliage Lab −18.0 %,
  PBR Lab −14.7 %, Stress Lab −10.3 %. Again at the end of the night with fellow212 (`m26_f285_final`: the copy
  skipped, the burning's vertices marched once per frame), faster in every scene and every pair of runs — Sponza
  −54.6 %, Bistro exterior −30.8 %, City Lab −25.1 %, Bistro interior −23.5 %, Lights Lab −22.2 %, Crowd Lab
  −21.8 %, Foliage Lab −16.7 %, PBR Lab −16.0 %, Stress Lab −11.5 %.

Details: [report](docs/fellow_milestone26_report.md)

## Milestone 25 — rain and wet surfaces (2026-10-29)

- Added `FellowRain3D` (module `fellow_fluid`, decision 0124). Drops around the camera: stock GPU particles drawn by a
  shader of their own as lit streaks along their velocity (leaning with the wind), colliding with the scene seen from
  above and splashing where they land. Wet materials: every opaque Forward+ material wetted after its own code where
  the rain reaches it — porous surfaces darker, all with a glossy film, puddles on flat ground with the rain's ripples
  (a tiling texture computed on the GPU every frame) — in the depth pre-pass too, so screen-space reflections show the
  street in them. Shelter: a heightfield of the scene from above, following the camera, keeps the ground under roofs
  and trees dry and the drops off it. A `FellowWater3D` shows the ripples too.
- The renderer keeps a weather state on the render thread (`RendererRD::FellowWeather`) and a specialization bit
  (`fellow_wetness`), so nothing changes without rain: City Lab and Rain Lab `--rain=off` bit for bit the images of
  `5e26af0` (with the final build Rain Lab `--rain=off` has 10 pixels one level off in the basin: float rounding in
  the water's march).
- New bench scene Rain Lab (`--scene=rain`, `--rain=on|dry|off`, `--rain_light=day|dusk`): a town street, a cobbled
  square with a fountain basin, an arcade whose floor must stay dry, a bus shelter, a parked car, street lamps.
- Cost on the RTX (Rain Lab flythrough, 3 runs each): 0.36 ms of GPU time, after three rounds of optimization from
  0.49 ms (frame: no rain 1.889 ms, the first version 2.398 ms, the last 2.243 ms); a `FellowRain3D` without rain
  0.04 ms (the spread). The wetting's five `textureGrad` lookups became lookups at explicit mip levels (the wetting
  0.175 → 0.116 ms). The rest of the 0.36 ms: SSR on the wet surfaces 0.13 ms, the particles 0.04 ms, the ripples'
  compute 0.04 ms, the drops' drawing 0.03 ms.
- Water Lab: a reflection march with the clip position linear along the ray made no measurable difference; 16
  reflection steps instead of 32 save 0.36 ms (frame 2.974 ms against 3.310).

Details: [report](docs/fellow_milestone25_report.md)

## Milestone 24 — water: lakes and rivers (2026-10-28)

- Added `FellowWater3D` (module `fellow_fluid`, decision 0123), a body of water to the horizon: wind waves simulated
  on the GPU after Tessendorf (JONSWAP for the wind and fetch, FFT in three cascades of 160 / 27 / 5 m), matching
  NumPy to half-float precision (worst relative error 9 x 10⁻⁴); the river's simulation (`FellowShallowWater3D`) drawn
  as part of the lake, its waves carried by the flow; reflections traced in screen space with the sky where nothing is
  hit; refraction, absorption and in-scattering, foam at shores and objects, caustics from the waves' own slopes, the
  sun's glitter path.
- Exact: the screen texture's copy builds its mip chain only when a material drawn this frame samples its mips
  (`postfx/screen_copy_mipmaps_on_demand`): the copy 0.031 ms (0.064 with its mips always); Water Lab and Fluid Lab
  bit for bit with the option on and off.
- New bench scene Water Lab (`--scene=water`; `--water=basic` is what a Godot project would use). Off, Fluid Lab
  renders bit for bit the images of `6f091cd`.
- Cost on the RTX (Water Lab flythrough, frame / the water's pass): no water 1.615 ms; Godot's water
  1.999 / 0.166 ms; `FellowWater3D` 3.482 / 1.591 ms (`m24_f269`); with the cheaper reflection march
  3.264 / 1.389 ms; without reflections 2.372 / 0.463 ms (`m24_f270`). The waves' compute 0.10 ms, the simulation
  0.14 ms, the caustics 0.03 ms. The reflections are the cost: 1.13 ms, and 0.93 ms after the Fresnel cutoff, steps by
  screen length and jitter (−18 %, 45-57 dB against the full march). In all, 1.6 ms of the frame (Godot's water
  0.38 ms), more than half of it the reflections (milestone 26 made them cheaper).

Details: [report](docs/fellow_milestone24_report.md)

## Milestone 23 — far objects: contribution culling, automatic HLOD (2026-10-28)

- Contribution culling (decision 0121, off by default): the camera skips a mesh or MultiMesh node — and, with
  MultiMesh culling, each MultiMesh instance on the GPU — whose bounding sphere would cover fewer than N pixels of the
  viewport's width (`geometry/contribution_cull_pixels`); a directional cascade skips casters spanning fewer than N of
  its texels (`shadows/contribution_cull_texels`). At about 4 px of 1080p: 300-1 400 nodes per view not drawn, 7-13 %
  fewer primitives, the render thread 1-7 % shorter; 62.9-78.4 dB against the full image. Small MultiMesh instances
  are thinned, not culled (`geometry/contribution_cull_instances`): culled, Foliage Lab's meadow turned 3.7 levels
  lighter; thinned, its mean colour stays within 0.05 levels.
- Added `FellowHLOD3D` (module `fellow_world`, decision 0122): the static meshes below it are replaced beyond a
  distance by proxies. Repeated meshes become instanced proxies (one MultiMesh per kind, culled instance by instance
  on the GPU, drawn from the distance on): the same image bit for bit on lavapipe, the render thread 23-42 % shorter,
  the GPU unchanged; City Lab's 18 800 nodes in 14 proxies, built in 44 ms. Unique meshes are merged per cell and
  material into meshes with generated LODs. Shadows are decided per cascade, camera-independent, so the directional
  shadow cache keeps them.
- City Lab flythrough on the RTX (`m23_f267`): stock 2.705 ms frame (render thread 2.066 ms, GPU 1.789 ms);
  fellow200 2.053 ms; with contribution culling at 4 px 2.020 ms (−1.6 %); with `FellowHLOD3D` at 100 m 1.813 ms
  (−11.7 %), render thread 1.172 ms (−26.4 %), GPU 1.746 ms. Foliage Lab with contribution culling, after the
  compaction grows only the instances the cull kept (`m23_f268`): aerial −10.5 %, forest −1.2 %, meadow −2.4 %.
- Impostors (`FellowHLOD3D.impostor_distance`, an option): far instances of heavy meshes drawn as octahedral
  impostors baked at run time (8 x 8 views of 128 px). They do not pay for Foliage Lab's 420-triangle trees
  (`m23_f268_foliage`): flythrough 4.805 → 4.671 ms (−2.8 %), but aerial +5.1 % and forest +6.2 %; images 27.4 / 49.0
  / 32.0 dB. `impostor_min_triangles` defaults to 2 000, so light meshes stay meshes.
- Tried and not kept: HLOD merging every mesh per cell (18 814 meshes into 196 proxies: a third of the triangles, but
  1 500 draws instead of 200 and the render thread no faster — merging repeated meshes undoes Godot's instancing).

Details: [report](docs/fellow_milestone23_report.md)

## Milestone 22 — burning objects: char, embers, ash (2026-10-26/28)

- Added `FellowBurnable3D` (module `fellow_fluid`, decision 0120): a `MeshInstance3D` burns like wood in a gas
  volume's fire. Per object a GPU-simulated box of voxels (temperature, wood, char, ash): conduction, the heat of the
  gas's flame or the surface's own flame, pyrolysis (wood → char; the volatiles are the gas's fuel, so the flames come
  from the object), char oxidation (embers → ash), the remains falling to the ground and sliding into heaps. Coupled
  both ways with `FellowGasVolume3D`.
- Drawn on the object's own material (BaseMaterial3D or ShaderMaterial, extended): the mesh subdivided, its vertices
  receding with the wood and char, char and ash colours, embers glowing in cracks; burned-through parts not drawn; the
  ash and crumbled charcoal drawn as a heap of its own (`FellowAshHeap`). Below `collapse_fraction` of wood and char
  the physics body stops colliding (signal `collapsed`).
- Verification: the GPU matches a NumPy reference (`burn_reference.py`): `--case=solo` 1.1 × 10⁻⁵, `--case=ash`
  2.2 × 10⁻⁵, `--case=gas` 9.1 × 10⁻⁷ (relative L2); Fire Lab and the gas checks unchanged bit for bit.
- New bench scene Burn Lab (`--scene=burn`): two logs and a branch over a kindling fire, a crate lit at a corner. The
  branch burns away by 15 s, the logs by 35-40 s, the crate's planks by about a minute; the logs end as 0 % wood,
  13-25 % char, 9-11 % ash of their volume at 70 s. The look was reworked on 2026-10-27 (standing, licking flames;
  alligator char; beds of grey ash with pieces of charcoal).
- Cost on the RTX (`m22_f267_burn_cost`, fellow200): frame 3.417 ms burning drawn and simulated, 2.594 ms simulated
  with the original meshes drawn, 2.387 ms with neither. The simulation of four objects costs about 0.2 ms of the frame
  (0.03 ms of GPU time); drawing them burning 0.8 ms (milestone 26 cut that with `fluid/burn_vertices_cached`).

Details: [report](docs/fellow_milestone22_report.md)

## Milestone 21 — gas: where the time goes, sparse bricks (2026-10-26)

- Sparse bricks (decision 0119, on by default: `FellowGasVolume3D.sparse`, `sparse_margin`; project setting
  `fluid/gas_sparse`): only the 4³ bricks within two bricks of smoke, heat, fuel or an emitter are simulated. Fire
  Lab's simulation per step on the RTX: `--gas_res=64` 1.77 → 1.58 ms (−11 %), frame 3.38 → 3.10 ms (−8.2 %);
  `--gas_res=128` 6.43 → 3.16 ms (−51 %), frame 8.52 → 5.04 ms (−41 %).
- Verification: the GPU matches the NumPy reference, which models the bricks, to ≤ 3.1 × 10⁻⁶ after 30-60 steps; two
  runs bit for bit; dense volumes are milestone 20's bit for bit; City Lab 0 differing pixels.
- Profile (`fluid/gas_profile_passes`): the pressure solve is 65-77 % of a step. At 128 cells, dense → sparse:
  emission group 0.16 → 0.34 ms, advection 0.84 → 0.25, forces 0.54 → 0.17, pressure 4.49 → 2.62, projection and
  bricks 0.72 → 0.29.
- From the RTX profiles: after a world-space box's shift the bricks outside the simulated ones are cleared one
  invocation per texel, not per brick (the emission group 0.58 → 0.34 ms at 128 cells).
- Tried and not kept: the multigrid's small levels in one workgroup (`fluid/gas_mg_tail_cells`): the same state bit
  for bit, slower at every threshold but 2048 cells at 64 (−2.0 %).

Details: [report](docs/fellow_milestone21_report.md)

## Milestone 20 — smoke and fire (2026-10-26)

- Added `FellowGasVolume3D` (module `fellow_fluid`, decision 0117): a box of air simulated on the GPU, one step per
  physics tick — a staggered grid, MacCormack advection, combustion, buoyancy, vorticity confinement, turbulence, wind,
  a multigrid pressure projection; the physics bodies inside it are moving obstacles. Its `FellowGasEmitter3D`
  children emit smoke, fuel and heat.
- Drawn by Forward+ (decision 0118): a half-resolution ray march with the smoke's self-shadow, the sky's light, the
  fire's blackbody emission (its colour from the temperature × 1.4, `fire_temperature_scale`), the smoke's shadow on
  the scene; an omni light at the fire placed and coloured from the simulated emission; the velocity as a texture for
  GPU particles (embers).
- Verification: the GPU's state equals a NumPy port of the solver to float rounding (≤ 2.5 × 10⁻⁶ after 30-60 steps,
  except the campfire's fuel after 60 steps, 9.6 × 10⁻⁵); two runs of Fire Lab render the same frames bit for bit;
  without a gas volume every frame is milestone 19's bit for bit.
- New bench scene Fire Lab (`--scene=fire`: a campfire, a smoking chimney, a sphere through the smoke, a carried
  torch). Cost on the RTX (`m20_f261`): at `--gas_res=64` (0.47 M cells) the simulation 1.69 ms of GPU per step, the
  drawing 0.31 ms, the frame 3.25 ms (1.76 without the simulation); at 128 (3.24 M cells) 5.62 and 0.45 ms, the frame
  7.52 ms.
- Final measurement, stock against fellow193 (`m20_f260_final`, nine scenes, three runs each): faster in every scene
  and every pair of runs — Sponza 13.82 → 6.40 ms (−53.7 %), Bistro exterior 6.33 → 4.44 (−29.8 %), City Lab
  2.88 → 2.10 (−27.0 %), Bistro interior 4.31 → 3.33 (−22.7 %), Lights Lab 3.05 → 2.36 (−22.7 %), Crowd Lab
  5.63 → 4.49 (−20.2 %), Foliage Lab 3.41 → 2.86 (−16.2 %), PBR Lab 2.47 → 2.09 (−15.5 %), Stress Lab 4.82 → 4.43
  (−8.2 %).

Details: [report](docs/fellow_milestone20_report.md)

## Milestone 19 — more of the look, and its cost (2026-10-25)

- Four visual features after Unreal's, off by default (off, the image is the previous build's bit for bit):
  `post/bloom/enabled`, an energy-conserving bloom of the whole image (0112); `post/bloom/lens_flare`, ghosts and a
  halo of the bright sources (0113); `post/white_balance/temperature` and `tint`, a camera's white balance (Bradford
  adaptation to D65) (0114); `post/light_shafts/intensity`, rays from the sun broken by roofs and clouds (0116).
- Three optimizations of milestone 18's features (`m19_f258`): clouds traced a quarter of the pixels per frame
  (`post/clouds/interleaved`, 0115), City Lab's clouds 0.505 → 0.325 ms; the atmosphere's sky no longer redraws
  Godot's radiance every frame, "Setup Sky" 0.25 → 0.002 ms in every scene (0108); contact shadows in 8 steps, City
  Lab 0.159 → 0.104 ms, Sponza 0.282 → 0.179 ms (0107). With every feature on, about 0.5 ms saved per frame in City
  Lab and 0.37 ms in Sponza.
- GPU cost per feature (`m19_f258`, City Lab with an 8° sun / Sponza; none: 2.03 / 6.44 ms): bloom +0.14 (City Lab);
  bloom and lens flare +0.15 / +0.13; light shafts +0.06 (City Lab, where the sun is on the screen); white balance
  −0.002 (n.s.); interleaved clouds +0.39 / +0.15; contact shadows in 8 steps +0.12 / +0.17.

Details: [report](docs/fellow_milestone19_report.md)

## Milestone 18 — the look (2026-10-25)

- Seven visual features after Unreal Engine 5's, each under `rendering/fellow/post/*`, off by default, and off the
  image is the previous build's bit for bit: `post/exposure/histogram` (histogram eye adaptation, 0105),
  `post/local_exposure/enabled` (0106), `post/contact_shadows/enabled` (0107), `post/atmosphere/enabled` (Hillaire's
  sky atmosphere and aerial perspective, 0108), `post/clouds/enabled` (volumetric cumulus, 0109),
  `post/sharpen/strength` (RCAS after TAA, 0110), `post/bloom/lens_dirt` (0111).
- GPU cost, each against none (`m18_f255`/`m18_f256`, City Lab / Sponza / Bistro exterior; none 2.18 / 6.40 /
  4.32 ms): exposure (histogram and local) +0.01 (n.s.) / +0.03 (n.s.) / +0.03; contact shadows +0.22 / +0.34 /
  +0.29; atmosphere +0.11 / +0.10 / +0.07; clouds +0.63 / +0.62 / +0.52; all seven +0.88 (+40 %) / +1.01 (+16 %) /
  +0.86 (+20 %). The histogram's exposure pass is cheaper than stock's reduction (0.054 against 0.062 ms in City Lab).
- Second round (`m18_f257`): clouds traced only where the sky is seen (Sponza +0.19 ms, the pass 0.107 ms, was 0.609;
  Bistro exterior +0.22, the pass 0.151 ms, was 0.496); contact shadows marched in clip space (0-10 % cheaper); the
  sky's Rayleigh coefficients integrated over the sRGB channels (`srgb_rayleigh`, the default), matching a spectral
  sky within 1-2 % where the three-wavelength coefficients leave the red 15-20 % low.

Details: [report](docs/fellow_milestone18_report.md)

## Milestone 17 — physics and collisions (2026-10-24/25)

- Both of Godot's 3D physics engines are faster, and the exact fork's simulation is stock's tick by tick: in every
  case of the new Physics Lab, with both engines, the physics state hashed every 30 ticks equals stock's (also with 1
  to 24 workers). New tools: Physics Lab (five cases), the bench's `--mode=physics`, `benchmarks/physics_bench.py`.
- GodotPhysics3D, exact, on: motion queries skip the trimesh faces a separating-axis test proves out of reach
  (`physics/distance_face_cull`, 0085; with the shape itself and the faces' edge axes, 0096; culled once per query,
  0097; not tested again within a sweep, 0100); a convex polygon's vertices transformed once per SAT test (0086); the
  broadphase's culls on worker threads (0087); a large island solved on every thread in stock's per-body order (0089:
  `pile`'s solve 9.9 → 3.9 ms); islands from contiguous constraint lists (0091); a repeated motion test answered from
  the first within one `move_and_slide()` (0093); rays skip tree nodes beyond the closest hit (0098); vectorised and
  inline segment-box tests (0094, 0099); `Vector3::is_finite()` inline (0103). `physics/verify` checked 50-66 million
  (0085) and 36 million (0096, 0100) skipped faces against GJK: none touching.
- Jolt, exact, on: Area3D contacts recorded per thread instead of under one mutex (0088); the jobs per phase by the
  work, one per 128 active bodies and at least 4 (`physics/jolt_max_jobs`, 0090).
- Laptop, headless, 600 ticks, ms per tick, stock → exact fork (`m17_f254`): GodotPhysics3D `pile` 28.11 → 12.36
  (× 2.27), `stack` 1.37 → 1.13 (−17 %), `chars` 27.39 → 19.95 (−27 %), `rays` 74.08 → 8.65 (× 8.6), `areas`
  4.00 → 2.61 (−35 %); Jolt `pile` 3.52 → 3.50 (−1 %), `stack` 0.77 → 0.65 (−16 %), `chars` 5.77 → 5.78 (=), `rays`
  10.52 → 10.12 (−4 %), `areas` 3.78 → 2.20 (−42 %).
- Fast mode (off by default, `physics/fast/*`; deterministic, not stock's results bit for bit):
  `physics/fast/jolt_shape_cast` (0095) and `physics/fast/godot_toi` (0102). GodotPhysics3D `chars` 12.69 ms (× 2.2),
  `rays` 8.02 ms (× 9.2); Jolt `chars` 3.87 ms (−33 %), `rays` 2.38 ms (× 4.4); Jolt's shape casts within 2.5 mm on
  25 m of stock's.
- Correction kept visible: the first results (`m17_f252`) for `chars` and `rays` were measured on a Physics Lab
  terrain wound facing down (fixed in `2e1cd05`); the numbers above replace them.
- Tried and not kept: Jolt's jobs through a lock-free queue and pump tasks (0092, no consistent gain); a capsule's SAT
  without the faces proven out of reach (0101, exact, no gain); `test_body_motion()`'s broadphase culls from one
  collected set (0104, exact, −1.5 %).

Details: [report](docs/fellow_milestone17_report.md)

## Milestone 16 — a better image: post-processing and ray tracing (2026-10-24)

- Everything new is off by default (with the defaults the image is the previous milestone's bit for bit). Motion blur
  after TAA, a reconstruction filter over the velocity buffer (`post/motion_blur/enabled`, 0078): City
  Lab GPU +0.35 ms, Sponza +0.39 ms. Lens effects folded into the tone mapping pass (`post/lens/chromatic_aberration`,
  `post/lens/vignette`, `post/lens/film_grain`, 0079): within noise.
- Ray tracing (`raytracing/enabled`, 0080): ray queries enabled in the Vulkan driver (stock never turned them on), a
  bottom-level structure per mesh surface, the frame's top-level structure from the mesh and MultiMesh instances
  within 200 m of the camera. Building the top-level structure for City Lab's 7 600 instances took 5.7 ms of the
  render thread with stock's driver code; built in local memory and copied whole, 0.6 ms.
- Four effects on it: ray-traced ambient occlusion in place of SSAO (`raytracing/ambient_occlusion`, 0081), ray-traced
  sun shadows (`raytracing/sun_shadows`, 0082), DDGI from two cascades of ray-traced probes (`raytracing/gi`, 0083;
  probe relocation, `gi_sky_leak` 0.1), ray-traced reflections in place of SSR (`raytracing/reflections`, 0084); a
  path-traced reference (`debug/raytracing_gi_reference`).
- GPU cost against ray tracing on with no effect (`m16_f246_rt_ab`, City Lab / Sponza / Bistro exterior): RTAO
  −4 % / +5 % / +17 %; sun shadows +4 % / +7 % / +14 %; DDGI +57 % / +22 % / +44 %; reflections +8 % / +13 % / +5 %;
  all four +66 % (2.15 → 3.55 ms) / +53 % (6.33 → 9.72 ms) / +59 % (4.07 → 6.45 ms). The render thread pays about
  1 ms for the scene in City Lab and Bistro exterior.
- Tried and not kept: reflections traced by a thread per 2 × 2 block (Sponza 2.04 ms against 1.57 ms).

Details: [report](docs/fellow_milestone16_report.md)

## Milestone 15 — frame pacing, skeletal animation (2026-10-22)

- Closed without its final measurement: the final run (`m15_f229`) was stopped after its first scenes when the job
  queue was cleared at the user's request on 2026-10-22; the numbers below are the milestone's own measurements.
- Six worker tasks instead of ten (`cpu/worker_tasks`, automatic: half the logical processors less two, 1-6; decision
  0073): City Lab's presentation stalls gone, 1 % low 117-281 → 246-289 fps; no scene's mean frame moves.
- New bench scene Crowd Lab (256 skinned characters with 52 bones, an AnimationPlayer and a Skeleton3D each): its
  frame is the main thread animating them, in stock's code.
- Skeletal animation without work whose result is known (0076; `animation/elide_modifier_backup`,
  `animation/full_weight_slerp`, `animation/track_shortcuts`, `animation/key_hints`): the same bone poses bit for bit;
  Crowd Lab between processes stock 5.25 → 4.60 ms (−12.3 %), in one process −19.6 %, and the key hints −4.9 % more.
- A skin's bone transforms handed to the RenderingServer in one call (`animation/batched_skin_transforms`, 0077): with
  the separate render thread Crowd Lab −25.2 % (4.63 → 3.47 ms), now faster than the default thread model (4.34 ms).
- Rejected, exact but without gain: SSR's resolve with its samples shared (`postfx/ssr_resolve_shared`, 0074); TAA's
  tile loaded by every invocation (`postfx/taa_strided_load`, 0075).

Details: [report](docs/fellow_milestone15_report.md)

## Milestone 14 — the same frames on every run (2026-10-22)

- With the defaults and autotune off, two runs at a fixed frame rate render the same frames bit for bit in every
  scene the run-to-run floors are measured in (Bistro interior, PBR Lab, Sponza, Lights Lab), where stock's two runs
  differ at 69-98 dB; also with the separate render thread.
- Textures a pass can write, created without data, cleared before their first use (`frame/clear_new_textures`,
  0070): no measurable cost. The positional shadow atlas's reallocation tolerance counted in simulated time at a fixed
  frame rate (`shadows/atlas_simulated_time`, 0071). Movie Maker mode: a 3D draw waits for its specialized pipeline
  (`frame/movie_wait_pipelines`, 0072): 0 draws on the ubershader (34 without).
- Final (`m14_f213_final`, stock → fellow162): Sponza 13.97 → 6.66 ms (−52.3 %), Bistro exterior 7.06 → 4.52
  (−36.0 %), City Lab 3.35 → 2.24 (−33.3 %), Lights Lab 3.28 → 2.48 (−24.3 %), Bistro interior 4.46 → 3.49
  (−21.8 %), PBR Lab 2.80 → 2.29 (−18.0 %), Foliage Lab 3.90 → 3.20 (−17.9 %), Stress Lab 5.29 → 5.00 (−5.4 %);
  Foliage Lab with one MultiMesh per type 11.31 → 5.09 ms (−55.1 %). Load to the first frame −21 % (Bistro exterior)
  to −60 % (Lights Lab).
- Godot's separate render thread measured with FellowEngine (`m14_f204`): Stress Lab −6.7 %, City Lab −4.5 % (n.s.),
  Bistro exterior −1.6 %; recorded in the options doc as a recommendation for projects whose main thread works.

Details: [report](docs/fellow_milestone14_report.md)

## Milestone 13 — frame pacing, LOD of large surfaces, run-to-run floors (2026-10-20)

- Hot workers linger 30 µs instead of 300 µs (`cpu/hot_workers_usec`, 0065): City Lab's frames of 16-52 ms are gone,
  1 % low 340-382 fps against milestone 12's 44-46 and stock's 244-260; its mean frame −10.4 % against milestone 12.
- Two reads in stock's SSAO/SSIL code fixed (`postfx/ss_interleave_exact_bounds`, `postfx/ss_depth_mips_exact`,
  0067): a last column never written at widths such as 1920, and racing stores into the depth mipmaps. Two runs of
  FellowEngine now give the same 60-frame sequences bit for bit in Bistro interior, PBR Lab and Sponza; two runs of
  stock differ at 69-82 dB.
- Fewer draws on the ubershader during autotune's evaluations (`autotune/prepare_pipelines`, 0068;
  `frame/depth_pipeline_keys`, 0069): Stress Lab 118-289 per measurement → 1, Lights Lab 15-19 → 0, PBR Lab
  57-174 → 17-49.
- Large surfaces at the LOD of their parts (`geometry/cluster_lod`, 0063, an option, off: it changes the image as
  LOD does): Sponza GPU −2.8 % (6.649 → 6.461 ms), render thread +0.101 ms; 63.6 dB on a moving sequence.
- Final (`m13_f199_final`, stock → fellow158): Sponza 13.61 → 6.39 ms (−53.1 %), Bistro exterior 6.55 → 4.45
  (−32.0 %), City Lab 2.84 → 1.94 (−31.8 %), Lights Lab 3.09 → 2.34 (−24.0 %), Bistro interior 4.32 → 3.36
  (−22.3 %), PBR Lab 2.65 → 2.17 (−18.1 %), Foliage Lab 3.66 → 3.03 (−17.2 %), Stress Lab 5.07 → 4.50 (−11.1 %).
  Load to the first frame −11 % (Sponza) to −67 % (Lights Lab).
- Verification: every default against its absence on lavapipe, 151 comparisons, 148 bit for bit and the three
  documented differences; Vulkan synchronization validation 0 hazards. Tried and removed: compiling autotune's other
  choices ahead (`frame/pipeline_prefetch_tunables`, 0066: its tasks hung the engine's exit on lavapipe).

Details: [report](docs/fellow_milestone13_report.md)

## Milestone 12 — the queues, loading, synchronization (2026-10-19)

- Loading (`frame/parallel_shader_create`, `frame/lazy_shader_variants`, 0061): shaders read from the shader cache
  are created in parallel and only when first asked for; a scene's build to its first frame −12 to −62 % against
  stock (Sponza 3.78 → 3.31 s, Bistro exterior 3.78 → 3.08 s, Lights Lab 0.28 → 0.11 s).
- SSIL on the main queue beside the async SSAO and SSR (`frame/async_ss_split`, 0060): in one process with autotune
  on, Bistro interior −2.7 % GPU, Bistro exterior −0.8 %; exact.
- Two synchronization fixes found by Vulkan validation: driver callbacks' barrier stages (`fellow147`), and a barrier
  for a read from a stage the last write was not made visible to (`debug/visibility_barriers`, 0062; no measurable
  cost).
- Autotune: an undecided evaluation of an option that starts off is continued next, and frames that create pipelines
  are not counted (`autotune/continue_undecided`, `autotune/skip_creation_frames`, 0064): Lights Lab's tile culling
  on for 79-100 % of a run (39-100 % before). The final's Lights Lab +3.5 % against milestone 11 was this coin toss,
  not a change of code.
- Final (`m12_f178_final`, stock → fellow151): Sponza 13.54 → 6.24 ms (−53.9 %), Bistro exterior 6.99 → 4.26
  (−39.1 %), City Lab 3.12 → 2.14 (−31.4 %), Bistro interior 4.24 → 3.35 (−21.1 %), Lights Lab 3.09 → 2.44
  (−21.1 %), Foliage Lab 3.66 → 2.96 (−19.0 %), PBR Lab 2.60 → 2.19 (−15.9 %), Stress Lab 4.99 → 4.92 (−1.4 %,
  n.s.).
- Rejected: large surfaces' clusters drawn front to back (`geometry/cluster_front_to_back`, 0058: 2 % off the depth
  pre-pass, nothing off the frame); a compiled sibling instead of the ubershader while a specialization compiles
  (`frame/pipeline_fallback`, 0059: doubles the compilations where materials first come into view).

Details: [report](docs/fellow_milestone12_report.md)

## Milestone 11 — specialized passes, synchronization between command buffers (2026-10-18)

- The colour passes without the code the frame cannot run (`shading/absent_features_specialized`, 0057): six
  specialization bits for decals, reflection probes, directional lights, omni and spot loops and positional shadows;
  the main variants drop to 72-80 registers. GPU in one process: Sponza −9.5 %, Bistro exterior −6.2 %, Bistro
  interior −6.0 %, Foliage Lab −4.7 %, City Lab −4.2 %, PBR Lab −3.4 %, Lights Lab −0.8 %. Exact after four versions
  (v4 on the RTX: bit for bit in City Lab and Bistro exterior, the floors elsewhere).
- Tone mapping compiled for the frame's paths only (`postfx/tonemap_specialized`, 0055): the pass −12 to −14 %, GPU
  −0.3 to −1.1 %. Volumetric fog's density pass without the loops the frame does not run (`postfx/fog_specialized`,
  0056): the pass −21 to −27 % (Lights Lab 0.200 → 0.159 ms).
- Light tile culling split around the async compute part (0049 v6): Bistro interior −1.9 % GPU. Barriers between the
  command buffers of a frame for resources used again with the same usage (`debug/segment_barriers`, 0054): a real gap
  in the render graph closed, no measurable cost.
- Final (`m11_f168_final`, stock → fellow142): Sponza 13.32 → 5.89 ms (−55.8 %), Bistro exterior 5.90 → 4.09
  (−30.8 %), City Lab 2.82 → 2.04 (−27.6 %), Bistro interior 4.06 → 3.05 (−25.0 %), Lights Lab 2.88 → 2.21
  (−23.3 %), Foliage Lab 3.44 → 2.75 (−20.0 %), PBR Lab 2.48 → 2.17 (−12.2 %), Stress Lab 4.82 → 4.48 (−7.2 %).
  Against milestone 10: Sponza −9.9 %, Bistro interior −6.6 %, Foliage Lab −5.3 %, Bistro exterior −5.1 %.
- Rejected: volumetric fog's light loops walked by the subgroup (`postfx/fog_light_loop`, 0053: the pass −5 % in
  Lights Lab, the frame slower in Sponza and Bistro exterior).

Details: [report](docs/fellow_milestone11_report.md)

## Milestone 10 — stock's inefficiencies: the cluster build, glow's blur (2026-10-14)

- The light cluster build without its 21.5 MB clear per frame, with instanced proxy draws and a pack pass per element
  (`lights/cluster_pack_elements`, `lights/cluster_instanced_draws`, 0051; exact): `debug/cluster_verify` 0
  mismatches over 10.6-21.1 billion words per scene; GPU in one process −2.3 % Lights Lab, −1.1 % PBR Lab, −0.9 %
  City Lab.
- Glow's blur without shared-memory bank conflicts, in 16 × 16 tiles (`postfx/glow_blur`, 0052; exact): glow's region
  0.136-0.199 → 0.053-0.076 ms; GPU City Lab −4.5 %, Lights Lab −3.8 %, PBR Lab −3.8 %, Bistro interior −2.0 %,
  Bistro exterior −1.7 %, Sponza −1.1 %.
- Final (`m10_f152_final`, stock → fellow131): Sponza 13.715 → 6.766 ms (−50.7 %), Bistro exterior 6.754 → 4.451
  (−34.1 %), City Lab 2.954 → 2.070 (−29.9 %), Lights Lab 3.044 → 2.352 (−22.7 %), Foliage Lab 3.652 → 3.015
  (−17.5 %), Bistro interior 4.183 → 3.458 (−17.3 %), PBR Lab 2.558 → 2.293 (−10.4 %), Stress Lab 4.928 → 4.776
  (−3.1 %, p 0.07); Foliage Lab with one MultiMesh per type 10.750 → 5.018 ms (−53.3 %).
- Rejected: the same padding in SSR's roughness filter (`postfx/ssr_filter_padded`: exact, no gain).

Details: [report](docs/fellow_milestone10_report.md)

## Milestone 9 — the positional lights (2026-10-12/14)

- The omni and spot lights' fields read together, before their tests (`lights/fields_early`, 0045; exact): Bistro
  interior −3.1 %, Lights Lab −3.0 % in one process.
- Light tile culling (`lights/tile_cull`, 0049; exact, under autotune): per 8 × 8 tile, the lights whose sphere can
  reach the tile's geometry; the light loop visits half the lights (lavapipe, Lights Lab: 9.8-16.1 → 4.6-9.2 per
  pixel); Lights Lab −5.6 % between processes. It slows other scenes, so autotune switches it on per scene only where
  it measures faster.
- Stock's pipeline cache crashed on save at 2 GiB: a file over `frame/pipeline_cache_max_mb` (1024 MiB) is now
  replaced, and a cache that would overflow the checksum is not saved (0050).
- Final (`m9_f145_final`, stock → fellow127): Sponza 13.591 → 7.123 ms (−47.6 %), Bistro exterior 6.771 → 4.551
  (−32.8 %), City Lab 2.932 → 2.119 (−27.7 %), Lights Lab 3.026 → 2.472 (−18.3 %), Bistro interior 4.199 → 3.536
  (−15.8 %), Foliage Lab 3.602 → 3.128 (−13.2 %), PBR Lab 2.558 → 2.367 (−7.5 %), Stress Lab 4.940 → 4.831 (−2.2 %,
  n.s.). Against milestone 8: Lights Lab −8.0 %, PBR Lab +2.6 % (milestone 10 found build-to-build variation of about
  ±2 % there, with no step at any change).
- Rejected: the next light read while the current one is processed (0046, 2-11 % slower), the loop's fields from an
  80-byte copy (0047), 0048's experiments: the colour pass's main variants sit at 96 registers, a budget to fit in.

Details: [report](docs/fellow_milestone9_report.md)

## Milestone 8 — the opaque pass: what its time is spent on (2026-10-12/14)

- Soft shadow filter taps fetched four at a time, with stock's arithmetic (`shadows/batched_taps`, 0040; exact): in
  one process Bistro exterior −5.0 %, PBR Lab −5.0 %, Sponza −4.6 %, Foliage Lab −3.8 %, Bistro interior −3.6 %,
  Lights Lab −2.1 %, City Lab −0.9 % (n.s.).
- TAA velocities in shared memory (`postfx/taa_shared_velocity`) and SSIL's last frame without its unread full-size
  level (`postfx/ss_last_frame_direct`) (0044; exact): the TAA pass −0.006 to −0.033 ms; the frame −0.5 to −1.0 %
  where SSIL is on.
- Final (`m8_f125_final`, stock → fellow110): Sponza 13.67 → 6.92 ms (−49.3 %), Bistro exterior 6.15 → 4.93
  (−19.8 %), City Lab 2.45 → 2.03 (−17.1 %), Bistro interior 4.12 → 3.61 (−12.5 %), Lights Lab 2.98 → 2.68
  (−10.3 %), Foliage Lab in chunks 3.53 → 3.17 (−10.2 %), PBR Lab 2.55 → 2.42 (−4.9 %), Stress Lab 5.11 → 4.84
  (−5.3 %, within noise); Foliage Lab with one MultiMesh per type 10.24 → 4.97 ms (−51.5 %). Milestone 7's build
  against this one in one session: −3.1 % (City Lab) to −6.8 % (PBR Lab).
- Rejected (seven ideas, six records): register experiments (0037), light cluster tiles under 32 pixels (0038), a
  PCSS early-out after the blocker search (0039), batched SSAO/SSIL taps (0041), two cascades through one PCSS and a
  blocker search shared by pixel quads (0042), dropping the lights that cannot reach a pixel first (0043).

Details: [report](docs/fellow_milestone8_report.md)

## Milestone 7 — vegetation: MultiMesh instances culled one by one (2026-10-11/12)

- MultiMesh culling (`geometry/multimesh_culling`, 0034; exact, on from fellow93): every instance tested against
  every pass's view volume on the GPU (test, scan, compact; order preserved; indirect draws). Foliage Lab with one
  MultiMesh per type −52.9 % against stock (−21 % with milestone 6's defaults), in chunks −9.5 %. Pass groups that
  would draw fewer than 300 000 indices are drawn the stock way (`geometry/multimesh_cull_min_indices`); autotune
  keeps the faster way.
- Per-instance mesh LOD for culled MultiMeshes (`geometry/multimesh_instance_lod`, 0035, an option, off: it changes
  the image; Foliage Lab from above 33 dB on lavapipe, 39.9 dB on the RTX): −2.2 % with the bench's light meshes.
- Swaying vegetation (`geometry/multimesh_cull_vertex_motion`, 0036, an option, off): the node's extra cull margin
  taken as the bound of the vertex motion; Foliage Lab with wind, one MultiMesh per type, stock 10.68 ms → 6.31 ms
  (−40.9 %), against −3.2 % with the defaults.
- Final (`m7_f105_final`, stock → fellow95): Sponza 13.67 → 7.48 ms (−45.3 %), Bistro exterior 6.59 → 4.90
  (−25.6 %), City Lab 2.82 → 2.20 (−22.1 %), Bistro interior 4.19 → 3.91 (−6.6 %, p 0.07), Lights Lab 3.04 → 2.79
  (−8.2 %), PBR Lab 2.63 → 2.53 (−3.8 %), Foliage Lab in chunks 3.61 → 3.27 (−9.5 %), Foliage Lab with one MultiMesh
  per type 10.89 → 5.13 (−52.9 %), Stress Lab 5.00 → 4.94 (−1.3 %, within noise).

Details: [report](docs/fellow_milestone7_report.md)

## Milestone 6 — visually lossless options; dGPU only (2026-10-08/09)

- A second kind of option: changes to the image that measurements show to be invisible (≥ 50-55 dB against stock and
  almost no pixel above 2 levels), off by default. In one process: adaptive shading rate (`shading/adaptive_vrs`,
  0027, under autotune) Lights Lab −21.1 % (opaque pass 1.356 → 0.649 ms), PBR Lab −5.2 %, Bistro interior −2.8 %;
  temporal SSAO (`postfx/ssao_temporal`, 0028) −1.5 to −3.1 %; temporal SSIL (`postfx/ssil_temporal`, 0030) −1.0 to
  −1.5 % where SSIL is used; volumetric fog at half rate (`postfx/fog_half_rate`, 0031) Lights Lab −1.7 %.
- Together, against the defaults between processes: Lights Lab −24.9 %, Bistro interior −9.0 %, PBR Lab −7.0 %, the
  other three scenes −3.2 to −3.4 %.
- TAA direct output (`postfx/taa_direct_output`, 0033; exact, on from fellow91): the post-processing chain reads the
  TAA history texture instead of a copy; the TAA region −0.034 to −0.041 ms, the frame −0.5 to −1.2 %.
- Final (`m6_f94_final`, stock → fellow87, now with the NVIDIA GPU only): Sponza 13.48 → 7.37 ms (−45.3 %), Bistro
  exterior 6.54 → 4.87 (−25.6 %), City Lab 2.84 → 2.16 (−24.0 %, p 0.07), Bistro interior 4.17 → 3.86 (−7.5 %),
  Lights Lab 3.02 → 2.75 (−8.9 %), PBR Lab 2.56 → 2.52 (−1.5 %, within noise).
- Rejected: occlusion culling of the opaque pass (0026: exact, frame +0.1 to +5.6 %); the depth pre-pass with the
  simple elements first (0029); soft shadows with half their taps under TAA (0032, not merged: PBR Lab's penumbrae
  47 dB).

Details: [report](docs/fellow_milestone6_report.md)

## Milestone 5 — scene-dependent choices, persistent instance data (2026-10-07)

- Autotune (`autotune/enabled`, 0020): the render thread runs each scene-dependent exact optimization on and off in
  alternating blocks of frames and keeps the faster choice per scene; all evaluations together take at most 20 % of
  the frames (`autotune/max_duty_percent`).
- Persistent instance data (`cpu/persistent_instances`, 0022): per-surface entries kept between frames, rewritten
  only when they change; City Lab's render thread −13.5 %.
- Async compute on by default on NVIDIA GPUs (`frame/async_compute`, 0015), chosen per scene by autotune. Auto
  exposure's luminance reduction with two barriers per workgroup (`postfx/fast_luminance_reduce`, 0025): the pass
  0.106 → 0.060 ms, 0 mismatches in 44 298 789 texels.
- New defaults against milestone 4's (`m5_f73_defaults`): City Lab 2.396 → 2.299 ms (−4.1 %), draw-heavy City Lab
  −4.6 %, PBR Lab −4.0 %, Lights Lab −1.5 %, Bistro exterior −0.7 % (p 0.17), Bistro interior +0.2 % and Sponza
  +0.2 % (n.s.); with the luminance reduction, Bistro exterior −0.7 %, Bistro interior −0.8 %, Sponza −0.4 % more.
- Rejected: instance data buffers in system memory (0021: GPU +2.5 to +3.4 %), the TAA resolve in 16 × 16 groups
  (0023), SSAO/SSIL gathers by sample rotation (0024).

Details: [report](docs/fellow_milestone5_report.md)

## Milestone 4 — render-thread CPU (2026-10-06/07)

- New bench scene City Lab: about 19 000 MeshInstance3D nodes, 300 carts moving every frame, a sun with 4 cascades;
  CPU-bound in stock. In-process A/B tool (`--ab`, `tools/ab_inproc.py`).
- Render lists built by the render thread and worker tasks with stock's lists, keys, order and instance data
  (`cpu/parallel_*`, `cpu/batched_shadow_lists`, `cpu/compact_shadow_instances`, hot workers; 0016); draw lists
  recorded on several threads (`cpu/parallel_recording`, 0018); the end of the frame on other threads: parallel replay,
  present thread and submit thread (`frame/parallel_replay`, `frame/present_thread`, `frame/submit_thread`, 0017).
  `cpu/verify` 0 mismatches in every scene.
- Final (`m4_f61_*_perf`, stock → fellow59): City Lab draw-heavy 3.832 → 2.531 ms (−34.0 %, render thread −42.9 %),
  City Lab 2.777 → 2.321 (−16.4 %), Bistro exterior with the interior 6.335 → 5.051 (−20.3 %), Sponza 13.545 → 7.076
  (−47.8 %), Lights Lab 3.252 → 2.969 (−8.7 %), Bistro interior 4.295 → 4.070 (−5.2 %), PBR Lab 2.800 → 2.784
  (−0.6 %, noise). No scene slower than stock.
- Kept as options, off: the frame plan (`frame/replay_frame_plan`, 0019: −2.7 % in one process, −0.2 % between
  processes); async compute (costs about 3 % in City Lab); idle workers in UMWAIT (`cpu/hot_workers_wait`).

Details: [report](docs/fellow_milestone4_report.md)

## Milestone 3 — the light loop and the shadow filters (2026-10-01/02)

- Light clusters with logarithmic depth slices (`lights/cluster_depth_slices`, 0008): lights visited per pixel in
  Lights Lab 33.9 → 19.1; Lights Lab −0.27 ms (−7.9 %). The zero-attenuation skip (`lights/zero_attenuation_skip`,
  0008): Lights Lab opaque pass −0.38 ms; with both, 1.709 → 1.151 ms.
- Shadow min/max window pyramid v7, directional and positional (`shadows/directional_max_mip`,
  `shadows/positional_max_mip`, 0005): filters skip their taps where one fetch proves the result; Sponza −14 %, Bistro
  interior −3 %, Bistro exterior −1 %; its build 0.06 ms for a fully rewritten 4096² atlas.
- After the measured binary: blended fragments with alpha 0 skip their lighting (`shading/blended_alpha_zero_skip`,
  0010): Blend Lab transparent pass 0.417 → 0.275 ms (−34 %), frame 2.738 → 2.519 ms (−8.0 %); every FellowEngine
  scene-shader feature behind specialization constants (0012): the null test's Lights Lab opaque pass 1.506 ms against
  stock's 1.515 (was 1.847); the cluster pack pass with one workgroup per tile (`lights/cluster_pack_parallel`, 0014):
  Lights Lab −2.3 %, Bistro interior −1.0 %; async compute as an option, off (`frame/async_compute`, 0015: −0.9 to
  −2.1 %, render thread +0.15-0.76 ms).
- Final (`m3_final_perf`, fellow22): Sponza 13.547 → 7.201 ms (−46.8 %), Bistro exterior 5.625 → 4.973 (−11.6 %),
  Bistro interior 4.315 → 4.080 (−5.4 %), Lights Lab 3.238 → 3.018 (−6.8 %), PBR Lab 2.825 → 2.876 (+1.8 %). With
  fellow33 (`m3_f33_perf`): Sponza −47.4 %, Bistro exterior −11.5 %, Blend Lab −8.6 %, Lights Lab −5.7 %, Bistro
  interior −5.5 %, PBR Lab −0.5 % (within noise): no scene slower than stock.
- Bistro scene v2, the benchmark default from 2026-10-04: the exterior also loads the interior (stock 6.641 ms,
  fellow33 5.110 ms, −23.1 %). Fixed: headless `--import` crashed on exit (also in stock).
- Rejected: early submit and presenting from a second queue (0009); SSAO with shared-memory tiles (0011); TAA motion
  vectors of static geometry from the depth buffer (`postfx/taa_camera_motion_vectors`, 0013: not bit-identical,
  frame within noise).

Details: [report](docs/fellow_milestone3_report.md)

## Milestone 2 — shadow maps, shadow lookups, mesh clusters, the TAA regression (2026-10-01)

- Directional shadow static cache (`shadows/directional_cache`, 0004): Sponza shadow pass 3.40 → 0.28 ms, Bistro
  exterior 0.52 → 0.26 ms, render-thread CPU −42 %; VRAM +52 MB where a sun casts shadows.
- Shadow sampling skips for N·L = 0 pixels and an unblended cascade (`shadows/skip_*`, 0005): opaque pass −0.07 to
  −0.29 ms.
- Mesh clusters, frustum culling inside large surfaces (`geometry/mesh_clusters`, 0007): Sponza depth pre-pass −43 %,
  opaque pass −22 % (−1.2 ms GPU). The cluster build was moved off the loading path in fellow17 (Sponza 3.70 s
  against stock's 3.33 s).
- TAA v2 motion soften (0001 follow-up): milestone 1's foliage regression fixed; closer to the ground truth in 8/8
  motion sequences by PSNR and SSIM (+0.1 to +2.3 dB) and on fixed cameras in 4/4 scenes (LPIPS −19 to −24 %).
- Frame time at 1080p (`fellow-m2_perf`): Sponza 13.93 → 8.63 ms (−38.1 %), Bistro exterior 5.75 → 4.96 (−13.7 %),
  Bistro interior 4.56 → 4.41 (−3.3 %), PBR Lab 3.07 → 2.96 (−3.4 %); at 2560x1440 −30.3 %, −11.8 %, −5.3 % and
  −2.3 % (PBR Lab not significant). The null test (`rendering/fellow/enabled=false`) stays within noise.
- Optional look changes, off: the PCSS blend band and a parallel-light penumbra (opaque −0.18 to −0.40 ms with the
  band). Rejected: the max-only shadow pyramid v1 (no net gain); temporal SSAO (0006, parked on branch `fellow/ssao`).

Details: [report](docs/fellow_milestone2_report.md)

## Milestone 1 — temporal anti-aliasing and a GPU shallow-water prototype (2026-09-30)

- TAA resolve v2 (`postfx/taa_resolve_v2`, 0001): reverse-Z closest-depth dilation, dilated-velocity reprojection, a
  YCoCg variance clip that does not collapse under motion. Closer to an accumulated ground truth on fixed cameras in
  4/4 scenes (LPIPS −19 to −25 %) and in 7 of 8 motion sequences (PSNR +0.3 to +1.8 dB).
- TAA history ping-pong (`postfx/taa_history_pingpong`, 0002): two fewer full-screen copies; the TAA stage 14-22 %
  faster (0.04-0.12 ms) at identical output. With v2, the TAA stage is 3-15 % cheaper than stock in all 8
  scene/resolution configurations; the whole frame is unchanged within noise.
- `FellowShallowWater3D` (module `fellow_fluid`, 0003, opt-in): a GPU shallow-water prototype, a 512² grid in 0.21 ms
  (1024² in 0.75-0.79 ms), mass conserving against a NumPy reference, no readback.
- Benchmark suite, renderer audit (`docs/fellow_renderer_audit.md`), ground truth from 2×2 SSAA × 8× MSAA × jitter.
- One measured regression: more shimmer on alpha-tested grass and fence during a lateral strafe (motion error +6 %,
  flicker +5 %, PSNR −0.4 dB); fixed in milestone 2.

Details: [report](docs/fellow_milestone1_report.md)
