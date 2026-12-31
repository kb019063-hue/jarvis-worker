# `clip-path: circle()` and `clip-path: ellipse()` clip the box they are declared on

**Phase 1684, [finding 1684](../findings/1684-a-clip-path-value-arrived-without-its-function.md).**
Task: "A box under `scale`, `translate`, `zoom`, `clip-path`, `clip`, `filter`,
`mask-image` or a paused animation is painted as if the rule were not there"
([task](../tasks/1123-scale-clip-path-filter-and-mask-change-nothing-in-the-picture.md)),
row 135. Phase 1500 took `clip-path: inset()` and `clip: rect()` and named
`circle()` and the other shapes still open; this phase takes the two elliptical
shapes, `circle()` and `ellipse()`. Agent Oystercatcher.

## What was wrong

Both shapes were parsed, validated (`normalize_clip_path`) and stored in the
computed style, but the painter's `clip_path_rect` recognised only `inset()`:
every other shape answered no rectangle and the box was painted whole. On
`main` a `clip-path: circle(0)` box painted its whole 40x24 box (960 px on the
suite's page) where Phase 1500's Chromium 158 table has it painting nothing.

## What changed

- `PaintCommand.cpp`: `clip_path_ellipse_rect` reads `circle()`/`ellipse()`
  off the border box — radii as lengths or percentages (`circle()` percentages
  against `sqrt((w^2 + h^2)/2)`, `ellipse()` percentages of the width and
  height, both CSS Shapes 1 sections 3.2-3.3), `closest-side`/`farthest-side`
  measured from the placed centre, no radius meaning closest-side; the centre
  from the `at` position (percentages of the box, side keywords, `center`, and
  a side with its offset length in the three- and four-token forms). It answers
  the ellipse's bounding box, for `paint_atom` to push as an elliptical clip
  around the whole box, chrome included, after the transform as `inset()` does.
- `PaintCommand.hpp`: `PushClipCommand` gains `ellipse` — with it set, `rect`
  is the ellipse's bounding box and the clip is the inscribed ellipse.
- `BitmapRenderer.cpp`: an elliptical clip's coverage is the implicit
  function's value over its gradient's length (exact signed distance for a
  circle, first-order at the curve for an ellipse), clamped in the same
  half-pixel band the rounded clips use, so an edge pixel keeps the fraction
  the curve leaves it. A rotated or skewed transform falls back to the mapped
  rectangle; the terminal renderer likewise clips to the bounding box and
  does not read the flag.

Not done: a geometry-box keyword before the shape (`padding-box circle()`),
`polygon()`/`path()`/`xywh()`/`shape()`, a rounded `inset()`, radii in units
other than px and % (`em`, `calc()`), and an exact elliptical clip under a
rotation. `filter`, `mask-image`, paused animations, percentages in
`translate` and rasterising a rotated rectangle are unchanged. Row 135 stays
open. One more thing was found and not fixed here: after a run of earlier
`clip-path` declarations in one process, a later declaration can arrive at
the painter with its `circle(` already gone — its own task,
[`docs/tasks/1684-a-clip-path-declaration-loses-its-function-name-after-earlier-ones.md`](../tasks/1684-a-clip-path-declaration-loses-its-function-name-after-earlier-ones.md).

## Evidence

Suite `tests/suites/1684-clip-path-circle-and-ellipse-paint.cpp`
(`make suite SUITE=tests/suites/1684-clip-path-circle-and-ellipse-paint.cpp`):
one red 40x24 box at (100,100), as Phase 1500's. It is red on `main` at the
`circle(0)` assertion (the whole box painted) and green on this branch. The
figures asserted are the shapes' own geometry — pure red exactly where a
pixel centre is at least half a pixel inside the curve, so `circle(12px)`
reads x 109..130 by y 101..122, `circle(50%)` (radius 16.49px) reads
x 104..135 by y 100..123, and the inscribed `ellipse(20px 12px)` reads
x 101..138 by y 100..123; `circle()`, `ellipse()` and `ellipse(50% 50% at
center)` are each asserted pixel-identical (count and box) to the spelled-out
form they abbreviate. No reference-browser screenshots were taken in this
sandbox: the one Chromium figure relied on is Phase 1500's (`circle(0)`
paints nothing there), and the landing session's trial against Chromium is
the comparison for the curves.

On this branch, 29 December 2026: `make conformance` 1973/1973,
`make js-conformance` 1202/1203, `make dom-conformance` 678/678,
`make url-conformance` 1188/1188, `make xml-conformance` 1718/1718,
`make diff-trees` 6000 trees equal to corrected parse5, 0 differ,
`make diff-xml` 4000 documents and 3000 round trips, 0 differ, and
`make wpt` 19863/20837 at the pin then current (`9af3c02`), 0 failures
unlisted. `make -j2 test` stops, as Phase 1622 recorded of the unchanged
base tree in this 2-core sandbox, at
`worker_concurrent_startup_nested_and_clean_shutdown` (`done === 8`); that
suite passes alone. `make fuzz` was not run: it drives `build-asan/litebird`,
and the sanitizer build is CI's lane, not a sandbox's.
