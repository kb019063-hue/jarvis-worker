# Finding 920 — the nested viewport was invisible, and the matrix had no inverse

**Severity:** geometry answered with the wrong coordinates. An `<svg>` inside
an `<svg>` sets up a viewport of its own — `x`, `y`, `width`, `height`,
`viewBox` — and here it and every element inside it reported the outer
matrix: `2,0,0,2,0,0` where Chromium 158 answers `10,0,0,10,20,20` for the
inner `<svg>` and `5,0,0,5,10,10` for a `<rect>` in it, so a page placing
anything by matrix composition — a cursor into user space, a nested chart's
annotation — lands at the outer viewport's coordinates instead of the inner
one's; and the matrix's five operations were all `TypeError`, so
`pt.matrixTransform(el.getScreenCTM().inverse())`, the row's own example,
could not run at all.

**Found by:** the landing session's trial of #884 in the watch of 7
December 2026 (`docs/tasks/915-getctm-of-a-nested-svg-is-the-outer-ones.md`
carries the full table it took against Chromium 158: four nested-`<svg>`
lines and the five methods, every one wrong here).

**What changed:** `svg_element_ctm` composes one step per element from the
outermost `<svg>` down — a nested viewport (`svg_viewport_transform`, the
view box mapping, then `x`/`y`, then the element's `transform`) for an
`<svg>`, a `transform` for anything else — and multiplies two products:
`a`..`f` from the nearest viewport at or above the element, which is
`getCTM()`'s stop at SVG 2 §8.2, and the `full_*` fields from the root with
every viewport folded in, which `getScreenCTM()` now adds the root's client
box to. The five operations landed on `SVGMatrix` itself — each returning a
fresh matrix and post-multiplying, `rotate` through plain double
trigonometry with no snap to exact zeroes (the attribute's `rotate(90)`
still answers an exact `0`, the method's `1.22465e-15`, as Chromium's
does), `translate` with both arguments required, `scale` with one, a
singular inverse throwing `InvalidStateError` and a non-matrix argument to
`multiply` a `TypeError` (Phase 920).

**What this does not fix:**

- `createSVGPoint()` and `SVGPoint.matrixTransform()` are still absent, so
  the row's pointer script's first half is still a `TypeError`. No task
  covers them and the row's open list did not include them; they are noted
  in the phase.
- `typeof DOMMatrix` is still `undefined`: SVG 2 §7.6 points a page that
  wants a general matrix there, and this engine does not implement the
  interface. The five operations are on `SVGMatrix`, where Chromium's
  `SVGMatrix` — being `DOMMatrix` — answers them.
- Three levels of nesting were measured by nobody; the nearest-viewport
  rule composes them the same way, and two levels are what the reference
  pinned.
