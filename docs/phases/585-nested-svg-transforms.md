# Phase 585: the nested viewport that moved twice

## What was wrong

The Phase 572 paint differential left 30 of 150 tiles wrong when the referenced
SVG had a `transform` attribute. A wider Chromium probe showed the same thing
on an ordinary nested SVG as well: Chromium paints the children at the SVG's
x/y, but does not apply the SVG viewport's own transform attribute. Litebird
applied it. The use element's transform, enclosing group transforms, and
transforms on referenced rectangles and on children are all different: those
must still apply.

## What changed

The renderer skips the transform attribute on nested `<svg>` elements. The
normal viewport position, viewBox, instance sizes and child transforms still
run; no attributes are mutated. Root SVG painting follows a separate path and
is unchanged. This describes the measured Chromium behavior, not an assertion
about other browsers or CSS transforms.

## Verification

`python3 tools/conformance/verify_svg_use_transform_paint.py` compares the
whole 100 by 100 pixels of each attached SVG cell: **19/19** match Chromium.
The first 13 cases matched **3/13** before the change. They cover translate,
scale, matrix, rotation, viewBox fitting, use and parent positions, a nested
use, child and group transforms, ordinary nested SVG, and referenced rect,
group and symbol controls. `python3 tools/conformance/verify_svg_use_viewport_paint_matrix.py --target-transform`
now matches **150/150** tiles, up from **120/150**; the version without that
flag also matches **150/150**. The new unit suite asserts positive and negative
pixels, and `make render-conformance` has an independent pixel reftest. The
older viewport box and symbol box browser probes remain **1254/1254** and
**466/466**, respectively. The older bbox corpus remains 48/49, with the
pre-existing `defs.getBBox` interface mismatch.

## Still open

The non-instanced nested SVG **box** walker does not yet apply the viewport
mapping: `python3 tools/conformance/verify_svg_nested_viewport_bbox.py`
intentionally returns failure, reporting Chromium `[3,4,10,10]` against
Litebird `[10,10,10,10]` for a parent group. CSS transform properties, clipping,
external references and arbitrary SVG rendering remain outside this change.
The pixel oracle uses axis-aligned rectangles and integer-aligned transforms;
it is not an exhaustive claim of SVG conformance.

Local `make test` passed **613/613** suites. The conformance, JS, DOM, URL,
XML, WPT, tree and XML differential checks passed their recorded floors;
`make render-conformance` passed, and `make deep` passed **1332/1332** runs
across 465 pages. `make fuzz` passed, including 2400 media and 2000 Brotli
mutations. The ASan engine and reduced-optimization unit harness built; the
new suite passed under ASan, as did the **19/19** and **150/150** browser
pixel probes. Restoring the original viewport-transform handling caused the
unit suite to fail; suppressing group transforms also failed its child control.
Both mutations were restored. After merging main, **617/617** unit suites,
the conformance checks, render checks and both pixel probes passed again.

Full local `make asan` was not run: as measured in Phase 525 its existing
deep-nesting suite exceeds this sandbox's memory. The full larger-memory CI
run remains the sanitizer gate, as requested by the user; a focused pass is
not a full sanitizer pass.
