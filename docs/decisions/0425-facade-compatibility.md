# 0425 — The showcase's façade shader under the Compatibility renderer

Status: **KEEP** (a fix: the showcase's shader only) · Branch `fellow/geometry` · Code:
`showcase/rooftops/shaders/facade_pbr.gdshader` · Check: every showcase shader compiled under the three renderers (a
scratch script loading each on a box or as the sky; lavapipe for Forward+ and Mobile, llvmpipe's OpenGL for
Compatibility)

## Problem

Gap analysis m273: the Compatibility renderer could not draw the showcase — its façade shader (the town's walls) calls
`textureQueryLod()` to fade the relief's parallax out with the height texture's mip level, and Godot's shading language
allows that function on the high-end renderers only ("Built-in function textureQueryLod(sampler2D, vec2) is only
supported on high-end platforms"; the material failed to compile, the walls drew with the error material).

## Change

Under the Compatibility renderer (the shader preprocessor's `CURRENT_RENDERER`), the level comes from the texture
coordinates' derivatives and the texture's size — log₂ of the larger footprint, as the hardware's isotropic level —
instead of `textureQueryLod()`. Forward+ and Mobile compile the shader as before (the same code: their pictures do not
change).

## Checks

* The façade shader alone on a box: Compatibility logged the error above before, nothing after; Forward+ and Mobile no
  errors before or after.
* The showcase's 14 shaders (13 spatial, the sky) loaded together under each renderer: no shader errors in any.
* Not checked here: the whole showcase under Compatibility (its textures are not in the repository; FellowEngine's
  RenderingDevice effects are off there by design).

## Decision

KEEP.
