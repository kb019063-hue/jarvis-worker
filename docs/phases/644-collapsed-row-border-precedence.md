# Phase 644: Resolve shared row and cell borders once

Phase 619 measured a CSS 2.1 §17.6.2.1 failure: an equal-width, equal-style row bottom border was painted as a second green band after the cell-origin red border. The table resolver only compared cell borders, and the row box then painted its border independently.

The table layout resolver now compares the adjacent cells and the two rows at each internal horizontal edge. It selects by width, then border-style precedence, then origin (cell over row), hands the winning color/style/width to both cells, and suppresses the row's duplicate top/bottom border on that shared edge. Outer table edges and row-group/column/table origin candidates are intentionally not claimed as implemented here.

The former Phase 619 known failure is now a passing exact-pixel reftest. Added a second exact-pixel case in which a wider row border beats a narrower cell border; both assert the exact four-pixel winning band and a white pixel immediately beyond it, so either a wrong winner or a second paint band fails. The engine regression suite also checks the resolved cell and row overrides and exact bitmap pixels.

Verification on this branch's updated `build/litebird`:
- `python3 tools/conformance/render_check.py --binary build/litebird --filter collapsed_table_ --verbose`: **3/3** collapsed-table pixel reftests pass, including the existing wider-cell case.
- `make render-conformance`: **73/74** reftest pages match, with only the pre-existing AVIF case accounted for; body-origin pages **41/41** and canvas checks **45,016/45,016**.
- `make conformance js-conformance dom-conformance url-conformance xml-conformance wpt diff-trees diff-xml`: exits successfully; HTML tree construction **1,973/1,973**, JS **1,153/1,158**, DOM **678/678**, URL **1,188/1,188**, XML **1,718/1,718**, WPT **9,570/9,824** with all 254 existing failures listed; random-tree comparison has zero differences against corrected parse5; XML differential has zero differences across 4,000 documents and all 3,000 round trips are unchanged.
- `make -j2 suite SUITE=tests/suites/644-collapsed-row-border-precedence.cpp`: **1/1** new engine suite passes.
- `make -j2 test`: **666/666** engine suites and **114/114** cross-origin checks pass.
- After pushing the change, `make -j2 asan-build` and `make -j2 asan-suite SUITE=tests/suites/644-collapsed-row-border-precedence.cpp`: sanitizer build succeeds and the regression suite passes alone.
- `python3 tools/ci/check_suites.py`: new suite is correctly discovered as a standalone test file.
- `python3 tools/ci/check_docs.py`, `check_rows.py`, `check_numbers.py`, and `git diff --check`: pass.

Still open: border origins at row-group, column, column-group, and table levels; outer-edge resolution; hidden-border suppression and side/direction tie-breakers; and broader collapsed-border geometry/painting coverage. This phase does not claim complete collapsed-border conformance.
