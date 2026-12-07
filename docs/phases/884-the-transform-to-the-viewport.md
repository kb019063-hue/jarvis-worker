# Phase 884 — the transform to the viewport

`getCTM()` and `getScreenCTM()` did not exist on any SVG element. Every call
threw, and the interface they answer with was absent too:

```
                                before                      after
svg.getCTM()                    TypeError: getCTM is not a function   [10,0,0,10,0,0]
g.getCTM()                      TypeError                    [20,0,0,20,50,50]
rect.getScreenCTM()             TypeError                    [20,0,0,20,58,58]
typeof SVGMatrix                undefined                    "function"
```

The documentation row (`docs/tasks/what-the-dom-corpus-cannot-ask.md`, in the
`getBBox` paragraph) listed both as still open, and the probe confirmed the row
rather than the row needing to be argued with. Phase 374 gave the SVG elements
their interfaces, Phase 433 gave `getBBox()` the renderer's own geometry; the
two members that say *where* that geometry sits were the part left out.

## Where the matrix comes from

Not from a second model of the transform. `svg_element_ctm()` in
`src/render/SvgRenderer.cpp` walks the ancestor chain from the element up to its
nearest `<svg>`, then composes downwards using the two functions the painter
already uses:

* `compute_viewbox_matrix()` (the same one SvgRenderer.cpp:466 has always used
  for the view box and `preserveAspectRatio`), and
* `parse_svg_transform()` (the same one that turns `transform="…"` into a
  matrix for the paint).

So a page that asks where an element's user space sits and the renderer that
draws it there read one matrix. This is the same shape Phase 433 used for
`getBBox()`, and for the same reason: geometry that lives in two places drifts.

`getScreenCTM()` adds the viewport's own place on the page. An element *inside*
an SVG has no layout box in this engine, so the offset cannot come from it — but
the `<svg>` root does have one, and its client box is exactly the offset. The
suite asserts the invariant rather than the numbers: `getScreenCTM() -
getCTM() == the root's getBoundingClientRect()`.

## What Chromium decided that the prose did not

Two things, both measured rather than assumed, and both now asserted in the
suite so that a future reader who "fixes" them back to the prose fails a test:

**1. An element's own transform is included.** SVG 2 §5.13.4 reads as though
`getCTM()` excluded the element's own `transform`. Chromium includes it:

```
g with transform="translate(5,5) scale(2)"  getCTM() = [20,0,0,20,50,50]
root <svg> same page                        getCTM() = [10,0,0,10,0,0]
```

Only the root `<svg>`'s own transform is outside the space it defines. The
browser is the reference this engine is measured against, so the measured
composition is what is implemented.

**2. A quarter turn is exact, and nothing else is.** `rotate(90)` answers
`[0,1,-1,0]` with exact zeroes; `rotate(89.9999)` answers its `1.7310547e-6`.
So it is the *axis-aligned case* that is special, not a tolerance — an epsilon
would have rounded `89.9999` to a right angle and been wrong, and the naive
`cos(π/2)` would have left `-8.7e-7` where the browser has `0`:

```
                before (float cos/sin)  after        Chromium
rotate(90)      [-8.74e-7,1,-1,-8.74e-7] [0,1,-1,0]  [0,1,-1,0]
rotate(180)     [-1,-8.7e-7,8.7e-7,-1]   [-1,0,0,-1] [-1,0,0,-1]
rotate(270)     [8.7e-7,-1,1,8.7e-7]     [0,-1,1,0]  [0,-1,1,0]
rotate(89.9999) [1.744e-6,1,-1,1.744e-6] unchanged   [1.731e-6,1,-1,1.731e-6]
```

`svg_rotation()` is the fix, in the shared parser. Because it is the parser the
*painter* uses, the pixels were checked too: a page with `rotate(90)`,
`rotate(45)`, `rotate(180)` and `rotate(30)` renders **byte-identical** PNGs
before and after this phase (same md5), which is what a mathematically
equivalent rewrite of a shared function must do.

## Third thing, found by building the tool

The walk's first draft only visited container tags (`svg`, `g`, `a`, `switch`),
on the assumption that only those carry a transform. They are not the only ones
— a `rect` may carry its own `transform`, and `skewX(20)` was silently dropped
because of it. The differential found it (`[1,0,0,1]` where Chromium has
`[1,0,0.36397,1]`), and the walk now visits every element between the root and
the target with no tag test at all. This is the ordinary value of a reference
tool: it failed on a case the hand-written suite had not thought of.

## What was measured

```
tools/conformance/verify_svg_ctm.py   43/43 match Chromium   (make verify-svg-ctm)
engine suites                         854 -> 855 passing     (CTM suite new, 0 failures)
```

The suite (`tests/suites/884-ctm-maps-user-space-to-the-viewport.cpp`) covers
the interface and its brand, view box scaling, an element's own transform
against its ancestors', all three `preserveAspectRatio` modes, every quarter
turn and the angles either side of one, `skewX`, `matrix()`, the screen offset
invariant, the detached case, and the writability of the six members.

No test262 movement: this phase touches no ECMAScript, and the corpus has no
unblocked work left on this tree (every remaining failure is a feature this
engine deliberately excludes). The other conformance runs were checked for
drift and none moved: URL 1188/1188, DOM 678/678, XML 1718/1718, colour 152/152
and 67/67.

## What is not here

* `DOMMatrix` is still `undefined`. `SVGMatrix`'s old mutators (`multiply`,
  `inverse`, `scale`, `rotate`, …) were removed from SVG 2 and live on
  `DOMMatrix` now; building `DOMMatrix` is its own task, not this one. The
  matrix here carries the six values and nothing else.
* `getScreenCTM()` is exact against the reference for the first `<svg>` in a
  page, which is a block box. For a *later* inline `<svg>` the vertical offset
  can differ from Chromium's by the inline box's own alignment, because this
  engine's inline SVG layout does not model it — a layout difference that the
  matrix reproduces faithfully rather than one the matrix invents. The verifier
  probes the block case against the reference and the suite asserts the named
  invariant for every element. Fixing the inline offset is a layout task.
* The `viewBox`-establishing elements that are not `<svg>` (`symbol`, `marker`,
  `pattern`) establish their own viewports; `getCTM()` there is the nearest
  `<svg>` ancestor's, which is what the spec's wording asks for and what was
  measured.
