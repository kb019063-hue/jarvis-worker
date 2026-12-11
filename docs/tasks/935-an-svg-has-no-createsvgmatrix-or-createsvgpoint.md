# An `<svg>` has no `createSVGMatrix()` or `createSVGPoint()`, a matrix has five methods of eleven, and `getBoundingClientRect()` of what is in an `<svg>` is empty

**Fixed in Phase 943** ([phase](../phases/943-six-more-methods-a-point-and-the-box-of-what-is-drawn.md),
[finding](../findings/943-the-svg-had-no-factory-six-methods-and-no-box.md)):
every line of the table below is answered as Chromium 158 answers it,
pinned by `tools/conformance/verify_svg_ctm.py` (100/100 probes against
the same reference) and `tests/suites/943-six-matrices-svg-points-and-what-is-drawn.cpp`.
The "after" column is this engine since that phase.

What is left beside Phase 920, measured on 8 December 2026 by the landing
session against Chromium 158, on `main` at `3b6e1d5` with #920 (78
questions; 21 as Chromium has them before it and 67 with it, none lost:
`getCTM()` and `getScreenCTM()` of 28 elements in nested viewports all
agree, and a matrix has `inverse()`, which throws `InvalidStateError` of
one that has none).

| asked | here | Chromium | after Phase 943 |
| :--- | :--- | :--- | :--- |
| `typeof svg.createSVGMatrix`, `typeof svg.createSVGPoint` | `undefined`, `undefined` | `function`, `function` | `function`, `function` |
| a matrix's `inverse`, `multiply`, `translate`, `scale`, `rotate` | functions | functions | functions |
| its `scaleNonUniform`, `flipX`, `flipY`, `skewX`, `skewY`, `rotateFromVector` | `undefined` | functions | functions |
| `typeof DOMMatrix` | `undefined` | `function` | `function` |
| `getBoundingClientRect()` of a `<rect x=1 y=2 width=10 height=10>` in a nested `<svg x=30 y=40>`, the outer one at (10, 20) | `0 0 0 0` | `41 62 10 10` | `41 62 10 10` |
| `getBoundingClientRect()` of that nested `<svg>` | `0 0 0 0` | `40 60 17 17` | the union of what is drawn in it — `41 62 10 10` on this page (the rect is all there is), `40 60 17 17` when the content fills the viewport, as the phase measured |

Without `createSVGPoint()` a page cannot do what `getScreenCTM().inverse()`
is for: carrying a pointer's position into an element's own coordinates
(`p.matrixTransform(m)`).

**Still open:** nothing in this table. What the phase records as left
beside it: `DOMMatrix`'s 3D members and `…Self` variants,
`DOMMatrix.multiply`'s dictionary argument, and `getClientRects()` of SVG
geometry (the phase's "What is left").
