# 0443 — SSIL's storage images declared as the RGBA16F they are

Status: **KEEP** (stock code; no setting: an undefined use made defined, the frame unchanged on lavapipe) · Branch
`fellow/geometry` · Code: `servers/rendering/renderer_rd/shaders/effects/ssil.glsl`, `ssil_blur.glsl`,
`ssil_interleave.glsl` · Check: the Khronos validation layer 1.4.335 (core) on the RTX 5070 Ti laptop (job m297c2), the
regression suite on lavapipe

## Problem

The validation layer built for decision 0442 (newer than the cloud's 1.3.275) warned in every frame with SSIL: "the
storage image descriptor ... is accessed by a OpTypeImage that has a Format operand Rgba16 (equivalent to
VK_FORMAT_R16G16B16A16_UNORM) which doesn't match the VkImageView ... format (VK_FORMAT_R16G16B16A16_SFLOAT). Any loads
or stores with the variable will produce undefined values to the whole image". Stock Godot's SSIL declares its
deinterleaved input, its output and its blur's and interleave's outputs `rgba16` — 16-bit UNORM — while
`ss_effects.cpp` makes every one of those textures `R16G16B16A16_SFLOAT` (FellowEngine's SSIL history images were
already declared `rgba16f`).

## Change

The four declarations `rgba16f`. A driver that takes the format from the view (as the RTX and lavapipe evidently do:
SSIL looked right on both) draws the same; one that takes it from the shader no longer writes half floats as UNORM.

## Measurements

The regression suite on lavapipe: 52 of 52 scenes exact (`gi_cover` within its 1-level tolerance), the template's
pictures the editor build's.

## Decision

KEEP: valid Vulkan for SSIL on every driver.
