# FellowEngine — milestone 410 report (the icon with the studio's logo)

Status: **FINAL** (2026-12-12). Branch `fellow/geometry`. Decision 0567 (replaces 0566's lamb). The cloud container;
no GPU.

## What

The owner found milestone 409's lamb unlike the studio's logo; its tuft was two white balls. A faceted redrawing of
the logo was rejected: "don't deform my logo". The owner then asked for either a clear lamb or the original logo.

Two versions were shown side by side:
* **A**: the logo unchanged;
* **B**: a new lamb with a white fleece, a dark face with its ears out and four legs.

The owner chose A.

The icon is now Godot's with FellowSheep's logo at its lower right:
* The logo is the owner's PNG, cropped to its pixels, not redrawn and not recoloured. It is embedded in
  `misc/logo/icon.svg` at 800 pixels.
* An 11-unit white outline runs outside its silhouette.

Every icon made from the SVG was regenerated:
* the window icon;
* `icon.png`;
* the Windows executables' ICOs (the console one keeps its terminal badge at the lower left);
* the macOS editor bundle's ICNS.

`misc/logo/LICENSE.txt` says the logo is its owner's, outside the CC BY of Godot's logo.

## Checks

* The sizes from 16 to 512 were looked at on light and dark backgrounds.
* Godot's own SVG loader draws the embedded logo.
* The editor builds and starts.
* The regression suite was not run: no picture it renders uses these files.
