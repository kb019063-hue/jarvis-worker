# Phase 593: the nested viewport's box

## What was wrong

A group around `<svg x="3" y="4" transform="translate(10 10)">` reported
`[10,10,10,10]`, while Chromium reported `[3,4,10,10]`: the box walk ignored
the viewport position and applied its transform. It had special handling for
nested SVG inside a use instance, but not for ordinary nested viewports. Direct
queries of percentage children also resolved nested SVG percentages against
the fallback 300 by 150 instead of their enclosing viewport.

## What changed

The walker maps descendant SVG boxes through their own viewBox and position,
while a directly queried SVG reports in its own coordinate system. A nested
SVG's own transform is ignored as measured in Chromium; child and group
transforms still apply. Viewport lengths now resolve through the enclosing SVG
chain, with negative and zero dimensions clamped as percentage bases. A
zero-sided rect still has a direct box but does not enlarge an SVG container's
box. The referenced SVG viewport path remains separately mapped by `<use>`.

## Verification

`python3 tools/conformance/verify_svg_nested_viewport_bbox.py` now prints
`[3,4,10,10]` for both engines; it previously differed. The independent
`python3 tools/conformance/verify_svg_nested_viewport_matrix.py` now matches
**535/535** attached-element results against pinned Chromium, including direct
rect, SVG, group and root boxes, percentages, nested viewports, zero and
negative sizes, viewBox fit, degenerate/point geometry, unions, transforms and
seven live mutations. The initial 180-case subset matched **102/180** before
the change. The existing use viewport and symbol probes remain **1254/1254**
and **466/466**. The older bbox corpus remains **48/49**, the unrelated
`defs.getBBox` interface mismatch.

## Still open

The matrix is a measured boundary, not a complete SVG claim. External `<use>`
references, text/stroke/options, exact transformed curve extrema, CSS geometry
properties, clipping, and layout-dependent outer SVG viewport resolution remain
open. Paint and box behavior are not interchangeable, especially for zero-sized
viewports. See the separate painting probes in Phase 585.

Local `make test` passed **623/623** suites; conformance, JS, DOM, URL, XML,
WPT, render and tree/XML differentials passed their recorded floors. `make deep`
passed **1332/1332** runs across 465 pages. `make fuzz` passed, including
2400 media and 2000 Brotli mutations. The ASan engine and reduced-optimization
unit harness built; the new suite passed, as did the **535/535** nested and
**1254/1254** use-viewport browser probes under ASan. Disabling viewport
mapping, breaking the percentage basis, and including zero-sized rectangles
were three separate mutations; each made the new suite fail and was restored.

Full local `make asan` was not run: Phase 525 measured the existing deep-nesting
suite exceeding this sandbox's memory. At the user's direction the full
larger-memory CI run is the remaining sanitizer gate; focused checks are not
a full sanitizer pass.
After merging main locally, **624/624** unit suites, conformance, render and
both **535/535** and **1254/1254** Chromium box differentials passed again.
