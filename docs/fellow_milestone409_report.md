# FellowEngine — milestone 409 report (FellowGodot's icon)

Status: **FINAL** (2026-12-12). Branch `fellow/geometry`. Decision 0566. The cloud container, with VectorCraft on the
owner's computer for the drawing; no GPU.

## What

The owner asked for FellowGodot's own icon: Godot's with a lamb drawn in. The lamb was drawn in VectorCraft over
Godot's `misc/logo/icon.svg`:
* white wool with a dark outline;
* a dark face with white eyes, ears and a tuft;
* four legs, in front of the logo's lower right.

The SVG is the source of every icon file:
* the window icon (`main/app_icon.png`);
* the Windows executables' icons: `godot.ico`, and `godot_console.ico`, whose terminal badge moved to the lower left;
* the macOS editor bundle's `GodotLG.icns`;
* `misc/logo/icon.png`.

The VectorCraft document is also on the owner's computer, in `Downloads\FellowGodot_icon\`.

## Checks

* The sizes from 16 to 512 pixels were looked at. From 32 up the lamb reads.
* The editor builds with the new window icon and starts.
* The regression suite was not run: no picture it renders uses these files.

## Next

* If wanted: the editor's small icons (`editor/icons/Godot.svg`), the boot splash, and the name in the title bar.
