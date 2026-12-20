# Initial and reverted fonts in layout

The layout resolver treated `font:initial` and `font:revert` as malformed
ordinary shorthands. A button under an italic 18px parent stayed 15px high
with `font:initial`, where Chromium gave 19px. The independent computed-style
reader could give a different answer from the style actually used by layout.

The resolver now expands `initial` across its implemented font longhands.
For `revert`, each of those longhands returns to the user-agent declaration,
or inherits where the user-agent has none. The font-size prepass and ordered
replay respect the same value and subsequent declarations, including CSSOM's
serialization into individual longhands. `var()` fallbacks can provide the
keywords; an invalid custom property instead gives an inherited font at
computed-value time. This is not a general custom-property cascade repair.

## Verification

`make -j1 suite SUITE=tests/suites/1213-font-wide-keywords.cpp` passes one
suite. It checks UA and inherited values, initial shaping settings, source
order, importance, fallback variables, invalid variables, relative font sizes,
and CSSOM longhands against layout styles and block rectangles. The same suite
passes `make -j2 asan-suite SUITE=tests/suites/1213-font-wide-keywords.cpp`.
`make -j2 test` passes 1,087 engine suites and 114 cross-origin checks.
HTML, JS, DOM, URL and XML conformance, WPT, `diff-trees`, `diff-xml` and
serial `make -j1 fuzz` all pass their floors. WPT has 9,570/9,824 passing,
with 254 listed failures; XML differential has zero differences in 4,000
documents and 3,000 round trips.

Run `python3 tools/computed/1213-font-wide-cascade.py` in a scratch directory,
then `TRY_LOT=build/litebird tools/watch/try.sh DIR/wide`, with the executable
from the pre-change main at `$WATCH_STATE/pm/litebird`. Against Chromium 158,
828 cases give 8,281 readings: 295 mended and two lost. Both lost span heights
are 30px rather than 24px, when CSSOM writes `font:revert` then overrides a
longhand under `font:20px/1.5 monospace` (cases 452 and 458). Equivalent
`font:inherit` controls (473 and 476) give 30px on main and this change,
24px in Chromium: an existing inline rectangle/line-height defect exposed by
restoring the inherited line height, not a reason to retain the wrong font.
After merging main `0d0dd910bef7e63e81801f11764db25151562704`, which includes
Phase 1212's inline rectangle fix, the same 8,281 readings against that main
and Chromium give 304 mended and **zero lost**.

The prior phase's three generators and the same command on `DIR/fonts`,
`DIR/neighbours` and `DIR/relative` report respectively 0 mended/0 lost
(3,841 readings), 18/0 (4,141), and 183/0 (4,861).
Widths and rounding depend on installed fonts.

## Still open

The independent computed-style cascade does not consistently expose UA font
defaults. Font subproperties not modelled here, cascade-layer behavior of
`revert-layer`, and general custom-property CSS-wide keyword semantics remain
separate work. Existing input intrinsic sizes, button baselines and inline
rectangle line-height differences are not changed here.
