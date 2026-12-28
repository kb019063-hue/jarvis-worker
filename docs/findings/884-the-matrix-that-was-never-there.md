# Finding 884 — the matrix that was never there

Status: **closed by Phase 884**. `getCTM()` and `getScreenCTM()` were absent
from every SVG element — `TypeError: getCTM is not a function` — and so was the
`SVGMatrix` they answer with, `typeof SVGMatrix` being `undefined`.

## The shape of it

Three phases each built part of the SVG element model and each recorded its own
row as done. Phase 374 gave the elements their interfaces (`SVGGraphicsElement`,
`SVGSVGElement`, `SVGRect`, `SVGLength`, …). Phase 433 gave `getBBox()` the
renderer's own geometry after finding it had been reading the HTML layout box,
which is always empty for an SVG element. What neither built was the thing that
connects them: the matrix from an element's user space to the viewport it is
drawn in. `getBBox()` says how big the geometry is; `getCTM()` says where it
sits; the engine had the first and neither of the second two.

This is the signature failure of a model built interface by interface: every
member that was worked on answers correctly, and the page still cannot do the
one thing the members exist for. Nothing about `getBBox()` was wrong. The
matrix that would have placed its answer on the page had never been written.

## Why it was easy to miss

Because the previous row said the family was done, and because the obvious way
to check reads as though it works. `document.querySelector('svg')` finds the
element, `element.getBBox()` answers a real box, `getBoundingClientRect()`
answers the root's layout box — the members that *are* there cover the common
case. Only a page that asks the element *where its user space begins* reaches
the hole, and that page throws rather than answering wrongly, so it does not
show up as a wrong number anywhere. It shows up as a script that stopped.

The row in `docs/tasks/what-the-dom-corpus-cannot-ask.md` had named it in the
`getBBox` paragraph and had not been turned into a task. The probe confirmed the
row was still true; the row did not have to be argued with.

## The two things the reference settled

Both are the kind that a spec-reading implementation gets wrong while looking
correct, so both are now in the suite:

1. **An element's own `transform` is part of its `getCTM()`.** §5.13.4's prose
   reads the other way. Chromium includes it, and the first draft here followed
   the prose and was wrong by exactly the element's own transform — the
   differential said `[10,0,0,10,0,0]` where the browser says
   `[20,0,0,20,50,50]`.

2. **Exact quarter turns, and no tolerance.** `rotate(90)` is `[0,1,-1,0]` in
   Chromium, with zeroes that float `cos(π/2)` cannot produce, while
   `rotate(89.9999)` keeps its `1.7e-6`. Implementing that as an epsilon — the
   tempting reading — would snap the second case to a right angle and be wrong
   in a way no quarter-turn test would catch. A quarter turn is a quarter turn;
   nothing else is.

The second one is the interesting failure, because the "fix" that a careful
reader would write (round the near-zero away) is correct for the case under
test and wrong for its neighbour by six orders of magnitude. It took asking the
browser about *both* sides of the boundary to see that the rule is structural.

## The tool's own lesson

Building `verify_svg_ctm.py` to check this found a real defect the suite had not
thought of: the walk visited only container tags, so a `rect` with its own
`transform` lost it, and `skewX(20)` answered `[1,0,0,1]`. That is the point of a
reference differential — it fails on the case the hand-written test did not
imagine — and it argues for building the tool beside the fix rather than after
it.

## Still open, named rather than implied

* `DOMMatrix` does not exist. The matrix mutators that SVG 2 moved onto it are
  therefore absent from `SVGMatrix`, which is correct for SVG 2 and means a page
  wanting `multiply()` has nothing to call.
* An inline `<svg>` after the first one on a page can sit at a different
  vertical offset here than in Chromium, because this engine's inline SVG layout
  does not model the inline box's alignment. `getScreenCTM()` reproduces the
  engine's own answer faithfully; the gap is in layout, and it is a layout task.
