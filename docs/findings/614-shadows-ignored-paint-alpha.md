# Finding 614: a transparent gradient cast an opaque shadow

A shadow is derived from the alpha of the painted source, not just the shape's
geometric coverage. A fully transparent gradient rectangle with an offset red
shadow left an opaque red rectangle. Semi-transparent source paint, images and
glyphs suffered the same error; `globalAlpha` was also multiplied twice into
captured shapes. A non-transparent shadow with neither blur nor offset painted
an unwanted copy underneath the source.

Phase 614 traces these paths to `ShadowCapture` and corrects the captured alpha
and replay. Its suite and Skia comparison, and the remaining clipping and
bounds limitations, are described in `docs/phases/614-canvas-shadow-alpha.md`.
