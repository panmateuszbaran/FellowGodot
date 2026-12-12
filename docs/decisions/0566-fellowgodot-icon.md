# 0566 — FellowGodot's icon: a lamb in front of Godot's

Status: **SUPERSEDED** by [0567](0567-fellowgodot-icon-studio-logo.md) · Branch `fellow/geometry` · Files: `misc/logo/icon.svg` (the source), `misc/logo/icon.png`,
`main/app_icon.png` (the window icon), `platform/windows/godot.ico` and `godot_console.ico` (the executables' icons),
`misc/dist/windows/icon_console.svg`, `misc/dist/macos_tools.app/Contents/Resources/GodotLG.icns`,
`misc/logo/LICENSE.txt` · Asked by the owner

## Problem

The fork's editor and its executables showed stock Godot's icon. Next to a stock Godot on the same machine nothing told
them apart.

## Change

* **The source.** Godot's icon (Andrea Calabró's, CC BY 4.0) with a lamb in front of its lower right, drawn in
  VectorCraft:
  * white wool (eight ellipses united) with a 16-unit outline in the logo's dark grey (#414042);
  * a dark face with two white eyes, two ears and a tuft;
  * four legs.

  The lamb is over the jaw and the teeth band, below the right eye. At 32 pixels and above it reads as a lamb; at 16 it
  is a white patch.
* **The console executable's icon** keeps its terminal badge, moved to the lower left so the lamb shows beside it.
* **The rasters** are made from the SVGs with `rsvg-convert`, each size rendered on its own:
  * PNG at 256 and 128;
  * ICO with 16, 32, 48, 64, 128 and 256 (PNG entries);
  * ICNS from 16 to 1024.
* **The license file** says what was changed, as CC BY asks; the changed work is under the same license.

Not changed:
* the editor's small `Godot.svg` (16 pixels, in its menus);
* the export platforms' logos;
* the macOS export template's icon (a game's);
* the boot splash.

## Checks

* The editor builds with the new window icon (`main/app_icon.gen.h`) and starts (`--version`).
* The sizes were looked at side by side.
* The regression suite was not run: no picture it renders uses these files.

## Decision

KEEP, then replaced (milestone 410): the owner asked for the studio's own logo in place of the lamb
([0567](0567-fellowgodot-icon-studio-logo.md)).
