# 0609 — the people's materials baked into an export

Status: **KEEP** (a script hook of the shader baker; the showcase's people use it) · Branch `fellow/geometry` · Code:
`editor/export/shader_baker_export_plugin.{h,cpp}`, `showcase/scripts/fellow_person.gd`,
`showcase/scripts/rooftops_crowd.gd` · Check: a copy of the showcase exported with Godot's shader baker (Linux, the
release template) with and without the hook, each run from an empty shader cache on lavapipe.

## Problem

The first start of an exported game compiles every shader variant its shader cache does not hold, from GLSL on the
render thread and the workers. Godot's shader baker fills that cache at export, but only with the shaders of resources
in the export. The showcase dresses its people at run time. `FellowPerson._materials` duplicates each imported
material and gives it skin, hair, eye and cloth features (scattering, dual specular, the hair's fibres, sheen and more),
so no resource of the export holds those materials. Milestone 343 found that on the RTX, 65 % of the exported showcase's
20-40 s first frame was the render thread compiling such materials' variants. Decision 0171's baker hook covers shaders
that C++ nodes make, not materials that a script makes.

## Change

* **The hook.** For each node of an exported scene, the baker asks the node's script for a static
  `_fellow_bake_materials()`. If the function exists, the baker bakes the shaders of the materials it returns, each
  `next_pass` too, as it bakes a material resource's.
* **The showcase.** `FellowPerson.bake_materials()` dresses every person under `res://people/` once, as `dress()`
  dresses them, and returns their materials. Materials that differ only in their parameters (dyes, hair tints) share a
  shader, so one dress each covers the crowd. Work that changes textures or meshes but not shaders is skipped while
  baking: the traced fibres and the coverage-keeping mipmaps. `rooftops_crowd.gd`, which `rooftops.tscn` holds, returns
  these materials from its hook.
* **`FellowPerson` is a `@tool` script.** A first version was not. In the editor a script that is not a tool keeps its
  static variables uninitialised: `hair_mode`, `skin_dual_specular` and the rest read as zero or false. The materials
  made at export then lacked most of the skin's, hair's and cloth's features, and their shaders were not the game's.
* **The baker's memory.** It builds the sources of every variant it will compile before compiling any of them, and
  holds them until each task runs. As Strings that is four bytes a character, and the Forward+ scene shader's sources
  are long. The queued sources are now held as UTF-8 and made Strings again inside the task. Before this, the copy's
  export with the hook was killed at 6.2 GB of the container's 7.

## Measurements

The copy holds the people, the scripts and a scene that dresses the cast as the crowd does. It was exported with the
baker and the release template, which must be built from the editor's commit (see below). Each run started from an empty
`user://shader_cache` on lavapipe (2 vCPUs):

| | Forward+ shader groups baked | variants compiled in the first 30 frames | their compile time | 30th frame |
|---|---:|---:|---:|---:|
| without the hook | 57 | 150 | 37.3 s | 120.3 s |
| the hook, `FellowPerson` not a tool | 63 | 120 | 32.2 s | 126.5 s |
| **the hook** | **72** | **0** | **0** | **107.6 s** |

The rest of the time to the 30th frame is lavapipe compiling the pipelines (LLVM on the CPU). On a GPU the driver
compiles those, and decisions 0171 and 0500 deal with them. The export took 194 s instead of 137 s, at a peak of
5.9 GB instead of 5.3 GB.

**Found: the baked shaders are keyed by the engine's commit.** Their groups' hashes include `GODOT_VERSION_HASH`. The
first runs here used a template built one commit before the editor, and missed every baked shader, the engine's own
too: no cache load at all. Rebuilt from the same commit, the template loaded them. An export only gains from the baker
with a template from the editor's commit.

**On the RTX** (milestone 468, job m468c, five cold starts each, decision 0500's option on): the first frame at a
median of 13.6 s with the hook, 15.3 s without; with the option off no difference shows (decision 0623).

The suite does not export and draws no showcase. The engine's rendering is unchanged: only the editor's export plugin
changed.

## Decision

KEEP. The hook is opt-in: a script without the function bakes nothing more.

Rejected:

* Material resources of the people's dressed materials saved into the showcase. They would have to be made again
  whenever `fellow_person.gd` changes a feature, and a stale one is baked without warning.
* Baking only from the crowd's live nodes at export: the baker visits scenes as saved, not run.
