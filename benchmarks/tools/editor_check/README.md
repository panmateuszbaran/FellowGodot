# Editor check (milestone 50)

FellowEngine's editor support (`modules/fellow_editor`, decision 0151) checked in a real editor:

```
python run_editor_check.py --godot <editor binary> --out <new directory> [--headless]
```

copies `project/` to `<out>/project`, opens it in the editor, and lets its plugin
(`project/addons/fellow_editor_check/plugin.gd`) check, once the first import is done:

* the icons of the 23 FellowEngine classes in the editor's theme;
* `walk.bvh` imported by the `fellow.bvh` importer as an `Animation` (its tracks, the hips' first position, its length);
* `gizmos.tscn`: one FellowEngine gizmo on each of nine nodes (milestone 72: a `FellowTraversal3D`'s heights), and a
  picture of the 3D view (`gizmos.png`, not with `--headless`);
* `split.tscn`: Project > Tools > Split into Streaming Cells run through its menu item and dialog on 40 boxes; the
  cells, their scenes, their owner, what is left in the level; the cells' content shown in the editor; the saved
  level (no box in it);
* milestone 66: Project > Tools > Bake Streaming Proxies on the cells the split made: a proxy for each, owned by the
  level and saved with it (`stream_back.gd` then checks them shown while their cells are unloaded, hidden once loaded);
  milestone 127: the boxes' material has a texture, and each proxy's file has its baked texture; milestone 137: two
  levels of groups (the dialog's levels), the coarser one the groups' proxies' visibility parent, reported;
* milestones 129-130: Project > Tools > Bake HLOD on a FellowHLOD3D over a MultiMesh of a mesh in a file and six
  meshes of it in one cell: the impostor and the merged proxy baked into files beside the scene, in the node's
  `impostors` and `merged_proxies` and saved with the scene;
* the Performance monitors;
* milestone 58: the terrain's brush on `idle/FellowTerrain3D.tscn` — its toolbar shown with the terrain selected, a
  Raise stroke dragged with the mouse, paint strokes (the first making the splat map), each undone and redone (the
  images exactly as before and after); the FellowEngine menu's setups, the terrain's among them, added without a
  configuration warning and undone.
* milestone 318: the lights' warnings for an IES profile's texture made for the other kind of light or another spot
  angle (five cases); the IES downlight and spot light among the menu's setups; `idle/IESLights.tscn` for `--perf`.
* milestone 321: `FellowLightFunction3D`'s warnings (not under a DirectionalLight3D, no texture; three cases); the sun
  with a light function among the menu's setups.
* milestone 467: the menu's Motion Warping setup — its clip previewed in the editor (the body must not move), the setup
  saved as `warp_setup.tscn`; `warp_back.gd` then plays it as a game, its wall and marker raised 0.5 m (`WARP_BACK
  {json}`: the body on the marker at the window's end, within a millimetre).

It prints `EDITOR_CHECK {json}` and quits; then `stream_back.gd` loads the saved level in a game and streams it back
(`STREAM_BACK {json}`: every box where it was), and `warp_back.gd` plays the saved Motion Warping setup.
`editor_check.json` in `--out` has all three, the editor's errors and the exit codes; the script exits 1 on any
failure. `--plain N` opens the project without the check and quits after N frames (the editor's own log);
`--editor-args=--verbose` passes arguments to the editor.

The class reference is checked with the editor's `--doctool` into a copy of the docs, compared with the repository's
(`git diff --no-index`; job f340 in the milestone 50 report).
