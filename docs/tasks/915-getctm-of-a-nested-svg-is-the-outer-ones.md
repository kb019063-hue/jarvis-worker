# `getCTM()` of a nested `<svg>`, and of what is in it, is the outer one's; the matrix has no `inverse()`

**Done in Phase 920** ([phase](docs/phases/920-the-nested-viewport-composes-and-the-matrix-answers-inverse.md),
[finding](docs/findings/920-the-nested-viewport-was-invisible-and-the-matrix-had-no-inverse.md)).

Since Phase 884 an SVG element answers `getCTM()` and `getScreenCTM()`
(before it, both threw `TypeError`). A `<svg>` inside a `<svg>` sets up a
viewport of its own, with its `x`, `y`, `width`, `height` and `viewBox`, and
here it and its children answered with the outer element's matrix. Measured
on 7 December 2026 by the landing session with Phase 884, against Chromium
158, in `<svg width=200 height=100 viewBox="0 0 100 50">` placed at 30, 400:

| asked | here (then) | Chromium |
| :--- | :--- | :--- |
| the outer `<svg>`, a `<g transform>`, a `<rect transform="scale(2)">` in it, a `rotate(90)`: `getCTM()` and `getScreenCTM()` | as Chromium, to three decimals | |
| `<svg x=10 y=10 width=50 height=25 viewBox="0 0 10 5">` inside it: `getCTM()` | `2, 0, 0, 2, 0, 0` | `10, 0, 0, 10, 20, 20` |
| the same: `getScreenCTM()` | `2, 0, 0, 2, 30, 400` | `10, 0, 0, 10, 50, 420` |
| a `<rect>` in the inner one: `getCTM()` | `2, 0, 0, 2, 0, 0` | `5, 0, 0, 5, 10, 10` |
| the same: `getScreenCTM()` | `2, 0, 0, 2, 30, 400` | `10, 0, 0, 10, 50, 420` |
| `m.inverse()`, `m.multiply(m)`, `m.translate(1, 2)`, `m.scale(2)`, `m.rotate(90)` on the matrix | `TypeError` | a matrix each |

A script that turns a pointer position into user space writes
`pt.matrixTransform(el.getScreenCTM().inverse())`: both halves of that are
in the table.

Both halves the row named are fixed in Phase 920, and every line above now
reads as Chromium's:

**The nested viewport composes, and `getCTM()` stops at the nearest one.**
`svg_element_ctm` walks from the outermost `<svg>` down with each nested
viewport's own transform — view box, then `x` and `y` — on the way, and
answers `getCTM()` from the nearest viewport at or above the element (the
inner `<svg>`'s for a `<rect>` in it, the parent's for the inner `<svg>`
itself), which is the `10,0,0,10,20,20` and `5,0,0,5,10,10` of the table.
`getScreenCTM()` folds every viewport on the way out in and adds the root's
client box to that full composition (`10,0,0,10,50,420` for the row's
probe, where `getCTM()`'s matrix plus the box would give `5,0,0,5,40,410`).

**The matrix's five operations.** `inverse`, `multiply`, `translate`,
`scale` and `rotate` are on `SVGMatrix`, each returning a fresh matrix and
post-multiplying, measured value for value against Chromium 158 in
`tools/conformance/verify_svg_ctm.py` (72 probes, green) and pinned in the
phase's own suite: `0.05,0,0,0.05,-2.5,-2.5`, `400,0,0,400,1050,1050`,
`20,0,0,20,70,90`, `40,0,0,40,50,50`, `0,20,-20,0,50,50` with the quarter
turn's cosine still visible at `1.22465e-15` rather than snapped to zero.
A singular matrix throws `InvalidStateError`, `translate(3)` a `TypeError`.

How it was seen:

```
printf '<!doctype html><body style="margin:0"><svg width=200 height=100 viewBox="0 0 100 50"><svg id=i x=10 y=10 width=50 height=25 viewBox="0 0 10 5"><rect id=r width=1 height=1 /></svg></svg>' > /tmp/ctm.html
printf 'for (const id of ["i","r"]) { const m = document.getElementById(id).getCTM(); console.log(id, m.a, m.d, m.e, m.f); }' > /tmp/ctm.js
build/litebird --run-script /tmp/ctm.js /tmp/ctm.html     # i 10 10 20 20 | r 5 5 10 10, as Chromium answers
```

## Files

`src/render/SvgRenderer.cpp` (`svg_element_ctm`, which walks the ancestors:
an inner `<svg>` is a viewport, and `getCTM()` stops at the nearest one),
`src/js/DomHtmlBindings.cpp` (the matrix object),
`tools/conformance/verify_svg_ctm.py` (its 43 cases have no nested
`<svg>`), a suite of its own.

## Described in

SVG 2 §4.6.5 (`getCTM`, `getScreenCTM`), §8.2 (the nearest viewport
element); Geometry Interfaces 1 (`DOMMatrix`); Phase 884
(`docs/phases/884-the-transform-to-the-viewport.md`); the trial of #884 in
the watch of 7 December (#915).
