# FellowEngine's image regression suite

`regression.py` renders the scenes of `project/` — one per group of FellowEngine's features — from their cameras with
`tools/fellow_agent` (a fixed frame rate and random seed: the same picture every run of a build on one machine) and
checks each one:

* against its **golden image** (`goldens/<group>/<scene>.png`, rendered by an editor build on lavapipe);
* for **errors** while it rendered (any `ERROR` fails the scene);
* with `--template`, the **release template's picture against the editor build's**: debug builds check what release
  builds do not, and the other way round (milestone 51 found the editor drawing no positional lights since milestone
  10, because every measurement had run release templates);
* for groups with `same_as`, **against another group** (`stock`, FellowEngine off, against `base`: its default
  options are exact, so scenes of stock features render the same either way).

```
xvfb-run -a python tools/fellow_regression/regression.py run --godot bin/godot.linuxbsd.editor.x86_64 \
    --template bin/godot.linuxbsd.template_release.x86_64          # everything
python tools/fellow_regression/regression.py run --godot ... --only base/water,rt      # some
python tools/fellow_regression/regression.py bless --godot ...                          # new goldens (look at them first)
python tools/fellow_regression/regression.py bless --godot ... --goldens DIR            # another GPU or driver:
python tools/fellow_regression/regression.py run --godot ... --goldens DIR              #   goldens of its own, then runs against them
```

`far` (milestone 103) renders each scene where it is and again moved far from the origin — instanced under a node at
`--offset` (100 km by default), its camera with it — and compares the two pictures of one build: what single
precision loses far out, and what a double-precision build (`precision=double`) keeps. No goldens; `--tolerance`
makes a far picture outside it fail; `--importer <editor build>` imports the project first when `--godot` is a release
template.

```
python tools/fellow_regression/regression.py far --godot bin/godot.linuxbsd.template_release.double.x86_64 \
    --importer bin/godot.linuxbsd.editor.x86_64 --offset 100000,0,100000 [--only base/water]
```

`renderers` (milestone 369) draws the base group's scenes with the Mobile and Compatibility renderers (each chosen in
the project's settings), fails on their engine errors — except the renderer's own limits that `suite.json`'s
`renderer_known_errors` lists for a scene, which are counted and reported — and writes `renderers_sheet.png`, each
scene's Forward+ golden beside its other renderers' pictures. It has no goldens, since the renderers draw differently:
look at the sheet. Mobile runs in full precision unless `--half-precision` is given: lavapipe's half precision loses the
sun in some materials (decision 0524). The 43 scenes on both renderers take about an hour on the cloud's two CPUs.

```
python tools/fellow_regression/regression.py renderers --godot bin/godot.linuxbsd.editor.x86_64 \
    [--renderers mobile,gl_compatibility] [--only meadow,lights] [--half-precision]
```

It prints a JSON report (and writes `report.json` with the pictures in `--out`) and exits 0, 1 (a check failed) or 2
(it could not run). With `--template` each group's copy of the project is imported by the editor build first, as a
game's project is before it runs on a template. On the cloud's two CPUs a run takes about 4 minutes, 9 with
`--template`.

| group | settings (`suite.json`) | scenes |
|---|---|---|
| `base` | the defaults | `lights` (omni and spot lights with shadows, a decal, a reflection probe), `shadows` (cascades over a 90 m street of casters), `materials` (SSR, SSAO, SSIL, glow, volumetric fog, metal, emission, glass), `water` (FFT ocean), `rain` (drops, wet ground, puddles, a roof's shelter, a rainbow), `snow` (snow cover, a tracker), `snow_patches` (thin snow in patches and hoarfrost on dark stone under a roof, milestone 391), `ripples` (a puddle close up in full rain, milestone 393), `snow_tracks` (a tracker walked through deep snow and a stamped groove, milestone 394), `lightning` (a night storm's flash), `fire` (a gas volume burning), `geometry` (a FellowHLOD3D town, a MultiMesh of 4000, a large subdivided ground), `instances` (the same without the FellowHLOD3D), `terrain` (a FellowTerrain3D: five levels of detail, four layers, triplanar, height blend), `terrain_holes` (the same with holes cut by a brush and stamped, milestone 64), `terrain_vt` (the same drawn from its virtual texture, milestone 70), `terrain_albedo` (a terrain beside a plane of its colour, milestone 396), and `crowd`, `traversal`, `cloth`, `destruction`, `climb`, `ledge_corners`, `face`, `cape`, `vehicle`, `vehicle_damage`, `structure` (characters, cloth, destruction, faces, vehicles: milestones 72-110; `vehicle_damage`: a parked car hit four times, its front dented, a wheel bent, its bumper hanging, its mirror off), `interiors` (milestone 188: FellowInteriorMaterial3D's rooms behind a wall's windows, half their lamps lit, and a block's grid of rooms), `weathering` (milestone 190: FellowWeathering3D on a two-storey house — streaks under its sills, balcony and cornice, damp at its foot — and a crate outside its layers), `pos_cache` (milestone 231: an omni light with a cube shadow, one with paraboloids and a spot light over static casters, a ball circling between them every frame, a pillar hidden and a crate moved), `gi_cover` (milestone 295: four folded curtains under FellowGICover3Ds between the columns of a gallery open to the sun, SDFGI on; the scene checks each cover's mask covers its curtain's 58 % of the box), `soft_lights` (milestone 301: two omni lights — paraboloids and a cube — and a spot light, all with a size, their soft shadows over boxes, a table, a ball and a wall; milestone 304: a glossy ball, a clearcoat ball and a soft-shadowed sun of 2.5 degrees), `spot_shadows` (milestone 308: a hard spot light over a fence of 3 cm slats, a lattice of 2 cm bars and thin poles, a ball circling), `impostors` (milestone 384: a terrain's foliage, small boxes, handing over to a stand-in impostor quad at 18 m, dithered, the quads shrinking out before the 45 m range), `blades` (milestone 385: a terrain's grass drawn as blades by the strand rasterizer within 12 m, as its 0.3 m boxes beyond), `decals` (milestone 403: decals with albedo, normal, ORM and emission textures, fades, a sorting offset and a cull mask) |
| `stock` | `rendering/fellow/enabled=false` | `lights`, `shadows`, `materials`, `instances`, `pos_cache` — stock features only, which must match `base` exactly (a FellowHLOD3D builds merged proxies with FellowEngine off, instanced ones with it on) |
| `stock_soft` | `rendering/fellow/enabled=false` | `soft_lights` — stock's sized lights, whose highlights and diffuse decisions 0453 and 0456 change by default |
| `sphere_off` | `lights/sphere_light_specular`, `lights/sphere_light_diffuse`, `shadows/positional_receiver_plane` off | `soft_lights` — must match `stock_soft` exactly: FellowEngine's other default options leave stock's sized lights (their soft shadows, their highlights) alone |
| `sun_disk` | `lights/sun_disk_specular` on | `soft_lights` — the sun's highlight as its disk's (decision 0455, off by default) |
| `vsm_local` | `shadows/virtual/local_lights` on | `spot_shadows`, `pos_cache`, `soft_lights` — spot and omni lights' shadows through their virtual maps (decisions 0459-0461, off by default): sharp; the moving ball's pages drawn again, `pos_cache`'s hidden pillar and moved crate taken out of the pages, its omni lights through their cubes' six maps; `soft_lights`' sized lights soft through the pages |
| `contact_local` | `post/contact_shadows/local_lights` on | `lights`, `soft_lights`, `spot_shadows` — omni and spot lights' contact shadows (decision 0464, off by default): their casters' feet darkened where the shadow maps' bias leaves light |
| `post` | atmosphere, clouds, bloom, light shafts, vignette, local exposure | `sky` |
| `rt` | ray-traced AO, sun shadows, reflections, GI (lavapipe has `VK_KHR_ray_query`) | `raytracing` |
| `sdfgi_gather` | SDFGI's light gathered per screen probe (`sdfgi/screen_gather`, decision 0308) | `weather_gi`, `gi_cover` (the gather's rays past the covers' cloth) |
| `pos_cache_off`, `pos_cache_on`, `pos_cache_rebuild` | casters static after 4 frames (a capture is 40); the positional shadow cache off, on, made again at every draw | `pos_cache` — `_on` and `_rebuild` must match `_off` exactly (decision 0373) |
| `pos_budget_all`, `pos_budget` | the positional shadows' update budget at 3 (the scene's lights: all drawn) and at 1 (one a render, the others lagging) | `pos_cache` — `_all` must match `base` exactly; `pos_budget` has its own golden (decision 0380) |
| `mobile` | the Mobile renderer, in full precision (`debug/mobile_full_precision`: lavapipe's half precision loses the sun in some materials, decision 0524) | `meadow` (the wind's plants, decision 0521), `lights`, `materials`, `water`, `light_function` (milestone 371, decision 0528), `rain`, `snow`, `weathering` (the weather on surfaces, milestone 373, decision 0530), `fire` (the gas volumes, milestone 375, decision 0532), `hair_strands` (milestone 382, decision 0539), `geometry` and `impostors` (MultiMesh instance ranges in the vertex shader, milestone 384, decision 0541), `blades` (the terrain's grass blades, milestone 385, decision 0542) |
| `mobile_fog` | the Mobile renderer, full precision, `post/volumetric_fog/mobile` on | `sun_shafts`, `materials`, `ies_fog` — the environment's volumetric fog on Mobile (milestone 388, decision 0545; milestone 389, decision 0546: the IES lights' cones in it) |
| `compatibility` | the Compatibility renderer (OpenGL: llvmpipe) | `meadow` (the wind's plants and trampling, decisions 0522, 0525), `lights`, `materials` (milestone 371), `geometry` and `impostors` (MultiMesh instance ranges in the vertex shader, milestone 386, decision 0543), `wind_textured` (plants in the wind with five textures, milestone 390), `rain` and `snow_patches` (the weather on surfaces, milestone 391, decision 0548), `ripples` (milestone 393), `snow_tracks` (milestone 394), `terrain` and `terrain_holes` (the material's layer textures, milestone 392), `terrain_albedo` (milestone 396), `interiors` (milestone 397) |
| `compatibility_units` | the Compatibility renderer with a web browser's or a phone's texture units (`rendering/fellow/debug/gl_texture_units` 16), the same pictures as `compatibility`'s | `meadow`, `lights`, `materials`, `geometry`, `wind_textured`, `rain`, `snow_patches`, `ripples`, `snow_tracks`, `impostors`, `terrain`, `terrain_holes`, `terrain_albedo`, `interiors` (milestone 390, decision 0547; the terrains from milestone 392, decision 0549) |
| `compatibility_linear` | the Compatibility renderer with `rendering/fellow/lights/compatibility_linear_sum` (its first shadowed light summed with the base pass in linear light) and (milestone 398) `rendering/fellow/shading/compatibility_default_material` | `meadow`, `materials`, `rain`, `snow_patches`, `snow_tracks`, `spot_shadows` (milestone 395, decision 0552), `terrain`, `impostors` (milestone 396), `interiors` (milestone 397), `shadows`, `geometry`, `lightning` (milestone 398) |
| `compatibility_projectors` | the Compatibility renderer with `compatibility_linear`'s settings and `rendering/fellow/lights/compatibility_projectors` (omni and spot lights' projectors from a texture array) | `ies_lights`, `light_function` (milestone 399, decision 0556) |
| `compatibility_projectors_units` | `compatibility_projectors` at 16 texture units (`rendering/fellow/debug/gl_texture_units`), the same pictures | `ies_lights`, `light_function` (milestone 399) |
| `compatibility_area_textures` | the Compatibility renderer with `compatibility_linear`'s settings and `rendering/fellow/lights/compatibility_area_textures` (AreaLight3D's textures from a texture array with blurred mip levels) | `screen_light` (milestone 400, decision 0557) |
| `compatibility_area_textures_units` | `compatibility_area_textures` at 16 texture units (`rendering/fellow/debug/gl_texture_units`), the same picture | `screen_light` (milestone 400) |
| `compatibility_light_function` | the Compatibility renderer with `compatibility_linear`'s settings and `rendering/fellow/lights/compatibility_light_function` (a directional light's FellowLightFunction3D) | `sun_function` (milestone 401, decision 0558) |
| `compatibility_light_function_units` | `compatibility_light_function` at 16 texture units (`rendering/fellow/debug/gl_texture_units`), the same picture | `sun_function` (milestone 401) |
| `compatibility_all` | the Compatibility renderer with every option that brings it to Forward+'s picture (`compatibility_linear`'s, the projectors, area textures and light function, `rendering/fellow/lights/compatibility_linear_sum_all`: every light of the opaque pass summed in linear light; milestone 403: `rendering/fellow/shading/compatibility_decals`) | `lights`, `soft_lights`, `spot_shadows`, `ies_lights`, `materials`, `shadows` (milestone 402, decision 0559) |
| `compatibility_decals` | the Compatibility renderer with `compatibility_linear`'s settings and `rendering/fellow/shading/compatibility_decals` (decals, paired with the meshes they touch, drawn as the Mobile renderer draws them) | `decals`, `lights`, `light_function` (milestone 403, decision 0560) |
| `compatibility_decals_units` | `compatibility_decals` at 16 texture units (`rendering/fellow/debug/gl_texture_units`), the same pictures | `decals`, `lights`, `light_function` (milestone 403) |

Pictures are 512 × 288, not a quarter of 1080p: at widths like 480, 960 and 1920 stock leaves the last column of
SSAO's and SSIL's output unwritten (decision 0067; FellowEngine writes it), so stock's frame is not defined there and
`stock` could not match `base`.

**Exact.** The default tolerance passes only identical pictures, and on lavapipe every scene renders the same every
run. The rain scene has no splashes: they are GPU sub-emitter particles (stock Godot's), emitted through an atomic
counter in an order that changes between runs on lavapipe's threads (two runs: 20 of 147 456 pixels more than 8 levels
apart; none without splashes). A scene that cannot be exact gets its own tolerance in `suite.json`
(`scene_tolerance`): `gi_cover` 1 level (milestone 295: about one run in five draws it 1 level off in up to 1 % of its
pixels — a pass whose result depends on the order lavapipe's threads run it, the scene without covers too, likely
SDFGI's voxelization storing the albedo of a cell the curtains share with their columns from whichever fragment comes
last: with the curtains in the stone's colour 12 of 12 runs are the same).

**When a check fails**: look at the picture against the golden (`fellow_agent.py compare` writes a difference image).
A change you meant gets new goldens (`bless`, then look at them and commit them with the change and why); one you did
not is a regression. Goldens are lavapipe's (Mesa 25.2, LLVM 20): another Mesa renders slightly differently — use
`--tolerance max_diff,share_over` there, or bless goldens of its own with `--goldens` (not committed).

**Adding a scene**: a `.tscn` in `project/scenes/` with a `Camera3D` (and its own light and environment: the capture
adds none), built the same every run (scripts seed their random numbers; particles with `use_fixed_seed`), its name
in a group of `suite.json`; then `bless --only group/scene`, look at the picture, commit it. Keep it cheap: lavapipe
draws a few million triangles a second.

**Under Vulkan's validation** (milestone 142, decision 0267: after changes to passes, barriers or textures' formats):
run the suite with the Khronos validation layer's core and synchronization validation, the messages through Godot's
own callback (`--gpu-validation`), and look for them in each scene's `engine.log`:

```
mkdir -p /tmp/syncval && printf '%s\n' 'khronos_validation.validate_core = true' 'khronos_validation.validate_sync = true' \
  'khronos_validation.enables = VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT' \
  'khronos_validation.report_flags = error,warn' 'khronos_validation.debug_action = VK_DBG_LAYER_ACTION_CALLBACK' \
  > /tmp/syncval/vk_layer_settings.txt
FELLOW_GODOT_ARGS=--gpu-validation VK_LAYER_SETTINGS_PATH=/tmp/syncval xvfb-run -a python3 tools/fellow_regression/regression.py run --godot <editor build> --out <dir>
grep -rho "VUID-[A-Za-z0-9_-]*\|SYNC-HAZARD-[A-Z_-]*" <dir> --include=engine.log | sort | uniq -c
```

The pictures are the same as without it. Expected: nothing but `VUID-VkShaderModuleCreateInfo-pCode-08739` (the
layer of Ubuntu 24.04 cannot parse the ray-traced scenes' ray-query SPIR-V). The bench's labs the same way: the same
`VK_LAYER_SETTINGS_PATH` and `--gpu-validation` on a FellowBench run on lavapipe (`benchmarks/tools/lavapipe/`; the
milestone swept Slice Lab with ray-traced GI and the sky's atmosphere and clouds, Rain, Water, Fire and Lights Lab).

**With the Vulkan driver's record of its queue operations** (milestone 146, decision 0270: after changes to
submissions, semaphores, fences, the present or submit threads, the transfer workers): `run --sync-log` turns on
`rendering/fellow/debug/sync_log` in every group — each semaphore wait is checked against the signals submitted before
it, each fence wait against the submissions, on every queue in the order the driver made them; what it finds is printed
as an engine error, so the scene fails (the pictures are the same). On a GPU (the laptop's jobs) the same setting on a
FellowBench run, with `debug/late_fence_report_s` (on by default) reporting any frame fence 2 s late.
