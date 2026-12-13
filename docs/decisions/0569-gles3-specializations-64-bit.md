# 0569 — the Compatibility renderer's specializations as 64-bit constants (MSVC)

Status: **KEEP** · Branch `fellow/geometry` · Code: `gles3_builders.py` (the generated GLES3 shader headers),
`tests/python_build/fixtures/gles3/vertex_fragment.out` (its fixture) · Found on the RTX (milestone 412, jobs
m412b-m412g).

## Problem

Milestones 391-411 added FellowEngine's Compatibility features, each a specialization of the scene shader, and checked
them on Mesa's llvmpipe in the cloud: Linux, built with GCC. Milestone 412 ran the regression suite's Compatibility
groups for the first time on a real GPU: the laptop's RTX 5070 Ti, NVIDIA's OpenGL 3.3 driver, a Windows build made with
MSVC. No shader failed and most pictures matched the cloud's within a level or two. These did not:

| group / scene | RTX against the cloud |
|---|---:|
| `compatibility_projectors/ies_lights` | 59.6 levels (darker) |
| `compatibility_area_textures/screen_light` | 59.1 |
| `compatibility_fog/sun_shafts` | 56.4 |
| `compatibility_all/soft_lights` | 46.0 |
| `compatibility_all/lights`, `compatibility_probe_ambient/lights` | 33.2 |
| `compatibility_fog/ies_fog` | 29.7 |
| `compatibility_light_function/sun_function` | 23.6 |
| `compatibility_projectors/light_function` | 21.4 |
| `compatibility_decals/decals` | 3.9 |

Fifteen pictures with the `_units` groups' twins. In those pictures:
* a light function was missing; a red light function at full strength, set while the game ran, changed nothing;
* area lights were white;
* decals were missing;
* the fog was over the sky but not over the objects.

Four debug builds on the laptop narrowed it down. On the RTX, as on llvmpipe:
* the arrays were made and copied correctly, every mip level;
* the light function's parameters were in the weather block on the GPU;
* the draws asked for the light function's specialization.

The cause was the generated headers. `gles3_builders.py` wrote each shader's specializations as an unscoped enum without
a fixed type (`FELLOW_LIGHT_FUNCTION = 8589934592`):
* **GCC** gives such an enum a 64-bit type.
* **MSVC** makes it an `int` and truncates larger values (warning C4309, in every Windows build's log since the scene
  shader passed 31 specializations in milestone 399):
  * `FELLOW_AREA_TEXTURES` (bit 32), `FELLOW_LIGHT_FUNCTION`, `FELLOW_LIGHT_ACCUM`, `FELLOW_DECALS`,
    `FELLOW_LINEAR_OUTPUT` and `FELLOW_VOLUMETRIC_FOG` (bit 37) were 0 on Windows;
  * `FELLOW_PROJECTORS` (bit 31) was `INT_MIN`. Sign-extended into the `uint64_t` mask, it set every higher bit, so a
    draw with projectors also compiled every later feature's code, wanted or not. `compatibility_all/ies_lights` matched
    Forward+ by that accident, and `compatibility_projectors/ies_lights` went dark: the linear-output code of
    reflection probes' passes, on in the opaque pass.

Stock Godot's shaders have fewer than 31 specializations and never met it.

## Change

The builder writes each specialization as a `static constexpr uint64_t` with a `ULL` literal, not an enum member: the
same names and values, 64-bit on every compiler. No code names the `Specializations` type. An enum fixed to `uint64_t`
was tried first: it compiled, but GCC then warns (`-Wenum-conversion`) in stock's `condition ? SPEC : 0`, eleven times.

The fixture of `tests/python_build/validate_builders.py` is written again to match.

## Measurements

* The cloud (GCC, llvmpipe): the 79 Compatibility scenes identical before and after. GCC's enum was 64-bit already.
* The RTX (MSVC, NVIDIA), the regression suite's 79 Compatibility pictures against the cloud's (mean levels):

  | | before (m412b) | after (m412h) |
  |---|---:|---:|
  | worst picture | 59.6 | **1.81** |
  | within 0.5 levels | 47 | 66 |
  | within 2 levels | 64 | **79** |

  The 15 pictures above, now 0.07-1.81 levels from the cloud's. The rest is the GPU's own rasterization and rounding:
  Forward+'s 51 base pictures on the RTX are 0.29 levels on average from lavapipe's goldens (2.6 at most). No errors.
* The whole suite in the cloud: 180 scenes, 179 identical to their goldens and `gi_cover` 1 level off in 0.08 % of its
  pixels (SDFGI's known variation); the release template's pictures identical to the editor build's; no errors; 65
  minutes.

## Decision

KEEP. Every Windows build since milestone 399 (bit 31, the projectors) and 400 (bit 32, area textures) drew those
options wrongly. Nothing had looked at Compatibility on Windows since.
