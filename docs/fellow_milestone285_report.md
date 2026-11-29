# FellowEngine — milestone 285 report (the showcase's walls under Compatibility)

Status: **FINAL** (2026-11-29). Branch `fellow/geometry`. Decision 0425. No GPU needed.

* Gap analysis m273 left the Compatibility renderer unable to draw the showcase: its façade shader's `textureQueryLod()`
  is high-end only. Under Compatibility (`CURRENT_RENDERER`) the parallax's fade level now comes from the derivatives
  and the texture's size; Forward+ and Mobile compile the same code as before.
* The showcase's 14 shaders compile under Forward+, Mobile and Compatibility (a scratch script, lavapipe and llvmpipe's
  OpenGL); before, the façade shader failed under Compatibility.
