# 0606 — skin's subsurface scattering at its real size; the ears' transmittance mask

Status: **KEEP** (`shading/sss_real_size`, off, every frame; on in the showcase; the showcase's transmittance mask in
its texture's alpha) · Branch `fellow/geometry` · Code: `servers/rendering/fellow_settings.{h,cpp}`,
`servers/rendering/renderer_rd/effects/ss_effects.{h,cpp}`,
`servers/rendering/renderer_rd/shaders/effects/subsurface_scattering.glsl`, `showcase/scripts/fellow_person.gd`,
`showcase/project.godot` · Check: an albedo edge measured at two distances; a showcase person; the suite's `sss_skin`
(base and `sss_real_size`).

## Problem

After milestones 446 and 447, the third giveaway of the showcase's people close up was their skin: smooth, waxy, and
orange in its shadows.

**The scattering's size.** Godot's subsurface scattering is Jimenez's separable screen-space blur with a precomputed
skin kernel. That kernel's offsets are millimetres: its profile (d'Eon's) was computed in mm, out to 2 or 3. Godot does
not scale them to millimetres. Its step is `mix(subsurface_scattering_scale, unit_size / depth,
subsurface_scattering_depth_scale)` times the material's strength, a share of the screen with a weight of 0.01 for depth
by default. So the blur is nearly the same number of pixels whatever the distance. It also takes the diffuse light times
the albedo, so the skin's texture is blurred with the light.

Measured on a plane with a sharp white/black albedo edge, skin mode, head-on light, 1024 × 1024, the spread (standard
deviation) of the edge's line-spread function in millimetres on the plane:

| | distance | red | green | blue |
|---|---:|---:|---:|---:|
| the kernel at real size (its weights) | | 0.394 | 0.182 | 0.123 |
| stock, strength 0.35 (the showcase's) | 0.25 m | 1.162 | 0.537 | 0.378 |
| | 0.8 m | 1.804 | 0.844 | 0.582 |
| stock, strength 1 | 0.25 m | 3.094 | 1.533 | 1.083 |
| | 0.8 m | 5.144 | 2.374 | 1.688 |

At the showcase's setting, skin was blurred 3 to 5 times wider than the kernel's real size, and wider still farther
away.

**The orange.** Decision 0385 gave the skin transmittance for light through the ears: an orange colour, a depth of
0.25 m, and a mask, `skin_transmittance.png`, non-zero on 0.5 % of the texture. In skin mode Godot's transmittance takes
only the alpha of `SSS_TRANSMITTANCE_COLOR`, because its colour is the skin profile's. The mask is a grey image, so its
alpha was 1 everywhere and the whole face transmitted. Godot measures the thickness light passes through from the
shadow map, so the 2-4 cm of air between the nose and the cheek it shadows counted as skin. With a depth of 0.25 m,
every shadow on the face glowed orange, and the wide blur spread the orange over the face.

## Change

* **`rendering/fellow/shading/sss_real_size`** (off, read every frame): the kernel at its real size. Its offsets become
  millimetres on the surface at each pixel's depth: 0.001 times the projection's NDC per metre at that depth, halved
  into UV units, and times the screen's aspect for the vertical pass. These are multiplied by the material's strength,
  so 1 is skin. The project settings' scale and depth scale are not used with it.
* **The showcase** turns it on and gives skin a strength of 1 with it (`FellowPerson.SKIN_SSS_REAL_SIZE`; 0.35 without).
* **The ears' mask in alpha:** the showcase builds the transmittance texture at load with the mask in its alpha
  (`FellowPerson.transmittance_in_alpha`), so only the ears transmit, as decision 0385 meant.

## Measurements

**The edge at real size** (strength 1):

| distance | red | green | blue |
|---:|---:|---:|---:|
| 0.25 m (0.131 mm a pixel) | 0.378 | 0.176 | 0.122 |
| 0.8 m (0.419 mm a pixel) | 0.405 | 0.195 | 0.149 |

That is the kernel's own spread within 4 % at 0.25 m; at 0.8 m the pixels are as wide as the kernel and add their own.
The blur no longer depends on the distance.

**A showcase person** (Aldo close up, the sun from the front left). The mask fix changes 10 178 pixels (1.7 % of the
picture, the face's shadows) by more than 8 levels of redness. There, red falls from 112 to 98 levels while green and
blue stay (70 and 55): redness (red less the mean of green and blue) goes from 50 to 36. From behind, the ears' rims
still glow. At real size the skin keeps its detail: the Laplacian's variance is 11 % higher on the forehead and 45 %
higher on the cheek.

**The suite's `sss_skin`** (head-sized spheres with stripes 4 mm apart): the near sphere's stripes keep 38 % more
contrast at real size (a high-pass standard deviation of 10.9 levels against 7.9).

**Cost.** None: the same samples, at other offsets. The mask's texture is made once at load: 1024 × 1024 LA8 with its
levels, 2.8 MB.

The suite, in two parts of 85 and 48 minutes: 324 of 325 scenes identical to their goldens (the new `sss_skin`, in
`base` and in `sss_real_size`, among them) and `gi_cover` 1 level off in 0.08 % of its pixels (SDFGI's known variation);
every release picture identical to the editor build's; no errors. No other picture changed: the setting is off by
default, and the push constant's new field changes the step only when it is on.

## Decision

KEEP: an option, off by default (stock's scale stays for projects tuned to it); on in the showcase. The mask fix is the
showcase's own.

Not done here: scattering only the light and applying the albedo after the blur (Unreal's way). Godot blurs the light
times the albedo. At real size the blur is small enough that the texture keeps its detail, as measured above.

