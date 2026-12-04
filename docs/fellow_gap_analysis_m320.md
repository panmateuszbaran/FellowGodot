# FellowEngine — where it stands after milestone 320

Status: assessment, 2026-12-04 (a follow-up to `fellow_gap_analysis_m314.md`). Milestones 315-320 ran in the cloud
(lavapipe): the owner, after the laptop's Windows updates, "on without the GPU for now".

## 1. The milestones

| milestone | decision | what changed | checked |
|---|---|---|---|
| 315 | 0467 KEEP | IES light profiles: `FellowIESProfile` reads LM-63 files (type C, every symmetry), `FellowIESTexture` bakes one into an omni or spot light's projector; a projector works without the light's shadow | lavapipe, a light over a floor against the profile's intensities: 0.07-0.36 % of the peak on average |
| 316 | 0468 KEEP (on) | the volumetric fog reads lights' projectors | a profile half its peak below the light: the fog under it 0.505-0.507 of the fog without (0.503 expected) |
| 317 | 0469 KEEP (on) | SDFGI's and VoxelGI's light passes read lights' projectors | the same profile in a room: 0.501-0.502 of the picture without (stock's GI 0.57-0.70) |
| 318 | 0470 KEEP | the editor: IES downlight and spot light setups; a light warns when its profile is made for another kind of light or spot angle | the editor check, five new cases; an idle editor 1 frame in 10 s |
| 319 | 0471 KEEP (on) | light functions: a ViewportTexture or AnimatedTexture as a light's projector or a decal's texture, copied into the decal atlas every frame | the same pixels as the same pictures given as ImageTextures, every frame |
| 320 | 0472 KEEP (on) | a screen's light: the same for an AreaLight3D's texture (the area light atlas, its blurred mipmaps) | the same pixels, every frame |

The regression suite: 68 pictures (new: `ies_lights`, `ies_fog`, `ies_gi`, `light_function`, `screen_light`), exact
with the release template after each milestone.

## 2. The scores again (judgment, as in m307 and m314)

| area | m314 | now | why |
|---|---|---|---|
| local lights' look | (not scored) | **small** | IES profiles on surfaces, in the fog and in the GI (Unreal's IES profiles); light functions and textured area lights fed by SubViewports (Unreal's light functions and rect lights' source textures). Missing: a directional light's light function (Godot's directional lights have no projector), IES profiles in LightmapGI's bake; none of it timed on the RTX |
| many shadowed lights | small-medium | small-medium | as after milestone 314 |
| GI, characters, vegetation, geometric detail, tools and content | as in m307 | as in m307 | not worked on |

## 3. Learned on the way

* **Stock's "frozen" paths are worth reading first**: a projector without a shadow drew nothing (its matrix never
  filled), a ViewportTexture in an atlas froze at its first picture, the editor warned against both. Each was a few
  lines once found, and each had a deterministic lavapipe check: the same picture given the stock way.
* **When the copy happens matters as much as the copy**: copying the SubViewports' textures when the atlas is brought
  up to date (the frame's first render) was a frame late; before each view's 3D render, after the SubViewports it shows
  were drawn, it is the frame's own picture.
* **Synthetic profiles need a nadir**: two of the lab's profiles gave the nadir an intensity by plane (no luminaire
  does), which showed as a pinched point under the light and as the largest errors of the check.

## 4. Not done, and why

* **The RTX**: milestones 314-320 not timed (the owner's call). The costs to look at: the local maps' render thread,
  the profiled lights' projector fetch on surfaces, in the fog and in the GI, the dynamic atlases' copies (the area
  light atlas's blur makes and frees its temporary textures each frame).
* **A directional light's light function**: needs projector data the directional lights' buffer does not carry.

## 5. Next

1. On the RTX when it may be used: milestone 314's two decisions in the osteria, then 315-320's costs.
2. A directional light's light function (canopy and cloud shadows as a texture), through a buffer of FellowEngine's own.
3. Areas not worked on since m293: GI's thin geometry and small rooms (Lumen's surface cache sees them), hair as strands
   by default, vegetation near the camera.
