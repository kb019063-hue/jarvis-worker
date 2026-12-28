# Phase 572: the viewport that did not resize

## What was wrong

Phase 525 measured an instance of a 20 by 10 SVG referenced by a `<use>` with
width 40 and height 20. Its box had been fixed, but the painter still used
20 by 10: four of six Chromium pixel probes differed. The painter passed the
referenced SVG through the ordinary nested-SVG path and discarded the `<use>`
dimensions before that path read the target's dimensions.

## What changed

The `<use>` passes its viewport overrides only when the target is an SVG. The
existing SVG path applies each provided dimension after reading the target's
own value, without changing target attributes, style inheritance, transform
handling, viewBox logic, cycle guards or ordinary shape references. An absent
instance dimension keeps the corresponding target dimension. Zero and negative
dimensions do not paint. Percentages resolve against the containing viewport.

## Verification

`python3 tools/conformance/verify_svg_use_viewport_paint.py` now matches
**6/6** Chromium pixels (2/6 before). The independent full-pixel matrix
`python3 tools/conformance/verify_svg_use_viewport_paint_matrix.py` matches
**150/150 tiles**, each 80 by 100 pixels; the first 50-tile subset matched
**7/50** before the fix. It covers explicit and default dimensions, single-axis
overrides, percentages, zero/negative values, target position and percentages,
viewBox none/meet, inherited fill and overriding styles, and child transforms.
The unit suite adds size boundaries, inherited style, ordinary shape controls,
and a reference cycle; `make render-conformance` includes a page with two
different instances and one zero-width control. The older SVG box comparisons
remain **1254/1254** and **466/466**.

## Still open

The target SVG's `transform` is applied by Litebird but ignored by Chromium
in this instance scenario: running the matrix with `--target-transform`
returns failure (**120/150** tiles match), including default-sized instances;
this predates the size override. SVG viewport clipping, CSS geometry-property
rules, external references and broader rendering conformance remain open. The
matrix deliberately uses axis-aligned rectangles and does not claim text,
antialiasing, or arbitrary SVG pixels are conformant.

Local checks: `make test` passed **596/596** suites; conformance, JS, DOM,
URL, XML, WPT, tree and XML differentials passed their recorded floors.
`make deep` passed **1332/1332** runs across 465 pages. `make fuzz` passed, including 2400 media and 2000 Brotli mutations. The ASan
engine and reduced-optimization unit harness built; the new suite passed under
ASan and the ASan engine matched **150/150** pixel tiles and **6/6** original
probes. Disabling the override made the new unit suite fail at its first pixel
assertion; restoring it passed. Full `make asan` was not run locally: as
measured in Phase 525, its deep-nesting suite exceeds this sandbox's memory.
At the user's direction the watch's larger-memory full CI run is the remaining
sanitizer gate, and must pass before landing.
