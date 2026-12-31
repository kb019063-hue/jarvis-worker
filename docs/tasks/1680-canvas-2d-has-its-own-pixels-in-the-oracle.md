# Canvas 2D drawing has no pixels of its own in the oracle

`ROADMAP.md` row 8 (render conformance) says what is missing in its own words:
*"Canvas has `toDataURL`/`toBlob` and the 2D/WebGL clears but not full visual
comparisons"*. The pixel oracle reads every page of
`tests/render/reftests.json` with a PNG decoder of its own, and before
[Phase 1680](../phases/1680-canvas-2d-drawing-in-the-pixel-oracle.md) a canvas
page in that corpus asked one question — is the canvas a solid colour — so a
regression in clipping, transforms, path filling, dashes, `putImageData`,
`drawImage`, patterns or compositing would have changed no recorded pixel.

**Done in Phase 1680** ([phase](../phases/1680-canvas-2d-drawing-in-the-pixel-oracle.md),
[finding](../findings/1680-the-oracle-measured-the-clears-and-not-the-drawing.md)):
three pages and 37 assertions are part of the corpus now, every colour computed
from the specification rather than recorded from the engine —

- `canvas_2d_clip_transform_gradient_hole_copy` (16): `clip()`, `translate` +
  `scale`, a hard-stop `createLinearGradient`, an even-odd path with a hole,
  and `clearRect`;
- `canvas_2d_stroke_rotate_imagedata_dash_pattern` (15): a 2px `strokeRect` on
  half-pixel coordinates, a 90° rotation, `putImageData`, `drawImage` of
  another canvas, `setLineDash`, a non-zero union of two rectangles, and a
  repeated `createPattern`;
- `canvas_2d_copy_clears_the_clip` (6): `globalCompositeOperation = 'copy'`
  wipes what the clip held before and keeps only the source.

`make render-conformance` reports **98/98 pages match their reference pixels**.

## Still open

- **Anti-aliased edges are not measured.** Every assertion here lands on a
  pixel the operation covers wholly; a curve, a diagonal or a fractional edge
  is a blend, and the corpus has no tolerance model for one. `arc`,
  `ellipse`, `roundRect` corners, line joins and `shadowBlur` are therefore
  unmeasured.
- **`globalAlpha` and the blend modes** (`multiply`, `screen`, `overlay`, …)
  are unmeasured: their results are exact in theory but land on rounding
  boundaries at common alphas, and asserting `127` or `128` would pin the
  engine's rounding rather than the standard's arithmetic.
- **Text on a canvas** is not compared — the corpus is font-independent by
  design, and glyph shape is not compared anywhere.
- **WebGL** has a clear-colour page and nothing else.
- **`toDataURL`/`toBlob`** are measured by `tools/conformance/canvas_to_data_url.py`,
  which is about the encoding of a canvas's bytes, not about what was drawn.

## Files

`tests/render/reftests.json`, `tools/conformance/render_check.py` (the reader
and the assertion kinds), `ROADMAP.md` row 8.

## A revert took it, and Phase 1722 put it back

This file, its phase, its finding and its three pages were removed from `main`
by `3cd387b45`, a revert of the merge of pull request #1691 that restored the
tree of `74a938c` and with it every commit landed after that tree.
[Phase 1722](../phases/1722-globalalpha-the-blend-modes-and-webgl-drawing.md)
([finding](../findings/1722-the-revert-took-the-pages-with-it.md)) restores all
four and adds three more pages: `globalAlpha`, the seven separable blend modes
over a painted backdrop, and WebGL's primitive assembly and scissor box. Two of
the four gaps below — `globalAlpha`/the blend modes, and WebGL beyond a clear —
are closed by it; anti-aliased edges and canvas text are still open.
