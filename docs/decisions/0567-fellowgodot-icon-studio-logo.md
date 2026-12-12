# 0567 — FellowGodot's icon with the studio's logo

Status: **KEEP** · Branch `fellow/geometry` · Files: `misc/logo/icon.svg` (the source), `misc/logo/icon.png`,
`main/app_icon.png` (the window icon), `platform/windows/godot.ico` and `godot_console.ico` (the executables' icons),
`misc/dist/windows/icon_console.svg`, `misc/dist/macos_tools.app/Contents/Resources/GodotLG.icns`,
`misc/logo/LICENSE.txt` · Asked by the owner · Replaces [0566](0566-fellowgodot-icon.md)'s lamb

## Problem

Milestone 409's icon put a cartoon lamb in front of Godot's. The owner did not like the tuft on its head (white balls)
and asked for something in the style of the studio's logo. A redrawing of that logo in flat facets was rejected as
"deforming" it. The owner then asked for either a clear lamb or the original logo, and chose the original logo from
the two.

## Change

* **The source.** Godot's icon (Andrea Calabró's, CC BY 4.0) with FellowSheep's logo at its lower right. The logo is
  a sheep's head in a diamond, the owner's PNG: cropped to its pixels, not redrawn and not recoloured.
  * 420 units wide; right and bottom edges at 1012 of 1024. It clears Godot's right eye.
  * Inside the SVG it is one PNG of 800 pixels, about twice its size at 1024. It is embedded as base64
    (`xlink:href`); both librsvg and Godot's own SVG loader (ThorVG) draw it.
  * An 11-unit white outline round the logo's silhouette sets it off from Godot's blue and from dark backgrounds.
    The outline is outside the silhouette and under the logo, so no pixel of the logo changes. It follows the
    largest connected part, so the logo's loose specks get no outline of their own.
* **The console executable's icon** keeps its terminal badge at the lower left, as in 0566.
* **The rasters** are made from the SVGs: `rsvg-convert` at 1024, then scaled down with Lanczos:
  * PNG at 256 and 128;
  * ICO with 16, 32, 48, 64, 128 and 256;
  * ICNS from 16 to 1024.
* **The license file** says what changed. The logo is its owner's and is not under Godot's logo's CC BY.

Rejected:
* the faceted redrawing of the logo;
* a new lamb, drawn clearly (a white fleece, a dark face with its ears out, four legs), shown beside this one. The
  owner picked the logo.

## Checks

* The sizes from 16 to 512 were looked at on light and dark backgrounds. From 32 pixels up the logo's diamond and
  sheep read; at 16 it is a coloured diamond.
* Godot renders `icon.svg` with the logo in it (`Image.load_svg_from_buffer`).
* The editor builds with the new window icon and starts (`--version`).
* The regression suite was not run: no picture it renders uses these files.

## Decision

KEEP.
