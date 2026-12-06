# FellowEngine

<p align="center">
  <img src="docs/showcase/rooftops_square_north.jpg" width="100%" alt="The rooftops showcase: a Tuscan square of the 15th century by day, its bell tower, palazzi, fountain and hay cart, its people in the clothes of the time">
</p>

**FellowEngine is a fork of [Godot Engine](https://github.com/godotengine/godot) 4.7.2-stable** that makes the
Forward+ renderer faster and adds real-time effects that stock Godot does not have: water with FFT waves, rain and wet
surfaces, snow, lightning, wind with gusts and a weather controller that changes them all over time, GPU smoke and
fire, wood that burns to char and ash, automatic HLOD, a terrain with scattered foliage, ray tracing and a set of
post-processing effects; and for characters, motion matching, climbing and free-running, physical animation, faces
that talk and blink, cloth and hair. Its showcase is a Tuscan town of the 15th century to climb over, with its people,
its weather, its day and night.

* **Faster with the same image.** With the default settings FellowEngine renders eight of the nine benchmark scenes
  16-54 % faster than stock Godot, the ninth 3-12 % (table below). The changes that are on by default are *exact*:
  verified bit for bit against stock on lavapipe, and at the run-to-run floor on an RTX GPU.
* **New effects, off until used.** The visual features and the new nodes do nothing until a project turns them on
  or adds the node. With them off, the frame is stock's.
* **Everything behind a setting.** All behaviour sits under *Project Settings → Rendering → Fellow*
  (`rendering/fellow/*`): see [docs/FELLOWENGINE_OPTIONS.md](docs/FELLOWENGINE_OPTIONS.md). Every change has a
  decision record with its measurements in [docs/decisions/](docs/decisions/).

The work is organised in milestones, from 2026-09-30 on. See the [changelog](FELLOWENGINE_CHANGELOG.md), the milestone reports
in [docs/](docs/) and the [showcase](docs/SHOWCASE.md).

## Showcase

### The rooftops

<p align="center">
  <img src="docs/showcase/rooftops_square_day.jpg" width="49%" alt="The square by day: people round the fountain, the brazier's smoke, the bell tower">
  <img src="docs/showcase/rooftops_talk.jpg" width="49%" alt="The player talking with a group by the fountain">
  <img src="docs/showcase/rooftops_climb_window.jpg" width="49%" alt="Climbing a palazzo's front from window to window">
  <img src="docs/showcase/rooftops_roof_run.jpg" width="49%" alt="Running over the roofs, the city and the Tuscan hills beyond">
  <img src="docs/showcase/rooftops_lookup.jpg" width="49%" alt="People on the square looking up at the climber: Madonna, he'll break his neck!">
  <img src="docs/showcase/rooftops_vista.jpg" width="49%" alt="The view from the bell tower over the city to the hills">
  <img src="docs/showcase/rooftops_night.jpg" width="49%" alt="The square at night: the moon, lit windows, the brazier">
  <img src="docs/showcase/rooftops_brazier_night.jpg" width="49%" alt="The brazier's fire at night, simulated on the GPU, lighting the setts">
  <img src="docs/showcase/rooftops_osteria.jpg" width="49%" alt="Inside the osteria at night: people at the tables, the fireplace">
  <img src="docs/showcase/rooftops_storm.jpg" width="49%" alt="A thunderstorm over the square, a lightning flash">
  <img src="docs/showcase/rooftops_snow.jpg" width="49%" alt="Snow on the square, footprints in it">
  <img src="docs/showcase/rooftops_people_period.jpg" width="49%" alt="The town's people: MakeHuman bodies in the clothes of the time, dyed in the period's colours">
</p>

A Renaissance square, its palazzi, bell tower, fountain, market and the streets out of it, the city beyond and the
hills round it ([showcase/](showcase/README.md), `rooftops/rooftops.tscn`): every building climbed from hold to hold,
roofs to run over, a leap of faith into the hay. Sixty people live on it — walking, talking in groups, sitting on the
benches, looking up at the climber, sheltering from the rain and going home at night — MakeHuman bodies with their
faces, skin, eyes and hair, dressed in the clothes and dyes of the time; the player talks to them. The weather goes
from the golden hour to a storm or a blizzard, the day to a night lit by the moon, the windows and the lanterns, and
the osteria's fireplace burns inside. Captured on an RTX 5070 Ti Laptop GPU at 1920 × 1080 (milestone 254).

### The labs

<p align="center">
  <img src="docs/showcase/bistro_night_rain_cafe.jpg" width="100%" alt="Bistro at night in the rain: FellowRain3D wetting the cobblestones, ray-traced reflections of the lamps">
  <img src="docs/showcase/bistro_gold_tree.jpg" width="49%" alt="Bistro at the golden hour: the atmosphere sky, light shafts through the tree, ray-traced GI">
  <img src="docs/showcase/water_pier_sunset.jpg" width="49%" alt="FellowWater3D at sunset: FFT wind waves, the glitter path, volumetric clouds">
  <img src="docs/showcase/loop_bistro_rain_street.webp" width="49%" alt="Moving down a wet Bistro street at night in the rain">
  <img src="docs/showcase/bistro_gold_cafe.jpg" width="49%" alt="Bistro's cafe in warm low sunlight">
  <img src="docs/showcase/wind_forest_backlit.jpg" width="49%" alt="FellowWind3D: a forest backlit by a low sun, light shafts between the trunks">
  <img src="docs/showcase/loop_meadow.webp" width="49%" alt="Gusts rolling over the meadow">
  <img src="docs/showcase/burn_night_logs.jpg" width="49%" alt="FellowBurnable3D: logs charring and burning with their own flames at night">
  <img src="docs/showcase/loop_fire.webp" width="49%" alt="FellowGasVolume3D: a campfire simulated on the GPU">
  <img src="docs/showcase/bistro_snow_night_cafe.jpg" width="49%" alt="FellowRain3D's snow: Bistro's cafe at night under snow, flakes in the lamplight">
  <img src="docs/showcase/bistro_snow_gold_tree.jpg" width="49%" alt="Snow in Bistro's square against a low sun: bare cobbles under the tree, light shafts">
  <img src="docs/showcase/storm_square.jpg" width="49%" alt="FellowLightning3D: a bolt over Rain Lab's square, the flash on the rain and the wet ground">
  <img src="docs/showcase/loop_storm_clouds.webp" width="49%" alt="Walking down a street in a thunderstorm, the cloud deck lit by each strike">
  <img src="docs/showcase/bistro_weather_storm_day.jpg" width="49%" alt="FellowWeather3D's thunderstorm by day in Bistro: a bolt over the roofs, the wet street lit by the flash">
  <img src="docs/showcase/loop_weather_lapse.webp" width="49%" alt="A time-lapse of the weather in Bistro: clouds and their shadows, rain, a thunderstorm, a rainbow, snow and the sun again">
  <img src="docs/showcase/bistro_rainbow_street.jpg" width="49%" alt="A double rainbow over Bistro's wet street after the rain">
  <img src="docs/showcase/loop_bistro_rainbow.webp" width="49%" alt="The rain clouds part over Bistro and a double rainbow appears">
  <img src="docs/showcase/water_rain_shafts.jpg" width="49%" alt="Curtains of rain hanging from the clouds over the far shore of a lake">
  <img src="docs/showcase/loop_water_rain_shafts.webp" width="49%" alt="Showers drifting with the clouds over the lake">
  <img src="docs/showcase/bistro_showers_street.jpg" width="49%" alt="A shower over Bistro's street, its curtain of rain hanging from the cloud">
  <img src="docs/showcase/loop_bistro_showers.webp" width="49%" alt="Showers passing over Bistro with the clouds">
  <img src="docs/showcase/bistro_frost_morning.jpg" width="49%" alt="Hoarfrost on Bistro's street on a frosty morning">
  <img src="docs/showcase/loop_bistro_thaw.webp" width="49%" alt="The frost on Bistro's street thawing as it warms">
  <img src="docs/showcase/bistro_thin_streaks_ab.jpg" width="49%" alt="Rain against the sun as bars and as thin streaks">
  <img src="docs/showcase/loop_bistro_drying.webp" width="49%" alt="Bistro's street drying in patches after the rain">
  <img src="docs/showcase/motion_crowd_close.jpg" width="49%" alt="FellowMotionCharacter3D: mannequins walking and jogging, every pose generated by a neural network on the GPU">
  <img src="docs/showcase/loop_motion_walk.webp" width="49%" alt="Characters walking, jogging and running with no animation clip (NVIDIA MotionBricks in the engine)">
</p>

These are real-time captures from the benchmark scenes on an RTX 5070 Ti Laptop GPU, with FellowEngine's visual
features, nodes and (in Bistro) ray tracing on. Captions, settings and more images are in
[docs/SHOWCASE.md](docs/SHOWCASE.md).

To try it yourself: [showcase/](showcase/README.md) holds the rooftops (`godot --path showcase
res://rooftops/rooftops.tscn`; `-- --demo` plays its demo) and a small valley built with these nodes — terrain and
foliage, a lake, a village with a campfire, weather from sun to blizzard, a day's sky — with a character to walk it
(MotionBricks' mannequin moved by the neural network when its files are installed, a simple one otherwise). Open it in
a FellowEngine editor build and press F5 (the valley) or run the rooftops' scene.

## Performance

Stock Godot 4.7.2 against FellowEngine with its defaults, frame time in ms. Measured on an Acer Predator PHN16S-71
(RTX 5070 Ti Laptop GPU, Core Ultra 9 275HX, Windows 11) at 1920 × 1080 with the benchmark's "high" preset. Three
runs per scene after a pass that fills the shader caches (`m41_f317_final`, build `084ba55`, milestone 41).
FellowEngine was faster in every scene and every pair of runs except Stress Lab, within its runs' spread this time
(2 of 3 pairs faster): its frame is bound by the render thread, and its GPU time is 2.4 ms against stock's 3.2 ms. The
weather of milestones 32-42 costs nothing without its nodes: against milestone 35's build in the same session each
scene was within its runs' spread.

| scene | stock | FellowEngine | change |
|---|---:|---:|---:|
| Sponza | 13.521 | 6.170 | **−54.4 %** |
| Bistro exterior | 6.646 | 4.164 | **−37.4 %** |
| City Lab (18 800 meshes) | 3.145 | 2.230 | **−29.1 %** |
| Bistro interior | 4.261 | 3.254 | **−23.6 %** |
| Lights Lab | 3.076 | 2.365 | **−23.1 %** |
| Crowd Lab (256 animated characters) | 6.234 | 5.028 | **−19.3 %** |
| Foliage Lab | 3.679 | 2.985 | **−18.9 %** |
| PBR Lab | 2.585 | 2.197 | **−15.0 %** |
| Stress Lab | 4.984 | 4.893 | −1.8 % (within the spread) |

Where the time goes:

* **Render thread**: parallel culling and command recording, persistent instance data, batched shadow lists.
* **GPU**: the directional shadow cache, frustum culling inside large surfaces, MultiMesh instances culled one by
  one on the GPU, and colour passes compiled without the code the frame cannot run. Also faster light clustering,
  glow, tone mapping and fog passes, async compute and parallel command buffers.
* **Autotune**: measures the scene-dependent options per scene and keeps the faster setting.

Loading is faster as well: shaders are created in parallel and only when first needed, and a scene loads to its first
frame 12-62 % faster. With the defaults and autotune off, two runs at a fixed frame rate render the same frames bit
for bit, where stock's runs differ.

Opt-in options that change the image a little, within measured limits, gain more: variable-rate shading takes Lights Lab
to −21 %. They are listed in the [options](docs/FELLOWENGINE_OPTIONS.md).

## Features

| node or setting | what it is | cost (RTX 5070 Ti Laptop, 1080p) |
|---|---|---|
| `FellowWater3D` | lakes and seas: JONSWAP wind waves simulated by FFT in cascades, foam, screen-space reflections traced over a Hi-Z depth pyramid, refraction, absorption, shore foam, caustics, the sun's glitter | 1.6 ms of Water Lab's frame; reflections 0.61 ms |
| `FellowBuoyancy3D` | bodies floating on the waves: a RigidBody3D's shapes filled with points pushed up by the water they displace (Archimedes) and dragged towards the water's motion — crates, barrels, debris, rafts ride `FellowWater3D`'s FFT waves, right themselves or capsize as their shapes make them; the waves evaluated on the CPU from the GPU's own modes (`FellowWater3D.get_surface_height`, `get_surface_velocity`) (milestone 175) | at rest within 0.01 % of Archimedes' volume; a cube of half the water's density floats edge up (45°) as theory has it; a buoy heaves with the surface (correlation 0.997); the CPU's waves 1.3 cm rms off the GPU's in a 2.3 m sea; 4 µs a body, 0.3 ms the waves an update (CPU) |
| water interaction | debris floats: `FellowDestructible3D`'s pieces get a `FellowBuoyancy3D` where there is water (`debris_floats`); splashes and wakes leave foam on the surface (`FellowWater3D.add_foam`, `FellowBuoyancy3D.foam`, `water_entered` / `water_exited`); the CPU's waves on a worker thread (milestone 176) | a wooden crate broken over water: 24 of 24 pieces afloat, the pile displacing its weight within 0.01 %; stone reaches the bottom at 3.4 m/s (14.4 as through air); the waves' main-thread time 0.33 ms → 2-10 µs; foam 15-38 µs a frame while there is any (CPU) |
| water's sound | splashes, laps and wakes synthesised from the air bubbles they entrain — each at its Minnaert frequency, damped by its losses, rising in pitch (van den Doel's model); slaps, bubble clouds sized by what struck and how fast, a large body's cavity; 3D voices on the audio thread, no samples (`FellowWater3D.sound_*`, `play_splash`, `FellowBuoyancy3D.sound`; milestone 177) | bubbles within 0.01 % of Minnaert's frequency; 0.1-0.9 ms of the audio thread a second of sound a splash, 4 ms for a crate's twenty pieces; heard within the frame a strike is drawn in (CPU) |
| the weather's sound | rain, wind and thunder synthesised where the listener is: drops on water (their bubbles), the ground, a roof over the listener; wind rising with the gust there, edges whistling, leaves; thunder from the bolt's own channel, each segment's pulse arriving after its distance / 343 s (`FellowRain3D` / `FellowWind3D` / `FellowLightning3D` `.sound_enabled`; milestone 178) | 1.6-4 ms of the audio thread a second of sound each; the thunder built on a worker thread at the strike (CPU) |
| fire's sound | the flames' roar from the simulated fire's heat release (peaking at 160 / sqrt(D) Hz, puffing at 1.5 / sqrt(D) Hz, a whoomp when it flares), the wood's crackle where it pyrolyses (snaps and rings, a power law of energies, pops of sap), the embers' ticks; placed at the fire and each burning object (`FellowGasVolume3D` / `FellowBurnable3D` `.sound_enabled`; milestone 179) | 0.9-2.0 ms of the audio thread a second of sound a source (CPU) |
| bodies' contact sound | a body heard from its own vibration when it strikes, slides or rolls: modes from its shape and material (a beam's, plates', a ring's bending; steel rings for seconds, wood for a fraction), driven by the Hertzian contact's force where it lands, the click of its sudden stop, the roughness under a slide; an `impact` signal; a broken object's pieces sound like it (`FellowContactSound3D`; milestone 180) | 0.05-3.5 ms of the audio thread a second of sound a body (CPU) |
| footsteps | a character's steps from its feet as drawn (each touch, the sole rolling, the toe lifting, scuffs) on what the ray under the foot finds — thirteen grounds: hard ones through the shoe's and the floor's resonances, loose ones as grains crushed (gravel, sand, snow, grass, leaves), mud, water; a terrain's layers by their weights; four shoes; a `footstep` signal (`FellowFootsteps3D`; milestone 181) | 0.3-7 ms of the audio thread a second of walking (CPU) |
| realistic clouds | the volumetric clouds sharp-edged and detailed down to 10 m (warped, finer octaves where they are thin, rough outlines), lit as thick clouds are (multiple scattering by diffusion, billows shading one another, the sky's light through them) and hazed by the air between them and the camera (the atmosphere's aerial perspective); not soft cream blobs (`post/clouds/realism`; milestone 182) | three times decision 0310's clouds on lavapipe; the RTX not measured yet |
| `FellowShallowWater3D` | a mass-conserving shallow-water simulation on the GPU (rivers, obstacles, moving bodies), drawn alone or blended into a `FellowWater3D` | 512²: 0.21 ms, 1024²: 0.75-0.79 ms per step |
| `FellowRain3D` | rain around the camera: GPU drops that stop and splash on the scene, roofs sheltering the ground, wet materials, puddles with ripples, a rainbow when the sun shines on it, curtains of rain in the distance under the clouds, showers that pass with the clouds, walls wet on the windward side, a street drying in patches, ice and hoarfrost below freezing; or snow: flakes drifting in the wind and a snow cover on what faces up, bare under roofs and trees, glinting in the sun, with footprints and wheel ruts (`FellowSnowTracker3D`) | 0.36 ms (Rain Lab); snowing 0.37 ms; the rainbow 0.05 ms; the rain shafts 0.05 ms; wind-driven 0.06 ms, ice and frost 0.06 ms (Bistro) |
| `FellowWind3D` | wind with gusts rolling over the landscape: plants bend, sway, flutter and shine with it; shadows and motion vectors follow; water, smoke and fire, and particles (`ParticleProcessMaterial`'s Wind group) take the same wind | 0.56 ms (Wind Lab); projects' own `TIME`-based sway costs 1.81 ms |
| `FellowLightning3D` | lightning strikes around the camera: a few return strokes flashing over the scene with shadows, a branching bolt, a lit cloud, a signal for the thunder | +0.04 ms on average with a strike every 2 s (Rain Lab) |
| `FellowWeather3D` | the weather from one node: clear, cloudy, overcast, rain, a thunderstorm, snow, a blizzard or a state of its own, changing smoothly; it drives the wind, rain, snow and lightning, the clouds, the sun on the scene (its smoke and ray-traced bounces too, milestone 211; SDFGI's, VoxelGI's and the air's, and the sky's light turned overcast for a sky shader that asks, milestone 214), the fog (an exponential fog thickened, a depth fog drawn in to the visibility) and the ground (wet, drying, under snow, melting into slush, frozen and frosted below 0 °C) | the parts it turns on (Bistro: clear weather not measurable, rain +0.5 ms) |
| `FellowMotionMatcher3D` | motion matching: a skeleton animated by searching a database of clips (`FellowMotionDatabase`, BVH import) every tenth of a second for the pose that continues the current one along the desired path, blended by inertialization, feet locked with two-bone IK, LOD by distance, many characters on the worker threads; (milestone 164) transitions only when they are worth it, the stride warped to the character's speed, the body leaning into turns and starts as balance asks; (165) the hips turned to the way it goes while the chest keeps its facing (strafing); (184) feet that would slide over the ground step; (185) planted feet stand on the ground; (187) a stagger's feet step, not skate | 15 µs a character (CPU); 256 characters 3 ms with LOD; foot sliding 0.32 → 0.11 → 0.06 → 0.031 → 0.025 m/s on the ground (a stagger's feet over the ground 13 → 2 cm), planted feet within 1-2 cm of it, transitions 4.9 → 2.4 a second, lean in turns 37 → 67 % of balance's (cloud CPU) |
| `FellowPhysicalAnimation3D` | physical animation: the skeleton's bones as rigid bodies following the animation each physics step until something pushes them — hits knock them and they recover, strength 0 is a ragdoll (milestone 166) | bodies within 3-4 mm of the walk; a 40 N·s push at the chest knocks it 10 cm, back in 0.3 s; 0.16 ms of physics a character (cloud CPU, Jolt) |
| `FellowPhysicalAnimation3D.balance` | balance: a hit's capture point decides — taken back where it stands, a stagger (the motion matcher pushed that way), or a fall (milestone 184: the legs give way over feet that stay, the arms reach out, limp near the ground); lying still, it gets up with the motion-capture clip that starts on its face and fits how it lies, blended from the ragdoll, and walks on from where the clip ends (milestone 183) | the hips land about 0.6 s after the push at 2.4-2.7 m/s (people: 0.7 s, 2.75 m/s); limp, joints as a body's (milestone 185: knees and elbows hinges, masses a person's; the joints open 1-3 cm); a push one step could almost catch is stepped after first (milestone 186: one step of 0.45-0.63 m, the legs giving way 0.4 s after the push, the hips down after 1.0-1.2 s); back on its feet in 3-5.4 s; milestone 208: `get_up_from_animation` — up into the game's own clip, no motion matcher (the rooftops' people knocked down and up again) |
| `CharacterBody3D.floor_step_height` | characters up and down stairs, kerbs and rubble: a move stopped by a step steps up onto it, the floor snap reaches a step down, a step's edge under the body is floor; taller obstacles, steep slopes and low ceilings still stop it (milestone 169) | stairs 10-30 cm walked and run up and down in 2 % more time than flat ground, never in the air (stock: stopped at the first riser); `move_and_slide()` as fast as on flat ground (CPU, both engines) |
| `CharacterBody3D.rigid_push_force`, `rigid_standing_mass` | characters push crates, barrels and balls (the impulse to their own speed, at most a force; heavy ones held by their friction) and weigh on what they stand on: seesaws tip, boats rock (milestone 170) | 5-20 kg crates pushed at walking pace, 80 kg at 0.5 m/s with 500 N, 300 kg not; none tipped; +20-50 µs a `move_and_slide()` while pushing (CPU, both engines) |
| `FellowInertializer3D` | animation transitions inertialized instead of cross-faded: the animation switches at once and the pose the character had, carried on by its own velocity, is blended to the new one (dead blending), only the new animation evaluated; with AnimationPlayer, AnimationTree or code (milestone 171) | 120 switches between CMU clips, against a cross-fade: the bones' acceleration's median −41 %, 10 % less foot sliding (26 % with a foot lock after it, milestone 172; the lock lets go without jumps, its largest turn in a frame 85° → 52°, milestone 173); 2.8 µs for 31 bones (CPU) |
| `FellowFootPlacement3D` | foot placement: a character animated on flat ground walks on slopes, stairs, roofs and rubble with its feet on the ground under them — rays under the heels and balls, the feet raised or lowered and turned to the ground, the hips lowered for the lower foot; eased in the world, a swinging foot looking ahead for step edges; after a `FellowFootLock3D`, with any AnimationTree, AnimationPlayer or code (milestone 174) | CMU's walk up a 20° ramp: feet sunk 10.9 → 0.8 cm, floating 8.6 → 0.8 cm (95th percentiles); up stairs floating 15.8 → 4.3 cm, a toe in a step 13 % → 1.2 % of the swing; 4-7 µs a character (CPU) |
| `FellowJointLimits3D` | a humanoid's pose kept within a person's range of motion, after the animation and the IK: an elbow or a knee bent only in its hinge's plane (the upper arm or thigh turned about its own line), the wrists, the ankles and the neck within their range, each correction eased (milestone 202: the showcase's climbing, its elbows and knees bent sideways in up to 52 % of a segment's frames → 0.4 %, its wrists, ankles and neck → 0 %) |
| `FellowTraversal3D`, `FellowTraversalPose3D`, `FellowLadder3D` | mantling and vaulting, hanging and ladders: ledges found by physics queries (a wall in reach, a top within the heights, room for the capsule), the body moved onto them or over thin obstacles along a path clear of the world (moving platforms, grabs in the air), the pose by two-bone IK over the character's animation (hands on the edge, hips hanging, feet on the wall) or a clip with its root motion warped onto the ledge; hanging from ledges it cannot climb and moving along them (round walls, stopping at ends and gaps), climbing from the hang; round outside and inside corners and jumps across gaps and up to ledges over the edge (milestone 81); walking over an edge into a hang from it (milestone 84); down from a hang to a ledge below (milestone 86); diagonal jumps (milestone 93); jumps back to the wall behind (milestone 95); ladders climbed and stepped off at the foot or mantled off at the top; within a person's strength (milestone 203, opt-in: a leap's push at most `leap_push_force` body weights, the body pulled up no faster than `climb_pull_speed`, a hold beyond a leap stood up to from the ledge below) or an arcade hero's with a person's motion (milestone 204: the leap's arc the push's and gravity's, the feet under the body; milestone 205: an eave's lip leapt to, the climb up from a hang paced and braced; milestone 206: the hands round the lip; milestone 207: a stick a little off square to the wall goes up, `hang_side_dead_zone`) | 200 characters mantling and vaulting: 0.32 ms a frame with Jolt, 0.49 ms with GodotPhysics (CPU; a check 2.6-12 µs with Jolt) |
| `FellowFaceAnimator` | a face that speaks and blinks: the mouth's blend shapes (ARKit's names by default) from the voice its player plays — the jaw, a wide, round or closed mouth, the lip under the teeth, from the voice's level and spectrum, analysed as it plays and read ahead of the sound — or from a timeline; random blinks; eyes looking at a target with saccades (milestone 89), converging on a near one (milestone 94); expressions faded and layered (happy, sad, angry, surprised, afraid, disgusted, the game's own) and brows that rise on the voice's stressed syllables (milestone 100); a mouth that talks without a voice and meshes that follow the face's shapes (milestone 234); `FellowHeadMotion3D`: the head nodding on those syllables and swaying while it speaks (milestone 104) | a face 0.24-0.43 µs a frame, a head 0.38 µs; a voice's analysis 0.23 ms a frame while it plays (CPU) |
| `FellowCloth3D` | cloth — flags, banners, curtains, awnings, capes — by position-based dynamics in small substeps on the worker threads: blown by the scene's wind (drag, lift, turbulence), colliding with spheres, capsules, boxes, cylinders, planes and height maps (a character's body, the world under it), pinned to a node or to a skeleton's bones (a cape on the shoulders), drawn with motion vectors, cheaper with distance; milestone 112: torn (cut, or pulled apart past a strain: its cut parts fall) and kept off itself (self-collision) | a 400-particle flag 0.4 ms of a thread; 64 flags in the wind 1.4-1.6 ms of the frame (CPU, 24 threads); self-collision +22 % |
| `FellowHair3D` | hair of strands on a head's scalp: guide strands simulated on the CPU (lengths exact, a pull to the styled shape, gravity, damping, the scene's wind, the scalp and sphere or capsule colliders), thousands of strands drawn between them on the GPU as ribbons facing the camera with a hair shading model (Kajiya-Kay, shifted highlights, light from behind), motion vectors following them (milestone 124); on a head mesh's painted faces, fewer and wider strands far away (milestone 125); every head's hair on the worker threads at once (milestone 126); optionally drawn by a compute strand rasterizer as lines of their true width with their coverage added up, instead of dithered ribbons, lit by every light (`render_mode`, milestones 278-279); strands gathered into locks and frizzed at their tips (`clump`, `frizz`, milestone 330) | 160 guides 0.33 ms of the CPU a frame (the cloud's, release template); the GPU not yet measured |
| `FellowDestructible3D` | destruction — crates, pillars, walls, glass — broken along a Voronoi diagram on a worker thread when struck, damaged or told to: closed pieces (cut faces from the mesh's own cross-sections, in an interior material), more of them near the blow, rigid bodies thrown by it; prefractured patterns shared; budgets of pieces a frame and of debris; a structural mode (milestone 80): broken where struck, the rest standing while it reaches the ground, unsupported parts falling whole | a 12-piece crate's fracture about 2 ms of a worker, its pieces 0.5 ms of the main thread (cloud, editor build) |
| `FellowVehicle3D`, `FellowWheel3D` | cars and trucks: wheels on rays with springs, dampers, anti-roll bars and bump stops; tyres with a combined-slip curve on the ground's friction; an engine (torque curve, limiter, engine braking, inertia), an automatic gearbox with kickdown and reverse from the brake, open or locked differentials, traction control and anti-lock brakes; a hold at a standstill on slopes and moving platforms; wheels on rays or (milestone 101) swept spheres and cylinders that climb curbs and bridge gaps; GodotPhysics3D and Jolt | a car's physics step 8 µs (32-87 µs with swept cylinders); 64 cars 0.65 ms a frame with GodotPhysics, 0.80 ms with Jolt (CPU) |
| `FellowVehicleEffects3D` | a vehicle's skid marks where its tyres slide (past their grip), tyre smoke, and its sound synthesised as it drives (the engine's note from its revolutions and throttle, the tyres' squeal, the road's rumble); no assets; on loose ground (a group) dust and ruts as it rolls, marks that fade (milestone 88) | 0.5-1 µs a car a frame for the marks and smoke, 37 µs for the sound of each car within earshot (CPU) |
| `FellowVehicleDamage3D` | a vehicle's body dented where it hits (milestone 105): the contacts' impulses past a threshold push the body's vertices near them in, deeper the harder, the meshes copied at the first impact (`repair()` puts them back); `get_damage()` and the `impacted` signal for the game; (milestone 107) the dents can bend a wheel's toe (the car pulls) and take the engine's power; (milestone 108) parts that come off (a bumper falling away as a body of its own), (milestone 109) hanging from one end first | only at impacts (a crash's dents 0.31 ms) |
| `FellowAcoustics3D` | sound through the scene's geometry: every 3D sound heard through what lies between it and the listener (walls lower it and cut its highs, paths past an edge partly), the listener's room measured (how closed, how large, the nearest wall) for a reverb every sound is sent to; no setup but the node; walls by material (milestone 90: a collider's `fellow_occlusion`), added up along a path (milestone 91), the highs apart (milestone 92); milestone 111: a source in another room heard with its own room's reverb (`source_rooms`) | 256 sounds 0.18 ms a frame with Jolt, 0.25 ms with GodotPhysics (CPU) |
| `FellowAcousticPortal3D` | openings sound passes through (milestone 99): a source behind a wall heard through the nearest open doorway or window between it and the listener — from the opening's direction at the path's length, quieter and duller the more it bends there; a door in it, or its transmission, closes it | two rays an opening tried, from the acoustics' ray budget |
| `FellowAudioDirector`, `FellowSoundEvent`, `FellowMixSnapshot` | sounds as a game asks for them: events with variations (random without repeats, in turn), their level and pitch varied, instance limits, cooldowns and distances; a budget of voices where the least important and quietest at the listener gives way (faded out); mix snapshots fading buses' levels and low-passes (milestone 87), pushed by the game or while a voice plays on a bus (ducking the music under dialogue); virtual voices (milestone 85: sounds without a voice or out of reach going on unheard, resumed where they would be) and the oldest instance giving way; voice limits by bus (milestone 96) | 64 voices 12-16 µs a frame, a request 0.2-0.3 µs (CPU) |
| `FellowCrashReporter` (`debug/fellow/crash_reports/*`) | crash reports from shipped games: a crash (release templates included) writes a JSON report — the reason, the faulting thread's frames, the log's last lines, the game's breadcrumbs and values, the machine, GPU and scene, GDScript's backtrace — and on Windows a minidump; the next run finds it to send (milestone 97); hang reports when the main thread stalls, without stopping the game (milestone 98); sent to a collector, the minidump in the form crash services take (milestone 102) | printing costs the same on or off; start-up 2 ms |
| double precision (`precision=double` builds) | worlds beyond 10 km: FellowEngine builds, runs and draws right 100 km from the origin — terrain identical to the near picture, the fire within one level, characters and cars within 0.1-0.2 % of the pixels (single precision: 6.6-7.2 %); stock's double builds gave shaders the camera's position negated (fixed); the effects trace relative to the camera (milestone 103) | +0.8-3.8 % of the frame in the open world and the city, +13 % in a crowd (CPU) |
| `FellowMotionCharacter3D` | characters that walk, jog, run, turn, stop and stand by themselves with no animation clip: NVIDIA's MotionBricks model generates their whole-body motion on the GPU (Vulkan compute, tensor cores), a desired velocity in; the weights are NVIDIA's and not in this repository | a request 4.0 ms, 16 at once 12.6 ms, 64 at once 41 ms; Motion Lab's 64 characters 7.3 ms a frame waiting for them, 3.6 ms on a worker thread |
| `FellowGasVolume3D` | smoke and fire simulated on the GPU (sparse bricks, multigrid pressure solve), physics bodies as obstacles, blackbody flames lighting the scene; asleep beyond `sleep_distance` from the camera; stepped one tick in N where no view's ray reaches it (`unseen_step_interval`, milestone 265: a fire behind walls) | Fire Lab's three volumes (0.47 M cells): the simulation 1.58 ms per step, the drawing 0.31 ms |
| `FellowBurnable3D` | a mesh burns like wood in the gas's fire (the gas volume round it found, or named): voxels pyrolyse to char and glowing embers, the surface recedes, burns through and falls as a heap of ash and charcoal | drawing 0.35 ms (Burn Lab) |
| `FellowHLOD3D` | automatic HLOD: repeated far meshes instanced and culled on the GPU, the rest merged per cell with LODs, optional octahedral impostors (impostors and merged proxies baked into files in the editor: milestones 129-130) | City Lab: render thread −23 to −42 % |
| `FellowPipelineWarmer3D` | the pipelines a scene's materials need compiled while it loads: its world drawn from the camera's place in six directions into a small viewport set up as the game's; with `frame/stable_scene_bits`, lights, decals and rain that come and go need no new pipelines either | lavapipe: a camera turning to 24 unseen objects compiles 0 pipelines instead of 7 (with MSAA 0 instead of 13, 6 of them compiled while the frame waited); a scene's 21 changes 5 instead of 28 |
| `pipelines/record`, `pipelines/replay` | a play-through's pipelines recorded to `res://fellow_pipelines.json` (each under its material shader's code hash, its formats described) and compiled in the background when those shaders are made at load: what the game met later (other weathers, lights, autotune's variants) is ready at its first frame | Slice Lab's soak (lavapipe): 18 pipelines compiled in play → 0, ubershader draws 268 → 7 |
| `FellowWorldStreamer3D` | world streaming: a level in cells (`FellowStreamingCell3D`, each a PackedScene) loaded on worker threads and freed around the camera, a few a frame, the same images as the whole level; proxies baked for the unloaded cells (merged, simplified, with a texture of what the cell draws where its materials have textures — milestone 127; one for a group of far cells — milestone 128 — and levels of coarser ones over the groups — milestone 137) and large meshes streamed by distance | World Lab at 1080p: 289-612 MiB of video memory instead of 740 MiB with texture streaming (lavapipe); a 768 m world streamed to 160 m: the horizon kept by proxies (7.8 → 2.0 % of the picture off), mesh memory on a flight 42 → 25 MB with streamed meshes |
| `FellowTerrain3D` | terrain: a height field with continuous levels of detail (patches morphing onto the next coarser grid, one MultiMesh culled patch by patch, motion vectors of a static ground), 9 layers blended by splat maps and their heights, triplanar, collision, height queries; `FellowTerrainFoliage` scatters plants and rocks over its layers around the camera; sculpted and painted in the 3D view with undo (`sculpt()`, `paint()`: only the touched region updated, bit-exact with a rebuild); holes (not drawn, no collision, no foliage), foliage shrinking out at its range, tree impostors baked into files, grass near the camera as blades from the strand rasterizer (milestone 282); split into seamless regions streamed with the world's cells; its material from a virtual texture (pages baked once into a shared atlas) | Slice Lab's 1 km valley at 1 m (16× its 4 m chunks' vertices near the camera): +0.26 ms of GPU at 1080p, the render thread unchanged; no crack in any view of a 4 km map |
| `FellowInteriorMaterial3D` | windows' glass with a room behind each window (interior mapping, milestone 188): walls, floors, ceilings, furniture, a lamp and curtains followed into a box behind the glass, so the room moves with the eye; each window its own room from its glass's UV2; every pattern filtered over the pixel's footprint | no measurable cost against dark glass (the rooftops on the RTX at 1080p, four views), no added flicker |
| `FellowWeathering3D` | years of weather on a scene's walls from their shape (milestone 190): streaks under every sill, hood, cornice and balcony, darker at their ends, damp at the walls' foot to a ragged tide line, a patina — the ledges found in a stack of heightfields around the camera, so a sill is seen under the cornice above it; no textures, no painting | GPU cost not measured yet (no GPU this milestone); 64 MB of layers at the defaults |
| `postfx/taa_v2_stability` | TAA that holds still (milestone 189): where the history is trusted, the more the jittered frame disagrees the more history is kept (stock's measure); moving pixels softened only where their history was clipped | the rooftops' buildings flickering by more than 3 levels 6.7-7.6 → 1.8-1.9 % of their pixels still, 8.0-9.6 → 1.6-1.9 % moving (stock's TAA 1.7-1.9 % and 2.2-2.5 %), sharper than both moving; PBR Lab 0.1-1.5 dB further from its ground truth |
| `upscaling/fsr3` | AMD FSR 3.1 upscaler in Godot's FSR 2 scaling mode (built from the FidelityFX SDK's source on the RenderingDevice): less ghosting and flicker than FSR 2.2, a quality mode within about 0.5 dB of native TAA | FSR 2.2's cost (Bistro at 50 %: 2.72 ms, TAA 4.13 ms); in motion at 2× error −9 to −24 %, flicker −10 to −14 % against FSR 2.2 (lavapipe); at 4K and 50 % the frame −46 to −48 % against native TAA, the pass 2.3 ms (milestone 111) |
| `streaming/textures` | texture streaming: VRAM-compressed textures load only their small mips; the rest is loaded on worker threads as the cameras need it and released when they no longer do, within a budget; the same images once loaded | Streaming Lab at 1080p: 3-77 MiB of its 384 MiB of textures resident, video memory 377-457 instead of 667 MiB, the first frame 838 → 103 ms; Sponza with a 256 MiB budget: video memory 1 626 instead of 2 597 MiB, no frame-time cost (milestone 113) |
| `shadows/virtual/*` | virtual shadow maps for the sun (milestone 255): pages of a clipmap around the camera allocated where the view's pixels look and drawn only when something over them changed, so a texel is about a pixel wide at every distance ([decision 0396](docs/decisions/0396-virtual-shadow-maps.md)) | a fence's slats, shutters' louvres and rooflines sharp where the cascades smear them; 128 MB; no page drawn at rest; on the RTX the square by day GPU 9.95 → 8.75-8.90 ms with the cascades no longer drawn beside it (milestones 256, 258: the static casters' layer kept apart; coarse pages kept, the fog and the smoke reading the map); soft from the sun's size, sharp at contact (milestone 259, [decision 0400](docs/decisions/0400-vsm-soft-shadows.md)); no cascades while the camera turns either (milestone 260, [decision 0401](docs/decisions/0401-vsm-near-band.md)); transparent surfaces ask for their pages too (milestone 262, [decision 0403](docs/decisions/0403-vsm-transparent-marks.md)); the pages no pixel asks for any more not made again for the people over them (milestone 263, [decision 0405](docs/decisions/0405-vsm-unasked-static.md)); casters under a texel left off a level (milestone 264, [decision 0406](docs/decisions/0406-vsm-min-caster-texels.md)); half the soft filter's taps under TAA (milestone 268, [decision 0410](docs/decisions/0410-vsm-soft-half-taps-temporal.md)); a view turned back to or cut to has its people's and banners' shadows from its first frame (milestone 270, [decision 0412](docs/decisions/0412-vsm-predict-dynamic.md)) |
| `raytracing/*` | hardware ray tracing (`VK_KHR_ray_query`): ambient occlusion, sun shadows, dynamic diffuse GI with probes (`gi_screen_gather`, milestone 167: its first bounce traced per screen probe; 168: its probes kept from frame to frame, its further bounces from its own probes), reflections | diffuse light against a path tracer: 0.29 stops off a pixel with the screen gather, from 0.94-1.10; on the RTX 0.26 stops (SDFGI 0.39, DDGI 1.05); its flicker halved (168) |
| `sdfgi/screen_gather` | diffuse GI without ray tracing (milestone 167): SDFGI's light gathered per screen probe, rays from each probe's surface through SDFGI's distance fields, in place of its world probes' interpolated light; the probes kept from frame to frame (168: no more flicker than SDFGI's); a history per pixel under a moving camera (191: `screen_gather_pixel_history`) | against a path tracer: 0.34 stops off a pixel (SDFGI 0.41; GI Lab 0.10 from 0.41, its room lit through a window 0.18 from 0.76), a quarter of SDFGI's light leak; +0.3 ms at 1080p |
| `sdfgi/follow_changes` | SDFGI follows the scene (milestone 256): its cascades voxelized again where the geometry or a material changed after they were placed — the windows lit at night, a door opened, a cart moved — instead of keeping the old light until the camera scrolls them away ([decision 0397](docs/decisions/0397-sdfgi-follows-changes.md)) | the lit windows' light bounced onto the facades and the ground at night; a frame's spike for each cascade voxelized again |
| `FellowGICover3D` | thin cloth in SDFGI (milestone 294): a box around curtains, awnings or banners with a coverage mask made from their meshes; SDFGI's rays and the screen gather's go past the cloth's cells where it is open and take its light where it covers ([decision 0437](docs/decisions/0437-gi-thin-covers.md)) | GI Arcade on lavapipe against the path tracer: its curtained gallery 1.6 stops too dark → 0.6 (0.89 → 0.38 stops off a pixel over its four cameras); without a cover nothing changes |
| `sdfgi/bounce_probe_visibility` | small rooms behind thin walls in SDFGI (milestone 328): a surface's bounce light only from the probes it sees through the distance field — none from the probes in the next room, outdoors or inside its walls; off by default, for interiors of small rooms ([decision 0480](docs/decisions/0480-sdfgi-bounce-probe-visibility.md)) | GI Rooms on lavapipe against the path tracer, with the screen gather: 1.48 → 0.87 stops off a pixel (a room lit only through a doorway +2.40 → +1.13, a corridor +1.60 → +0.47, a sealed closet's leak a third); GI Lab's larger room 0.14-0.19 stops darker |
| `FellowIESProfile`, `FellowIESTexture` | IES light profiles (milestone 315): a luminaire's photometry from its `.ies` file baked into an omni or spot light's projector — a downlight's scallops on the wall, a wall-washer's throw — within a fraction of a per cent of the file's intensities; a projector no longer needs the light's shadow ([decision 0467](docs/decisions/0467-ies-light-profiles.md)), and shapes the light's beam in the volumetric fog (milestone 316, [decision 0468](docs/decisions/0468-projectors-in-fog.md)) and its bounce light in SDFGI and VoxelGI (milestone 317, [decision 0469](docs/decisions/0469-projectors-in-gi.md)); ready-made in the FellowEngine menu, a light warning when its profile is made for another light (milestone 318); a SubViewport or an AnimatedTexture as a light's projector — light functions: caustics, flicker, a turning gobo (milestone 319, [decision 0471](docs/decisions/0471-light-functions.md)); a screen lighting the room with its picture (an area light's SubViewport texture, milestone 320, [decision 0472](docs/decisions/0472-screen-light.md)); a sun's light function — a canopy's dappled shade, its shafts in the fog and its bounce light in SDFGI, clouds' shadows (`FellowLightFunction3D`, milestones 321-324, decisions [0473](docs/decisions/0473-sun-light-function.md), [0474](docs/decisions/0474-sun-light-function-in-fog.md), [0476](docs/decisions/0476-sun-light-function-in-gi.md); the Mobile renderer too, milestone 327, [0479](docs/decisions/0479-sun-light-function-mobile.md)) | RTX, the osteria at 1080p: its six lights with profiles, the chandelier's projector a SubViewport, the sun's drifting clouds each within 0.15 ms of the frame without (milestone 323) |
| `BaseMaterial3D.sheen`, `.iridescence`, `shading/gltf_material_extensions` | materials (milestones 241, 248, 250): a sheen layer for cloth — velvet, wool, satin — as glTF's `KHR_materials_sheen` (Charlie distribution, energy kept from the base), with a texture; a thin film's iridescence (soap, oil, tempered metal, pearl: Belcour and Barla's model, `KHR_materials_iridescence`); glTF files read and written with their sheen, clear coat, anisotropy, IOR, specular, iridescence, transmission, volume and diffuse transmission extensions (glass: a refraction tinted by its colour, absorbing along its thickness), so assets from Blender, Substance or Sketchfab keep those layers and files requiring them load ([decision 0390](docs/decisions/0390-gltf-material-extensions.md)) | the sheen a few ALU on the materials using it; the extensions only at import |
| `shading/micro_shadows` | micro-shadows (milestone 272, [decision 0414](docs/decisions/0414-micro-shadows.md)): a material's AO shadows the sun's, the moon's and the lamps' light at grazing angles (Uncharted 4's micro-shadowing; milestone 273: the omni and spot lights) | the showcase's ashlar joints and setts' gaps dark under a grazing sun or moon instead of lit; the opaque pass the same; off by default (the showcase on) |
| `post/*` | motion blur, histogram and local exposure, contact shadows, sky atmosphere with aerial perspective, volumetric clouds with their shadows on the scene (milestone 168: their edges eroded into billows, traced in fine steps inside them; 257: cumulus standing as domes carved into bulges, [decision 0398](docs/decisions/0398-clouds-domes-and-moonlight.md)), bloom with lens dirt and flare, light shafts, sharpening, white balance, lens effects | the clouds' shadows 0.17 ms (Bistro) |

FellowEngine's work is in the Forward+ renderer. The Mobile and Compatibility renderers run every lab (milestone 49):
the Mobile renderer gives stock's images in stock's labs and runs FellowEngine's nodes, but draws no gas volumes; with
Compatibility the nodes that need a RenderingDevice step aside with a warning. Other GPUs are checked by simulating
them (`FELLOW_VULKAN_PROFILE`: Android's baselines, Intel, AMD, older NVIDIA, Apple M1), the Windows and Linux arm64
templates by running them under Wine and qemu ([decision 0150](docs/decisions/0150-platform-checks.md)); the web
template runs in a headless browser with threads, its image desktop OpenGL's.

In the editor (milestone 50, [decision 0151](docs/decisions/0151-editor-tools.md)) FellowEngine's nodes have icons and
gizmos (a gas volume's box with handles, emitters, water extents, shallow-water domains, streaming cells, the wind's
arrow, lightning's band, snow trackers), `.bvh` motion capture imports as animations, **Project > Tools > Split into
Streaming Cells** turns a level into a streamed world whose cells still show in the editor, and the debugger's
Monitors tab shows texture streaming, world streaming and motion matching. From milestone 52
([decision 0153](docs/decisions/0153-editor-idle-warnings-handles.md)) an untouched editor costs nothing unless
something in the scene moves (the 3D toolbar's **Animate** toggle stills FellowEngine's nodes), the nodes warn when they
cannot work where they are, every node's shape has handles, and every `rendering/fellow/*` setting has a tooltip.
Milestone 53 ([decision 0154](docs/decisions/0154-editor-scene-open-presets.md)): scenes with FellowEngine's nodes open
again without recompiling their shaders, and the 3D toolbar's **FellowEngine** menu adds ready-made, wired-up setups.

## Building

FellowEngine builds like Godot 4.7 ([compiling docs](https://docs.godotengine.org/en/stable/engine_details/development/compiling/index.html)):

```
scons platform=windows target=editor           # the editor
scons platform=windows target=template_release # an export template
```

Windows templates also build with MinGW-w64, Linux arm64 ones with GCC's cross-compiler, and Android's and the web's
with the NDK and Emscripten, in containers: `benchmarks/tools/platforms/platforms.sh build windows|linux-arm64|android|web`
(see its README).

The work happens on the `fellow/geometry` branch. The other `fellow/*` branches are earlier stages it grew from.

## Benchmarks

`benchmarks/` holds FellowBench: a Godot project with the labs used for every measurement (Sponza, Bistro, City, Lights,
PBR, Foliage, Stress, Crowd, Physics, Fire, Burn, Fluid, Water, Rain, Wind...). It also has the runner
`run_benchmarks.py`, which runs builds A/B in alternating order with heat soak, telemetry, per-camera statistics and pass
timestamps, plus analysis tools. See [benchmarks/README.md](benchmarks/README.md).

## Documentation

* [FELLOWENGINE_CHANGELOG.md](FELLOWENGINE_CHANGELOG.md): what each milestone added and measured (Godot's own changelog is [CHANGELOG.md](CHANGELOG.md)).
* [docs/FELLOWENGINE_OPTIONS.md](docs/FELLOWENGINE_OPTIONS.md): every setting and node, with its cost.
* [docs/decisions/](docs/decisions/): one record per change, covering the problem, the change, the measurements and
  the decision, including what was tried and rejected.
* `docs/fellow_milestoneN_report.md`: the milestone reports.
* [docs/fellow_aaa_readiness.md](docs/fellow_aaa_readiness.md): an assessment of FellowEngine's readiness for AAA
  production — what is ready, what is missing, and a path.
* [AGENTS.md](AGENTS.md): for AI agents working on the engine; [tools/fellow_agent/](tools/fellow_agent/README.md):
  the toolkit agents use to render, describe, check and measure a project's scenes from the command line;
  [tools/fellow_regression/](tools/fellow_regression/README.md): the image regression suite run before a change.

## Credits and license

FellowEngine is built on [Godot Engine](https://godotengine.org) by Juan Linietsky, Ariel Manzur and the Godot
contributors, released under the MIT license ([LICENSE.txt](LICENSE.txt), [COPYRIGHT.txt](COPYRIGHT.txt)).
FellowEngine's own changes are released under the same MIT license. This fork is not affiliated with or endorsed by the
Godot Foundation. The benchmark assets are not in the repository, and `benchmarks/scripts` fetches them. They keep their
own licenses: Intel New Sponza (CC BY 4.0, Intel) and Amazon Lumberyard Bistro (CC BY 4.0, Amazon Lumberyard / NVIDIA
ORCA), both shown in the showcase images.
