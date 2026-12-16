# FellowEngine — milestone 448 report (skin's scattering at its real size)

Status: **FINAL** (2026-12-16). Branch `fellow/geometry`. Decision 0606. The cloud container; no GPU.

## What

The third giveaway of the showcase's people close up: skin smooth, waxy, and orange in its shadows. Two causes.

**The scattering's size.** Godot's subsurface scattering blurs with Jimenez's skin kernel, whose offsets are
millimetres. Godot scales them by a share of the screen instead, nearly the same number of pixels at any distance. On a
sharp albedo edge, red spread 1.16 mm at 0.25 m and 1.80 mm at 0.8 m at the showcase's strength. The kernel's own spread
is 0.39 mm. The blur takes the light times the albedo, so the skin's texture was smoothed with it.

**The orange.** The ears' transmittance (decision 0385) has a grey mask. In skin mode Godot reads only the mask's alpha,
which was 1 everywhere, so the whole face transmitted. Because thickness comes from the shadow map, the air between the
nose and the cheek it shadows counted as skin, and every shadow glowed orange.

**The change (decision 0606):**
* `rendering/fellow/shading/sss_real_size` (off): the kernel in millimetres on the surface at each pixel's depth, times
  the material's strength (1 is skin);
* the showcase turns it on, with skin at strength 1;
* the showcase's ear mask goes in its texture's alpha.

## Measurements

**The edge**, red's spread in millimetres on the plane:

| | 0.25 m | 0.8 m |
|---|---:|---:|
| stock, strength 0.35 | 1.16 | 1.80 |
| stock, strength 1 | 3.09 | 5.14 |
| real size, strength 1 | **0.38** | **0.41** |
| the kernel's own | 0.39 | 0.39 |

**A showcase person close up:**
* The face's shadows (1.7 % of the picture) lose their orange: red 112 → 98 levels, green and blue unchanged. From
  behind, the ears still glow.
* At real size the skin keeps its detail: +11 % on the forehead, +45 % on the cheek (the Laplacian's variance).

**Cost:** none when drawing; the ear mask's texture, 2.8 MB once.

**The suite**, in two parts of 85 and 48 minutes: 324 of 325 scenes identical to their goldens and `gi_cover` 1 level
off in 0.08 % of its pixels (SDFGI's known variation); every release picture identical to the editor build's; no errors.

## Next

Milestones 446-448 removed the three giveaways of the people close up: the plastic hotspot, the broken brows and the
waxy, orange skin. What remains is the content itself: mid-poly bodies and MakeHuman's skin textures, far from
scanned faces. In the engine, the next visible gaps (`fellow_aaa_assessment_m445.md`) are geometric density and the
first start on a new machine, both questions of a GPU's time.
