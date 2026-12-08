# Setting a canvas's `width` does not reset the context's transform

Measured on 8 December 2026 by the landing session against Chromium 158,
`main` at `3b6e1d5`. A canvas 20 by 20, `x` its 2D context:

```js
x.translate(3, 3); c.width = 20; x.fillStyle = '#00f'; x.fillRect(5, 5, 8, 8);
```

| the pixel | here | Chromium |
| :--- | :--- | :--- |
| (5, 5) | `0,0,0,0` | `0,0,255,255` |
| (13, 13) | `0,0,255,255` | `0,0,0,0` |

The rectangle is drawn at (8, 8): the translation is still there. It is the
same with `c.width = 21`. HTML, "the canvas element": setting `width` or
`height`, to any value and to the one it has, resets the rendering context
to its default state. The bitmap is cleared here and the clip is dropped;
the transform stays. Whether `fillStyle`, `filter`, `globalAlpha`, the
line styles and the saved states are reset was not asked.

**Status:** Done in Phase 941 ([phase](../phases/941-canvas-resize-resets-context.md), [finding](../findings/941-canvas-resize-resets-context.md), PR #941). Setting `width`/`height` (via IDL setter or content attribute mutation, including to the same value or removing a present attribute) now resizes the bitmap and resets the full 2D rendering context state (transform, path, clip, saved stack, `filter`, paints, shadows, text/line/smoothing properties, and the four mirrored own JS properties) on both `HTMLCanvasElement` and `OffscreenCanvas`, while keeping `OffscreenCanvas.transferToImageBitmap()` bitmap-only. Verified against Chromium 158 (`131` lines mended, `0` lost across `156` lines).
