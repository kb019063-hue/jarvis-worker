# Canvas 2D has pixels of its own in the pixel oracle

`ROADMAP.md` row 8 said what was missing in its own words: *"Canvas has
`toDataURL`/`toBlob` and the 2D/WebGL clears but not full visual comparisons"*.
The pixel oracle reads every page of `tests/render/reftests.json` with a PNG
decoder of its own; before [Phase 1722](../phases/1722-the-canvas-corpus-restored-and-extended.md)
a canvas page in that corpus asked one question — is the canvas a solid colour.

**Done in Phase 1722**: six pages and 54 assertions over clipping, transforms,
gradients, even-odd filling, `clearRect`, stroke geometry, rotation,
`putImageData`, `drawImage`, dashes, path unions, patterns, `copy`,
`globalAlpha`, the seven separable blend modes and WebGL's primitive assembly
and scissor box. Every expected colour is computed from the specification rather
than recorded from the engine. `make render-conformance` reports 101/101 pages.

The same phase restored the three pages an earlier attempt (pull request #1680)
had added and `3cd387b45` — a revert that restored an older tree — removed, with
the phase, finding and task files it had come with.

## Still open

- **Anti-aliased edges.** A curve, a diagonal or a fractional edge is a blend,
  and this corpus asserts exact pixels with no tolerance model. `arc`,
  `ellipse`, `roundRect` corners, line joins and `shadowBlur` are unmeasured.
- **Canvas text.** Not compared anywhere: the corpus is font-independent by
  design and glyph shape is not compared.
- **WebGL** is a clear and a triangle with a scissored clear. Shader semantics,
  textures, depth tests and blending modes on the GL side are not compared.
- **`toDataURL`/`toBlob`** are measured by
  `tools/conformance/canvas_to_data_url.py`, which is about the encoding of a
  canvas's bytes rather than about what was drawn.

## Files

`tests/render/reftests.json`, `tools/conformance/render_check.py` (the reader
and the assertion kinds), `ROADMAP.md` row 8.
