# Stage 3 — optimized planar reflections

The GLES renderer renders the existing mirror and water planes at 75% of
the **internal 3D viewport** per dimension, rather than the desktop resolution.
The existing maximum dimension cap still applies. A conservative scissor
rectangle limits reflection rasterization to the projected mirror bounding box,
with an eight-texel guard band. The full viewport, reflected camera, oblique
near clip, per-frame animation and sampling coordinates remain unchanged.
A mirror straddling the near plane uses its full reflection target. No
reflection is reused across frames and no additional mirror is dropped.

Controls:
- `LT_GPU_REFLECTION_SCALE=1`: match the internal 3D viewport.
- `LT_GPU_REFLECTION_SCALE=0.5`: lower-resolution reflections.
- `LT_GPU_REFLECTION_MAX=768`: cap longest side (existing switch).
- `LT_GLES_REFLECTION_NOSCISSOR=1`: keep resolution optimization but disable cropping.
- `LT_GLES_LEGACY_REFLECTIONS=1`: restore previous full-size/capped reflections.
- `LT_GLES_REFLECTION_TRACE=1`: log target and crop sizes periodically.

No game assets changed. Test water, mirrors and the Helsinki moon/reflection
with default and legacy settings at the same camera pose.
