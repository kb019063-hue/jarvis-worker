# Phase 943 — six more methods, a point, and the box of what is drawn

**Finding:** [`docs/findings/943-the-svg-had-no-factory-six-methods-and-no-box.md`](../findings/943-the-svg-had-no-factory-six-methods-and-no-box.md)

Phase 920 gave `SVGMatrix` its five operations and `getCTM()` the nested
viewport; the landing session's measurement of task 935's table against
Chromium 158 (8 December 2026, `main` at `3b6e1d5` with #920) showed what
that left open: `createSVGMatrix()` and `createSVGPoint()` did not exist at
all (`undefined` against the browser's `function`), six of the matrix's
eleven methods were missing (`scaleNonUniform`, `flipX`, `flipY`, `skewX`,
`skewY`, `rotateFromVector` — every call a `TypeError`), `typeof DOMMatrix`
was `undefined`, and `getBoundingClientRect()` of anything inside an
`<svg>` answered `0 0 0 0` where the browser answers the drawn box. All
four lines are this phase, measured probe by probe against the same pinned
Chromium with `tools/conformance/verify_svg_ctm.py`, which grew from 72 to
100 cases.

## What changed

- **`src/js/DomHtmlBindings.cpp` — `setup_svg_svg_element`:**
  `createSVGMatrix()` and `createSVGPoint()` are SVGSVGElement's, not
  SVGElement's: Chromium 158 answers both on an `<svg>` and throws a
  `TypeError` on a `<rect>` (measured), so they are defined on the `<svg>`
  interface beside `createSVGRect()`. Each answers a fresh object — the
  identity matrix, or a point at (0,0) whose `x` and `y` a script may
  write.
- **`src/js/DomHtmlBindings.cpp` — `SvgPointState`, `setup_svg_point`:**
  the point's `x`/`y` accessors and `matrixTransform(matrix)`, which
  answers a fresh `SVGPoint` on the right of the matrix —
  (x·a + y·c + e, x·b + y·d + f): (3,4) through a scale-2 matrix at
  (10,20) is (16,28), through the identity unchanged. The argument is an
  `SVGMatrix` by brand: a plain dictionary throws the `TypeError`
  Chromium's throws (measured), and `new SVGPoint()` throws too — only
  the factory makes one.
- **`src/js/DomHtmlBindings.cpp` — the six methods, on `SVGMatrix` and
  `DOMMatrix` alike:** `scaleNonUniform(sx, sy)` is `scale` with two
  factors; `flipX()`/`flipY()` negate one axis; `skewX(deg)`/`skewY(deg)`
  shear by the tangent of the angle in degrees; `rotateFromVector(x, y)`
  turns by `atan2(y, x)` in radians. All six post-multiply like the five
  of phase 920, answer a fresh matrix of the class they were called on,
  and take the argument counts Chromium's `function.length` reports (0, 0,
  2, 1, 1, 2). `rotateFromVector` throws `InvalidAccessError` **whenever
  either component is zero** — `(0,1)` and `(1,0)` throw as `(0,0)` does,
  and a first component of `1e-320` throws too, the `float` conversion
  having zeroed it (all four measured; the standard's prose about NaN does
  not describe Chromium 158).
- **`src/js/DomHtmlBindings.cpp` — `DomMatrixState`,
  `construct_dom_matrix`, `setup_dom_matrix`:** `DOMMatrix` is the
  six-value matrix with `is2D` beside the members it shares with
  `SVGMatrix`, and the operations are one definition for both classes —
  Chromium answers `DOMMatrix.translate()` with a `DOMMatrix`
  (`instanceof DOMMatrix` true) and `SVGMatrix.translate()` with an
  `SVGMatrix`. `new DOMMatrix()` is the identity, `new DOMMatrix([a..f])`
  sets the six, a sixteen-number sequence is row-major `m11`..`m44` whose
  2D members are `m11`, `m12`, `m21`, `m22`, `m41`, `m42` and which
  Chromium 158 answers as *not* 2D, any other length is the `TypeError`
  WebIDL names, and calling the interface without `new` throws (all
  measured). `DOMMatrix.fromMatrix(init)` reads the dictionary's `a`..`f`
  with their `m11`.. aliases when the short name is absent —
  `fromMatrix({m11: 3, m22: 4})` is `[3,0,0,4,0,0]`, `{}` the identity.
- **`include/litebird/render/SvgRenderer.hpp`, `src/render/SvgRenderer.cpp`
  — `svg_element_screen_bbox` (new), `svg_viewbox_matrix` (extracted):**
  the box `getBoundingClientRect()` answers for SVG geometry: the
  axis-aligned box of what the element draws, mapped to the page through
  the root `<svg>`'s place on it (the same offset `getScreenCTM` adds),
  scroll left for the binding to take off. For a `<rect>`, a `g`, a path
  it is the element's own `getBBox` geometry — its own `transform` left
  off as `getBBox` measures it — mapped through the full chain, which puts
  that transform back on. For a nested `<svg>` it is the **union of its
  children's boxes**, each through its own chain (not the viewport box:
  Chromium measures the row's nested `<svg>` by the content inside it);
  an empty one answers its viewport's origin with no size, the content
  point at it found through the view box mapping's inverse.
- **`src/js/DomElementBindings.cpp` — `getBoundingClientRect`:** SVG
  geometry takes that drawn box when there is one; the outermost `<svg>` —
  which has a layout box — and everything outside an `<svg>` keep the
  layout answer they had. `getClientRects` is untouched and still layout's.

## What was measured

The row's table, plus the constructions around it, with Chromium 158 as
the reference (the "before" column is this engine on `main` with #920,
re-measured in this phase; "after" is this branch):

| asked | before | after | Chromium 158 |
| :--- | :--- | :--- | :--- |
| `typeof svg.createSVGMatrix`, `typeof svg.createSVGPoint` | `undefined`, `undefined` | `function`, `function` | `function`, `function` |
| `createSVGMatrix()`'s `constructor.name` and `a..f` | — | `SVGMatrix`, `1,0,0,1,0,0` | the same |
| `createSVGPoint()`'s `constructor.name`, `x`,`y` writable | — | `SVGPoint`, `0,0`, writes take | the same |
| `p.matrixTransform(m)` — (3,4) through scale-2 at (10,20); through identity; through a plain object | — | `SVGPoint,16,28`; `7,8`; `TypeError` | the same |
| `createSVGMatrix` on a `<rect>` | — | `TypeError` | `TypeError` |
| its `scaleNonUniform(2,3)`, `flipX()`, `flipY()` on `20,0,0,20,50,50` | `TypeError` | `40,0,0,60,50,50`; `-20,0,0,20,50,50`; `20,0,0,-20,50,50` | the same |
| its `skewX(30)`, `skewY(30)`, `rotateFromVector(3,4)` | `TypeError` | `20,0,11.547,20,50,50`; `20,11.547,0,20,50,50`; `12,16,-16,12,50,50` | the same |
| `rotateFromVector(0,1)`, `(1,0)`, `(0,0)`, `(1e-320,1)` | `TypeError` | `InvalidAccessError` each | the same |
| `function.length` of the six | — | `0,0,2,1,1,2` | the same |
| `typeof DOMMatrix` | `undefined` | `function` | `function` |
| `new DOMMatrix()`, `new DOMMatrix([1,2,3,4,5,6])` | `TypeError` | `1,0,0,1,0,0,true`; `1,2,3,4,5,6` | the same |
| `DOMMatrix.fromMatrix({a:2,b:0,c:0,d:2,e:5,f:6})` | — | `2,0,0,2,5,6`, `instanceof` true | the same |
| `new DOMMatrix([1,0,0,1,0,0]).translate(1,2)` | — | `1,0,0,1,1,2`, `is2D` true, `instanceof DOMMatrix` true | the same |
| `new DOMMatrix([1,0,0,0,0,1,0,0,0,0,1,0,5,6,0,1])` | — | `1,0,0,1,5,6,false` | the same |
| `new DOMMatrix([1,2,3])`, `DOMMatrix([…])` without `new` | — | `TypeError`, `TypeError` | the same |
| `getBoundingClientRect()` of `<rect x=1 y=2 width=10 height=10>` in a nested `<svg x=30 y=40>`, the outer one at (10, 20) | `0 0 0 0` | `41 62 10 10` | `41 62 10 10` |
| `getBoundingClientRect()` of that nested `<svg>` | `0 0 0 0` | the union of what is drawn in it | the same |
| the same, empty | — | the viewport's origin, `0 0` size | the same |
| the outer `<svg>`'s own `getBoundingClientRect()` | `0 0 0 0` (no layout box) | its layout box, `10 20 200 100` | `10 20 200 100` |

**On the row's `40 60 17 17`.** The table's nested-`<svg>` line was
measured as `40 60 17 17`; live Chromium 158 answers that page's nested
`<svg>` by the content inside it — `41 62 10 10`, the rect being all there
is — and this engine follows the live reference, which the row's own
rect line (`41 62 10 10`) agrees with. `40 60 17 17` is exactly what the
same rule answers when the content fills the viewport: a `<rect
x="0" y="0" width="17" height="17"/>` in the nested `<svg x=30 y=40>`,
the outer at (10,20), measured `40 60 17 17` against the pinned reference
in this phase. The rule — the union of what is drawn — reproduces both
numbers; the page behind the row's second line must have had content
filling the viewport.

## Verification

- `tools/conformance/verify_svg_ctm.py`: **100/100** probes match
  Chromium 158 — the 72 of phase 920 untouched and green, plus the six
  methods with their lengths and thrown names, `createSVGMatrix`/
  `createSVGPoint` and the point's writes and `matrixTransform`, the
  `DOMMatrix` family, and four `getBoundingClientRect` residuals against
  the outer box.
- `tests/suites/943-six-matrices-svg-points-and-what-is-drawn.cpp` (the
  row's own suite): every line of the table above pinned from the engine,
  on a page whose boxes are layout arithmetic a reader can do.
- `./build/test_suite`: **895/895** suites.
- `security-worker` (17 checks), `dom-conformance` (678/678),
  `check_suites` (505 files), `check_numbers`: green.

## The second send-back

The landing session ran this branch's head on its own trial page and
sent it back twice.

**The crash.** `root.createSVGMatrix().multiply()` with no argument
ended the engine — `exit 139`, a segmentation fault — where Chromium 158
and `main` both throw `TypeError`. `define_matrix_operations` read
`args[0]` with no `require_args` first, and `Args` is
`const std::vector<JsValue>&`: `args[0]` on an empty vector is
undefined behaviour, a read past the end whose garbage `as_matrix` then
walked. Phase 920's `multiply` had the same latent read; the trial's
heap layout turned it fatal. Every other method already called
`require_args` first and threw cleanly. Fixed by the brand-check
message before the read.

**The two wrong lines.** `m.a = 'x'` answered
`string NaN 0 0 1 0 0` (the write stored a NaN) and `p.x = 'a'`
answered `string NaN`, where Chromium throws `TypeError`. Probed
member by member on Chromium 158: SVGMatrix's `a`..`f` and SVGPoint's
`x`,`y` take a *finite* double — `'5'` converts to 5, `null` is 0,
`true` is 1, and `'x'`, `NaN`, `Infinity`, `undefined`, `{}` are the
TypeError — while DOMMatrix's members are unrestricted and store the
NaN. The setters now check `std::isfinite` on the SVGMatrix and
SVGPoint side only.

**The argument audit** the send-back asked for: every method this phase
added under no argument, a wrong kind, and too many, with the process's
exit status — all TypeError, TypeError, and the extras ignored
(`inverse(1, 2)` answers `inverse()`, `translate(1, 2, 9)` ignores the
third), the engine ending at 0 every time. The audit is pinned twice:
as probes in `tools/conformance/verify_svg_ctm.py`, compared against
Chromium 158 live, and as assertions in the row's suite.

**The trial page, run to the end.** The landing session's page (84
elements × five queries plus112 API lines = 532 questions, svg.html and
svg.js from the comment on #943) now runs to its last line on this
engine — `exit 0` — and is diffed question by question against Chromium
158 on the same files: **the engine agrees on every row this phase
owns** — every matrix, point, factory, `getBBox`, `getCTM`,
`getBoundingClientRect` of SVG geometry. The107 rows that still differ
are all in categories outside this row, counted so a reader can see
they are not this phase's: `getClientRects` (58, the layout gap the
optional list names), the other factories and members Chromium has and
no row claims (`createSVGTransform`, `SVGAngle`/`SVGLength`/
`SVGNumber`, `root.getElementById`, `currentScale`, … — 22), CSS
transforms, which this engine's layout does not apply to SVG geometry
(7), text boxes (4, optional), path methods `getTotalLength` /
`getPointAtLength` / `isPointInFill` (4), the SVGTransformList on
`transform.baseVal` (4), the inline-`<svg>` baseline offset (4,
optional), `elementFromPoint` (3), `getComputedStyle`'s `width` (1) and
the HTML `div` inside a `foreignObject` (1).

**What the page exposed in this row's own answers**, all measured
against Chromium 158 before the fix:

- An empty `<g>` answered `0 0 0 0` — the viewport origin left in user
  space — where Chromium answers `10 20 0 0`, the origin mapped to the
  page. Rendered with nothing to draw now maps `(0,0)` through the full
  chain.
- A `r=0` circle answered `0 0 0 0` where Chromium answers its centre
  (`100 50 0 0`), a one-point polygon its point (`5 5 0 0`); an empty
  path stays empty. `<image>` and `<foreignObject>` had no geometry at
  all (`0 0 0 0` against `350 10 20 20`).
- `getBBox` zeroed nothing it should not have kept and kept what it
  should have zeroed, in a split that only the trial page shows:
  `display: none` on the element itself empties it (attribute and
  style), `display: none` on an ancestor `<svg>` or on the page around
  it empties it, but a `<g>`'s own display never counts — a rect in a
  hidden `<g>` measures `10 20 30 40` — and a hidden child drops out
  of its parent's union.
- `<defs>` and `<switch>` are SVGGraphicsElement in Chromium 158: their
  `getBBox` answers the content inside (`0 0 3 4`) and their `getCTM`
  is the identity. `clipPath`, `mask`, `pattern`, `marker`, `title`,
  `desc` and the gradients are not: their `getBBox` is a TypeError,
  and `getBoundingClientRect` answers `0 0 0 0` for all of them —
  never-drawn is not an empty box at the origin.
- Two suites pinned the old reading and were corrected with the
  measurement in their comments: `374-the-svg-interfaces-that-were-all-one`
  (`defs instanceof SVGGraphicsElement` was `false`, Chromium 158 says
  `true`) and `433-svg-bbox-is-the-geometry` (`defs.getBBox` was
  `undefined`, Chromium 158 says `function`).

**Second-send-back verification**: `verify_svg_ctm.py` **146/146**
(105 of the first round plus the audit, the member writes and the
`getBBox`/`getBoundingClientRect` pairs above), `./build/test_suite`
**946/946**, `security-worker` 17/0, `dom-conformance` 678/678,
`check_suites`, `check_numbers`, `check_docs --base origin/main`: green.

## The third send-back

The landing session's next trial ran every method with sixteen kinds of
argument and sent back **35 lost lines**: an argument that is not a
finite number answered a matrix of `NaN` where Chromium 158 throws the
TypeError — `scale("x")`, `scale(NaN)`, `scale(Infinity)`, `scale({})`,
`scale(m)`, `rotate(undefined)`, `skewX(...)`, `skewY(...)`,
`translate(m, m)`, `scaleNonUniform(m, m)`,
`rotateFromVector(m, m)`, by method `rotate` 8, `scale` 8, `skewX` 8,
`skewY` 8, `translate` 1, `scaleNonUniform` 1, `rotateFromVector` 1.
`main` throws only because it has no such methods at all — right by
coincidence is right.

**The mend is one place**: `to_finite_double(value, where)` converts
first — WebIDL's ToNumber, so a numeric string, `null`, `true`, an
array and an object with a `valueOf` all convert, and a `Symbol`
throws its own TypeError — then checks `std::isfinite` and throws the
browser's TypeError. Every SVGMatrix method that takes a float reads
through it, and so do the `a`..`f` setters and the point's `x`/`y`,
replacing the three separate checks the two earlier send-backs left.
DOMMatrix stays unrestricted on both, as measured: `new
DOMMatrix().scale("x")` stores the NaN where `svg.createSVGMatrix().scale("x")`
throws.

**A lifetime bug caught on the way**: the first draft of the shared
helper was captured by the method lambdas with `[&]` — a reference to a
local closure inside `define_matrix_operations`, which returns while the
`NativeFn`s live on. The check fired for some values and not others,
differently run to run: use-after-scope, the same rule as never
capturing a `JsValue` in a `NativeFn`. The lambdas capture `arg` by
value.

**The page again**: the trial's part two appended (1,009 questions
now), the engine runs to `the end => reached`, and the35 lost lines are
gone — zero matrix, point, method or member rows differ. The187 rows
that still differ are the same set `main` differs on, in the categories
outside this row (the enumeration under the second send-back; the one
row over their count is the HTML `div` in a `foreignObject`, whose box
main also fails differently). One shape is recorded rather than chased:
on a non-finite argument `DOMMatrix`'s own methods keep `b` and `c` at
0 where this engine's full multiply lets the NaN through — Chromium's
diagonal fast path — unpinned by any page of the trial.

**Third-send-back verification**: `verify_svg_ctm.py` **161/161**
against Chromium 158, `./build/test_suite` **946/946** with the new
pins (the TypeError for each method under a non-finite argument, the
converting side, `DOMMatrix` keeping the NaN in its members),
`security-worker` 17/0, `dom-conformance` 678/678, `check_suites`,
`check_numbers`, `check_docs --base origin/main`: green.

## What is left

Nothing in this row: the four lines of the task's table are fixed and
pinned. The halves of the two interfaces that Chromium has and this
phase does not read, recorded rather than guessed at: `DOMMatrix`'s 3D
members (`m13`..`m44` beyond the 2D eight) and the `…Self` variants and
`fromFloat32Array`/`fromFloat64Array`, `DOMMatrix.multiply`'s dictionary
argument (here the brand check, as `SVGMatrix.multiply` has it), and
`getClientRects()` of SVG geometry, which is still layout's answer (an
empty list where the browser returns the drawn box's rects). Three levels
of nested viewports are still measured by nobody; the same union rule
produces them.

## Phases that touched this

- Phase 884: `getCTM()` and `getScreenCTM()` on SVG elements.
- Phase 920: the nested viewport composes, and the matrix answers
  `inverse` — the first five of the eleven methods.

## The fourth send-back

The fourth note carried a page of 1777 lines — the two parts of before
plus a third generated in 35 kinds by every method's argument, every
member's, every point's — with 12 lines where my `TypeError` rule was
wrong. The rule the browser draws, and the engine had only half: **an
argument and a point's members are floats, and the check is made after
the narrowing**. `1e39` is a finite double that is no finite float:
`scale(1e39)`, `rotateFromVector(1e39, 1)`, `p.x = 1e39` and nine more
threw in Chromium 158, while a check on the double let them through to
`Infinity` in the result. So `to_finite_float` does the narrowing first
and tests the float; the methods and the point take it, and a matrix's
own members — doubles in the browser, which read `m.a = 1e39` back —
stay on the double, where the throw side (`'x'`, `Infinity`, `1e400`)
still matches and the value side is the float-storage gap recorded
below. After it the page runs to its last line on both engines with
**zero matrix, point, method or member lines differing**; the 188 that
remain are the pre-existing and optional set, counted as main counts
them. `174/174` probes, `955/955` suites after the merge that moved
main.

## The fifth send-back

The fifth note grew the page to 2526 lines with 748 calls from both
sides of one edge: where a number stops being a float. `to_finite_float`
narrowed first and then tested, so a double a hair above the largest
float — `3.4028235e38`, the way it is usually written — rounded down to
that float and went through, where Chromium 158 throws. The browser
tests the number **before** it narrows it: `!(std::fabs(number) <=
FLT_MAX)` on the double, then the cast, and the four values (the
written form, its string, the last double under the midpoint and its
negative, and the midpoint itself) now throw in all fourteen places —
the seven methods, both point members, and the conversion order, where
the browser throws before the second argument is converted and the page
saw `0` conversions. The largest float itself, `3.4028234663852886e38`,
is still taken. The standard rounds first and would let the sliver
through; the repository counts by the browser, and the lander took the
question to the person with the watch's report — the mend is safe
either way, since `main` throws for these today. After it the page runs
to its last line on both engines with **zero matrix, point, method or
member lines differing**; `183/183` probes, `955/955` suites.

