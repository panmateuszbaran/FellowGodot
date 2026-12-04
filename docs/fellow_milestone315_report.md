# FellowEngine — milestone 315 report (IES light profiles)

Status: **FINAL** (2026-12-04). Branch `fellow/geometry`. Decision 0467. In the cloud (lavapipe); no GPU for now (the
owner's call this morning).

After seven milestones on the local lights' shadows (308-314), their light's shape: lighting artists light a room with
its luminaires' photometry, and every engine they move from — Unreal, Unity, Blender, V-Ray — gives a point or spot
light an IES profile. FellowEngine's omni light shone the same in every direction.

* **`FellowIESProfile`**: the IESNA LM-63 reader (`.ies` files load as one): the 1986, 1991, 1995, 2002 and 2019
  headers, keywords, `TILT=INCLUDE` read past, numbers by spaces, commas or lines, the candela multiplier and ballast
  factors applied; type C photometry with each symmetry LM-63 allows (one plane, a quadrant, a half, 90-270, the whole
  turn), interpolated linearly; the peak, the flux integrated over the sphere.
* **`FellowIESTexture`**: the profile baked into a light's projector, each texel its direction's share of the peak (8-bit
  sRGB, as the decal atlas reads it). An omni light's as the panorama the atlas already folds into the light's two
  paraboloids — twice as tall as wide, so that each paraboloid gets `resolution` texels square — and a spot light's
  across its shadow's frustum. The omni layout checked numerically against the atlas's own panorama copy and the
  light shader's lookup before any picture (`benchmarks/tools/ies/layout_check.py`: the same texel to 1e-14). The
  conventions: the nadir down an omni light's -Y and a spot light's axis, C0 the light's +X, C90 an omni light's -Z
  and a spot light's +Y (a spot light pointing down has them where an omni light has them).
* **A projector without the light's shadow**: stock reads a projector through the shadow's matrix and fills it only
  with the shadow (its documentation: `shadow_enabled` must be on); FellowEngine fills it for a light with a projector
  and no shadow in range. On lavapipe stock draws nothing of such a light.

## Checks

* The reader against its four synthetic profiles' formulas (`benchmarks/tools/ies/make_profiles.py --check`): exact at
  their angles, up to 2 % of the peak between them (linear interpolation where a taper starts).
* The renderer against the profiles' own intensities (`ies_check.gd`, a light over a floor seen from above, the floor
  with the profile over the floor without it): mean errors 0.07-0.36 % of the peak, 95th percentiles 0.2-1.05 %, for
  omni and spot lights, with and without their shadows; asymmetric profiles' lobes where their planes put them.
* Mobile draws the regression scene as Forward+ does; Compatibility has no projectors (stock).
* A scene with a profiled light saves and loads, the profile referenced by its `.ies` path.
* The image regression suite with the release template: 64 of 64 as their goldens (the new scene `ies_lights` in the base
  group).
* The class reference: no errors (decision 0455's setting had named `DirectionalLight3D.light_angular_distance`, which is
  Light3D's: fixed).

## Not done

* The RTX: the projector's cost where a profiled light reaches (one fetch from the decal atlas and a matrix product, in
  the pipelines of what such a light lights) is not timed.
* Volumetric fog, SDFGI and VoxelGI see no projector (stock): a profiled light's fog and bounce are its unprofiled
  light's.
* Photometry of types A and B; a lamp's tilt factors.

## Next

1. On the RTX when it may be used: milestone 314's two decisions in the osteria, and a profiled light's cost.
2. A profiled light's volumetric fog (the fog's light loop reading the projector).
3. The local maps' shadow passes (0.6 ms more than the atlas's in the osteria).
