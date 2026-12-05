# 0467 — IES light profiles: a luminaire's photometry as an omni or spot light's projector

Status: **KEEP** (resources a scene uses or not: `FellowIESProfile`, `FellowIESTexture`; a light's projector without its
shadow under `rendering/fellow/enabled`) · Branch `fellow/geometry` · Code: `modules/fellow_world/fellow_ies_profile.*`
(the LM-63 reader, the `.ies` loader, the texture's bake), `storage_rd/light_storage.cpp` (a projector's matrix without
the shadow's) · Check: `benchmarks/tools/ies/` (`make_profiles.py`, `layout_check.py`, `ies_check.gd`) on lavapipe against the profiles'
own intensities; the regression suite's new scene `ies_lights`

## Problem

Architectural lighting is specified by its luminaires' photometry: manufacturers publish each luminaire's light
distribution as an IESNA LM-63 file (`.ies`), and lighting artists light a room with them — a downlight's scallops on
the wall beside it, a wall-washer's even throw, a track spot's beam and its halo. Unreal Engine (and Unity, Blender,
V-Ray, every architectural renderer) gives a point or spot light an IES profile. FellowEngine's lights had none: an omni
light shines the same in every direction, a spot light's cone falls off by one exponent. After milestones 308-314
on the local lights' shadows, their light's shape.

Godot has the means: an omni or spot light's projector (`light_projector`), a texture multiplied into its light from the
decal atlas — an omni light's as a panorama the atlas folds into a dual paraboloid, a spot light's across its shadow's
frustum. But stock reads the projector through the light's shadow matrix, which it fills only when the light has a
shadow in range (its documentation: `shadow_enabled` must be on); without one the light's slot holds whatever it held.

## Change

* **`FellowIESProfile`** (a `Resource`): an LM-63 file read — the 1986 to 2019 revisions, keywords, `TILT=NONE` or
  `INCLUDE` (read past; a tilt file of its own is not read), numbers by spaces, commas or lines — into its vertical
  angles, horizontal planes and candela values (the file's candela multiplier, ballast factor and ballast-lamp factor
  applied). Type C photometry only (photometric type 1: architectural luminaires; types A and B are refused).
  `get_candela_at()` interpolates bilinearly and follows the symmetry the first and last planes declare: one plane, a
  quadrant (0-90), a half (0-180), 90-270, the whole turn (a table of 0-350 wraps round). `get_max_candela()`,
  `get_total_lumens()` (integrated over the sphere), `keywords`, `rated_lumens`. A `ResourceFormatLoader` loads `.ies`
  files as profiles.
* **`FellowIESTexture`** (a `Texture2D`, made as `GradientTexture2D` is): the profile baked, each texel its direction's
  intensity over the peak, sRGB-encoded (the decal atlas is read through an sRGB view). Omni (`resolution` wide, twice
  as tall: a panorama whose rows run from the light's -Y to +Y and whose columns run round from -Z through -X, +Z and +X
  — the layout the atlas's panorama-to-paraboloid copy reads, so that each of its halves is `resolution` square) or spot
  (the spot's frustum for its `spot_angle`: the shadow camera's perspective of twice that angle, its rows +Y to -Y).
  The conventions: the nadir down an omni light's -Y and a spot light's axis; seen along the nadir from behind the
  light, the planes counterclockwise from its +X (an omni light's C90 its -Z, a spot light's its +Y: a spot light
  pointing down has them where an omni light has them).
* **A projector without the shadow**: with FellowEngine on, a light with a projector and no shadow in range gets the
  matrix its shadow would have (an omni light's view-to-light transform; a spot light's shadow camera — a perspective
  of twice its angle, square, near 0.025 m — with the shadow's bias and depth correction). Stock's frame there is not
  defined, so no setting.

## Measurements

The omni layout (`layout_check.py`): for 100 000 random directions the renderer's own path — the light shader's
dual-paraboloid lookup after the atlas's panorama-to-paraboloid copy — reads the panorama texel the texture bakes the
direction into, to 1e-14.

The reader (`ies_check.gd --dump=1` against `make_profiles.py --check`): the lab's four synthetic profiles — written by
`make_profiles.py` from formulas in four of LM-63's layouts: one plane, 2002's header (`downlight`); the whole turn
(`asym_full`, up- and downlight); a half, 1995's header, numbers by commas, a candela multiplier of 2 (`bilateral`); a
quadrant, 1991's header, `TILT=INCLUDE` (`quadrant`) — read back at their angles exactly (the mirrored planes too); between
them the linear interpolation is off its formula by up to 2.0 % of the peak (`bilateral` at 72.5 degrees, where its
taper starts between 70 and 75), 1.6 % (`quadrant`), 0.04 % (`asym_full`), 0 (`downlight`). A `.ies` file loads through
the loader; a scene with a `FellowIESTexture` of one saves and loads (the profile an external resource by its path).

The renderer (lavapipe, `ies_check.gd`, 512 × 512): a light 2 m over a white floor seen straight down, the floor with
the profile over the floor without it against the profile's own share of its peak in the direction of each pixel (out to
60 degrees from the nadir, a spot light's to 3 degrees inside its cone; pixels at least 0.04 bright without), as shares
of the peak:

| light | profile | mean error | 95th percentile | largest |
|---|---|---|---|---|
| omni, no shadow | `downlight` | 0.07 % | 0.20 % | 1.95 % |
| omni, no shadow | `asym_full` | 0.28 % | 0.78 % | 3.06 % |
| omni, its shadow | `asym_full` | 0.28 % | 0.78 % | 3.06 % |
| omni, no shadow | `bilateral` | 0.25 % | 0.75 % | 3.46 % |
| omni, no shadow | `quadrant` | 0.29 % | 0.76 % | 4.70 % |
| spot 60°, no shadow / its shadow | `asym_full` | 0.36 % | 1.05 % | 15.5 % |
| spot 70°, no shadow | `bilateral` | 0.28 % | 0.86 % | 23.9 % |
| spot 45°, no shadow | `downlight` | 0.12 % | 0.52 % | 1.19 % |

The mean signed error about -0.02 % (no bias), the mean the same in every 10-degree band: the conventions hold (an
asymmetric profile's lobes where its planes put them: `asym_full`'s towards C90 (-Z), `bilateral`'s towards C0 (+X),
`quadrant`'s along ±X). The largest errors are a few pixels at a spot light's nadir, where two of the synthetic profiles
give each plane its own intensity (no luminaire does: one direction, one intensity) and the frustum's centre texels
average them; elsewhere the 8-bit texture, the atlas's two bilinear fetches and the floor's 8-bit picture.

The regression suite's new scene `ies_lights` (base): two omni lights near a wall with a downlight's profile — their
scallops, one with its shadow and one without, the same — an omni light turned so that an asymmetric wall-washer's
profile throws its light at the wall, and a spot light pointing down with it. With FellowEngine off, stock draws nothing
of the two lights without a shadow on lavapipe (their projector read through a matrix never filled). Mobile draws it as Forward+ does;
Compatibility has no projectors (stock). The whole suite with the release template: 64 of 64 as their goldens.

RTX (job m323a, milestone 323): the osteria inside at 1080p with each of its six lights given a profile (the chandelier
and five candles' own lights; `climb_look --ies=all`), three runs each interleaved: 9.54 ms a frame on the GPU against
9.40 without; with the fog's and the GI's projectors off (decisions 0468, 0469) 9.51. Within the measure's floor: the
same frame from the door with nothing in it using milestones 315-324, 9.29 ms with m313a's build and 9.45 with this one.

## Decision

KEEP. Omni and spot lights take a luminaire's IES profile, within a fraction of a per cent of its intensities, and a
projector no longer needs the light's shadow. Not done: a lookup of the profile by angle in the light's own code
(Unreal's way; a new field and a branch in every light's path, where the projector's exists and costs nothing without
one); volumetric fog, SDFGI and VoxelGI read no projector (stock), so a profiled light's fog and bounce are its
unprofiled light's; photometry of types A and B; a lamp's tilt factors.
