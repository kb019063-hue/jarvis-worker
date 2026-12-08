# Phase 920 — the nested viewport composes, and the matrix answers inverse

**Finding:** [`docs/findings/920-the-nested-viewport-was-invisible-and-the-matrix-had-no-inverse.md`](../findings/920-the-nested-viewport-was-invisible-and-the-matrix-had-no-inverse.md)

Phase 884 gave SVG elements `getCTM()` and `getScreenCTM()`, and the landing
session's trial of #884 (7 December 2026, `#915`) measured them against
Chromium 158: for everything under one `<svg>` they were right, and a nested
`<svg>` — a viewport of its own with `x`, `y`, `width`, `height` and
`viewBox` — was invisible to the walk, so it and every element inside it
answered the outer matrix. On the same trial the matrix's five operations
(`inverse`, `multiply`, `translate`, `scale`, `rotate`) were all `TypeError`,
which leaves the pointer script `pt.matrixTransform(el.getScreenCTM()
.inverse())` — the row's own example — unable to run at all. Both halves are
this phase, measured probe by probe against the same pinned Chromium with
`tools/conformance/verify_svg_ctm.py`, which grew from 43 to 72 cases.

## What changed

- **`src/render/SvgRenderer.cpp` — `svg_viewport_transform` (new):** what
  one `<svg>` element contributes: the view box mapping content to the
  viewport's size, `x` and `y` placing that viewport in the parent, and the
  element's own `transform` outside both. `width`/`height` default to the
  whole of the parent ("100%") and a percentage resolves against the
  parent's content viewport; the outermost has no parent and takes the
  300x150 fallback everywhere else here uses.
- **`src/render/SvgRenderer.cpp` — `svg_element_ctm`:** the walk now builds
  one step per element from the outermost `<svg>` down — a nested viewport
  for an `<svg>`, a `transform` for anything else — and multiplies two
  products at once. `a`..`f` start at the nearest viewport at or above the
  element (the element itself when it is an `<svg>` with no ancestor), which
  is `getCTM()`'s stop at §8.2; `full_*` starts at the outermost root and
  folds every viewport in, which is what `getScreenCTM()` needs on its way
  to the page. Elements above the root — the `html` and `body` a walk
  through the parents passes — stay outside the coordinate system, as the
  chain's comment always said they were.
- **`include/litebird/render/SvgRenderer.hpp` — `SvgCtm`:** the six `full_*`
  fields, identity by default so an element in no `<svg>` still answers the
  identity at both ends.
- **`src/js/DomHtmlBindings.cpp` — `getScreenCTM`:** offsets the root's
  client box onto the full composition instead of onto `getCTM()`'s matrix.
  Before nesting existed the two were the same matrix; for a `<rect>` in an
  inner viewport they are not, and the browser goes through every viewport
  (`10,0,0,10,50,420` for the row's probe, not `5,0,0,5,40,410`).
- **`src/js/DomHtmlBindings.cpp` — `setup_svg_matrix`:** the five
  operations, each returning a fresh `SVGMatrix`, each post-multiplying —
  `m.translate(1,2)` is `m` then the translation, so `m`'s own scale moves
  the offset, and `m.multiply(n)` is `m` then `n`. `rotate` goes through
  plain double cosine and sine with no snap to exact zeroes (Chromium's
  method answers `1.22465e-15` where the attribute `rotate(90)` answers an
  exact `0`), `translate` demands both arguments and ignores a third,
  `scale` takes one and ignores a second, a singular matrix throws
  `InvalidStateError` — the standard's name, not a `TypeError` — and a
  plain object is not a matrix to `multiply` with, in either engine.

## What was measured

The row's table, on `<svg width=200 height=100 viewBox="0 0 100 50">` with
`<svg x=10 y=10 width=50 height=25 viewBox="0 0 10 5">` inside it, with
Chromium 158 as the reference (the "before" column is this engine on
`main`, re-measured in this phase):

| asked | before | after | Chromium 158 |
| :--- | :--- | :--- | :--- |
| outer `<svg>`, `<g transform>`, `<rect transform>`, `rotate(90)`: `getCTM()` and `getScreenCTM()` | as Chromium | unchanged | as before |
| inner `<svg>`: `getCTM()` | `2,0,0,2,0,0` | `10,0,0,10,20,20` | `10,0,0,10,20,20` |
| inner `<svg>`: `getScreenCTM()` — linear part, translation minus the root's box | `2,0,0,2` / `0,0` | `10,0,0,10` / `20,20` | `10,0,0,10` / `20,20` |
| `<rect>` in the inner one: `getCTM()` | `2,0,0,2,0,0` | `5,0,0,5,10,10` | `5,0,0,5,10,10` |
| the same: `getScreenCTM()` — linear part, translation minus the root's box | `2,0,0,2` / `0,0` | `10,0,0,10` / `20,20` | `10,0,0,10` / `20,20` |
| `m.inverse()` on `r`'s matrix `20,0,0,20,50,50` | `TypeError` | `0.05,0,0,0.05,-2.5,-2.5` | the same |
| `m.multiply(m)` | `TypeError` | `400,0,0,400,1050,1050` | the same |
| `m.translate(1,2)` | `TypeError` | `20,0,0,20,70,90` | the same |
| `m.scale(2)` (and `scale(2,3)`) | `TypeError` | `40,0,0,40,50,50` | the same |
| `m.rotate(90)` | `TypeError` | `0,20,-20,0,50,50`, un-snapped `1.22465e-15` | the same |
| `m.translate(3)`, `m.scale(0).inverse()`, `m.multiply({})` | `TypeError`, `TypeError`, `TypeError` | `TypeError`, `InvalidStateError`, `TypeError` | the same |

The screen probes answer the linear part and the translation measured from
the root `<svg>`'s own box, so what is compared is the matrix and not
where either engine's layout put the box.

## Verification

- `tools/conformance/verify_svg_ctm.py`: **72/72** probes match Chromium
  158 — the original 43 untouched and green, plus five nested elements at
  `getCTM`, their screen linear parts and box-relative offsets, and
  fourteen probes over the five methods (values, fresh objects, the
  `SVGMatrix` constructor, the two thrown names, one-argument forms).
- `tests/suites/920-getctm-stops-at-the-nearest-viewport.cpp` (the row's
  own suite): the table above pinned from the engine, the screen offsets
  as box-relative residuals, and every method result including the
  un-snapped quarter turn to six significant digits.
- `./build/test_suite`: **879/879** suites.
- `security-worker` (17 checks), `dom-conformance` (678/678),
  `check_suites` (489 files), `check_numbers`: green.

## What is left

Nothing in this row: the four nested-`<svg>` lines and the matrix's
methods the task named are fixed and pinned. Two things the row's own
example touches and this phase does not add: `createSVGPoint()` and
`SVGPoint.matrixTransform()` are still absent, so the pointer script's
first half is still a `TypeError` — no task covers them, and the row's
open list did not include them; and `typeof DOMMatrix` is still
`undefined`, which SVG 2 §7.6 points pages at — the five operations are
here on `SVGMatrix`, where Chromium answers them. Three levels of nesting
are not measured by anyone; the same nearest-viewport rule produces them,
and two levels are what the reference pinned.
