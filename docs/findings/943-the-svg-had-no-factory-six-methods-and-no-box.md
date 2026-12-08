# Finding 943 — the svg had no factory, six methods, and no box

**Severity:** a page cannot build or carry a matrix, and measures nothing
inside an `<svg>`. Without `createSVGMatrix()`/`createSVGPoint()` the
pointer script the row is about — `p.matrixTransform(el.getScreenCTM()
.inverse())` — is a `TypeError` at its first call, six of the matrix's
eleven operations (`scaleNonUniform`, `flipX`, `flipY`, `skewX`, `skewY`,
`rotateFromVector`) are `TypeError`s too, `typeof DOMMatrix` is
`undefined` where SVG 2 §7.6 points pages at it, and `getBoundingClientRect`
of a `<rect>` or a nested `<svg>` answers `0 0 0 0` — a page laying out
against what a script measures (a tooltip on an SVG element, a hit region
over drawn content) gets nothing to lay out against.

**Found by:** the landing session's measurement of task 935's table
against Chromium 158 (`docs/tasks/935-an-svg-has-no-createsvgmatrix-or-
createsvgpoint.md` carries the whole table: two `undefined` factories, six
missing methods, `DOMMatrix` absent, two empty boxes — "Still open: all
of it"). Phase 920 had left exactly these open and said so in its
write-up.

**What changed:** `createSVGMatrix()` and `createSVGPoint()` landed on
SVGSVGElement (a `<rect>` throws, as Chromium's does), with `SVGPoint`'s
writable `x`/`y` and `matrixTransform` taking an `SVGMatrix` by brand and
answering a fresh point. The six methods landed beside the five of phase
920, one definition shared with `DOMMatrix` so each answers a fresh matrix
of the class it was called on; all post-multiply, and `rotateFromVector`
throws `InvalidAccessError` whenever either component is zero — measured:
`(0,1)`, `(1,0)`, `(0,0)` and a `1e-320` that the `float` conversion
zeroes, all four. `DOMMatrix` landed as the six-value matrix with `is2D`,
a constructor taking nothing, six numbers or row-major sixteen (the
sixteen answering not 2D), `fromMatrix` reading `a`..`f` with their
`m11`.. aliases, and the shared operations. `getBoundingClientRect` of
SVG geometry now answers the box of what is drawn — mapped to the page
through the root's place on it — for a `<rect>` its own geometry through
the full chain, for a nested `<svg>` the union of its children (an empty
one its viewport's origin with no size), the outermost `<svg>` keeping its
layout box (Phase 943).

**What this does not fix:**

- `DOMMatrix`'s 3D members (`m13`..) and the `…Self` variants and
  `fromFloat32Array`/`fromFloat64Array` are not here; the interface is
  the 2D half, recorded in the phase's "What is left" rather than
  guessed at.
- `DOMMatrix.multiply` takes the brand check `SVGMatrix.multiply` has,
  not the dictionary form the modern spec spells.
- `getClientRects()` of SVG geometry is still layout's answer (empty),
  where the browser returns the drawn box's rects.
- The row's nested-`<svg>` line `40 60 17 17` is what the content-union
  rule answers when the content fills the viewport (reproduced against
  the reference in the phase); on the row's own page — a rect at
  `(1,2,10,10)` — live Chromium 158 and this engine both answer
  `41 62 10 10`.
