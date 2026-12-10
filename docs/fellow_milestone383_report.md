# FellowEngine — milestone 383 report (where Mobile and Compatibility stand; instance ranges fall back)

Status: **FINAL** (2026-12-10). Branch `fellow/geometry`. Decision 0540. The cloud container; no GPU.

## What

### The three renderers measured

`regression.py renderers` rendered the 43 regression scenes on Mobile (full precision) and Compatibility, each
compared with Forward+'s golden (the mean difference over the channels, lavapipe and llvmpipe, 512x288).

* **Mobile.**
  * 35 scenes are within 2.2 levels of Forward+, with at most 144 pixels more than 16 levels off. That includes every
    FellowEngine feature milestones 364-382 brought to Mobile: wind, weather on surfaces, smoke and fire, rainbows, sky
    and clouds, post effects, auto exposure, strand hair.
  * The 8 farther ones are features stock Godot gives Forward+ alone:

    | scene | mean difference (levels) |
    |---|---|
    | `sun_shafts` | 25.2 |
    | `sun_gi` | 22.4 |
    | `ies_gi` | 17.0 |
    | `gi_cover` | 15.9 |
    | `materials` | 13.2 |
    | `ies_fog` | 9.0 |
    | `screen_light` | 5.4 |
    | `weather_gi` | 3.4 |

    `sun_shafts` and `ies_fog` show the volumetric fog, the four GI scenes SDFGI and VoxelGI, and `materials` SSR,
    SSAO, SSIL and the volumetric fog.
* **Compatibility** differs from Forward+ in almost every scene: 9 to 101 levels, in large part from its tone mapping
  and lighting, both stock's. Its FellowEngine gaps are the ones already known:
  * the rain's wet surfaces and its rainbow;
  * the gas volumes;
  * the IES profiles.

### The instance ranges

The survey's scenes have no terrain foliage and no `FellowHLOD3D`, but the terrain check did. FellowEngine's Forward+
applies a MultiMesh instance's range on the GPU (decision 0122). Mobile and Compatibility draw every instance:
* the terrain's foliage impostors were drawn near the camera too, over the meshes;
* an HLOD's instanced proxies were drawn there as well, on top of the originals.

The nodes now ask `Fellow::instance_ranges()`, which is false on those renderers, and fall back:
* the terrain makes no impostors there, and ends each foliage cell whole by Godot's visibility range;
* the HLOD merges every mesh there, with a configuration warning.

## Checks

* **The node check** (a 64-box HLOD and a terrain with a foliage impostor, after 60 frames):

  | renderer | instanced proxies | merged proxies | impostor instances |
  |---|---|---|---|
  | Forward+ | 1 | 0 | 2 720 |
  | headless | 1 | 0 | 2 720 |
  | Mobile | 1 → 0 | 0 → 1 | 2 720 → 0 |
  | Compatibility | 1 → 0 | 0 → 1 | 2 720 → 0 |

  `fellow_agent.py check` reports the HLOD's warning on Mobile and not on Forward+.
* **The whole suite passes** (90 scenes, 89 identical, `base/gi_cover` 1 level off in 0.08 % of its pixels, within its
  known tolerance; 21 minutes).

## Next

* A GPU culling pass for MultiMeshes on Mobile, as Forward+ has (decision 0034). It would bring the instance ranges,
  fades, the terrain's grass blades and the HLOD's instanced proxies there.
* Volumetric fog on Mobile: the largest gap left in the survey. It is stock Forward+'s, so it would be a port.
