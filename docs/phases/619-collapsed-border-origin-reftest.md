# Phase 619: Measure collapsed-table border-origin precedence

The pixel reftest ledger named collapsed-table border-origin precedence as unmeasured. CSS 2.1 §17.6.2.1 resolves equal-width, equal-style borders by origin: a cell border takes precedence over a row border. The existing suite covered a wider cell border winning a shared edge, but not this origin tie-break.

Added `collapsed_table_cell_border_precedes_equal_row_border` to `tests/render/reftests.json`. The exact-pixel assertions check the cell's red 4px border and that the equal-width/equal-style green row border does not appear as a second band. On this build, the renderer paints that row border as a separate green strip after the cell border. The entry is marked `known_failure` with the measured standard requirement rather than treating the current pixels as the expected answer. This phase is a coverage and measurement change; it does not modify engine behavior.

Focused verification: `python3 tools/conformance/render_check.py --binary build/litebird --filter collapsed_table_cell_border_precedes_equal_row_border --verbose` reports **0/1 matching, 1 known failure accounted for**.

Still open: the renderer's duplicate row-border band needs a future engine fix. Other collapsed-border conflict cases (equal style and width side precedence, rowgroup/column origins and border hidden interactions) remain incompletely measured.

## Broader verification

- `make render-conformance`: pass (71/73 pixel pages match; two known failures accounted for, including this new case); canvas checks pass (41/41 and 45,016/45,016).
- `make test conformance js-conformance dom-conformance url-conformance xml-conformance wpt diff-trees`: command exited successfully. Engine suites 636/636; cross-origin suite 114/114; DOM tree construction 1,973/1,973; JS 1,153/1,158; DOM 678/678; URL 1,188/1,188; XML 1,718/1,718; WPT 9,570/9,824 with 254 listed failures; random tree comparisons report zero differences against corrected parse5.
- `make diff-xml`: pass, 4,000 differential documents with zero differences; 3,000 XML round trips unchanged.
- `make asan-build`: pass (build only; no sanitizer execution).
- `make fuzz`: pass; HTML/layout and XML mutation fuzzing reported zero findings, 2,400 media mutation cases passed, and color/Brotli fuzz checks passed.
- `python3 tools/ci/check_docs.py`, `check_rows.py`, `check_numbers.py`, and `git diff --check`: pass.
