# `getCTM()` of a nested `<svg>`, and of what is in it, is the outer one's; the matrix has no `inverse()`

Since Phase 884 an SVG element answers `getCTM()` and `getScreenCTM()`
(before it, both threw `TypeError`). A `<svg>` inside a `<svg>` sets up a
viewport of its own, with its `x`, `y`, `width`, `height` and `viewBox`, and
here it and its children answer with the outer element's matrix. Measured on
7 December 2026 by the landing session with Phase 884, against Chromium 158,
in `<svg width=200 height=100 viewBox="0 0 100 50">` placed at 30, 400:

| asked | here | Chromium |
| :--- | :--- | :--- |
| the outer `<svg>`, a `<g transform>`, a `<rect transform="scale(2)">` in it, a `rotate(90)`: `getCTM()` and `getScreenCTM()` | as Chromium, to three decimals | |
| `<svg x=10 y=10 width=50 height=25 viewBox="0 0 10 5">` inside it: `getCTM()` | `2, 0, 0, 2, 0, 0` | `10, 0, 0, 10, 20, 20` |
| the same: `getScreenCTM()` | `2, 0, 0, 2, 30, 400` | `10, 0, 0, 10, 50, 420` |
| a `<rect>` in the inner one: `getCTM()` | `2, 0, 0, 2, 0, 0` | `5, 0, 0, 5, 10, 10` |
| the same: `getScreenCTM()` | `2, 0, 0, 2, 30, 400` | `10, 0, 0, 10, 50, 420` |
| `m.inverse()`, `m.multiply(m)`, `m.translate(1, 2)`, `m.scale(2)`, `m.rotate(90)` on the matrix | `TypeError` | a matrix each |
| a `<rect>` that is in no document | `null`, `null` | `null`, `null` |

A script that turns a pointer position into user space writes
`pt.matrixTransform(el.getScreenCTM().inverse())`: both halves of that are
in the table.

**Still open:** the four lines of the nested `<svg>`, and the matrix's
methods (Phase 884 names the second as left out: `DOMMatrix` is not there).

How it was seen:

```
printf '<!doctype html><body style="margin:0"><svg width=200 height=100 viewBox="0 0 100 50"><svg id=i x=10 y=10 width=50 height=25 viewBox="0 0 10 5"><rect id=r width=1 height=1 /></svg></svg>' > /tmp/ctm.html
printf 'for (const id of ["i","r"]) { const m = document.getElementById(id).getCTM(); console.log(id, m.a, m.d, m.e, m.f); }' > /tmp/ctm.js
build/litebird --run-script /tmp/ctm.js /tmp/ctm.html     # i 2 2 0 0 | r 2 2 0 0, where i 10 10 20 20 | r 5 5 10 10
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
