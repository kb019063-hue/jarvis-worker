# Phase 784 — Resolve table-origin borders at collapsed outer edges

**Finding:** [Finding 784](../findings/784-collapsed-table-outer-edge-border-resolution.md)

A collapsed table with a four-pixel green table border and a two-pixel red cell border painted the table edge and the cell's outer half as separate bands. On the top edge, four green pixels were followed by a red pixel; the corresponding left, right, and bottom edges had the same split. The perimeter was outside the resolver, which only selected winners on internal cell, row, and row-group boundaries.

## What changed

- The resolver now includes the table border as the lowest-origin candidate on each perimeter segment. It compares the existing hidden/width/style ordering and then origin, and carries the winning colour as well as width and style to the cell that paints that segment.
- A perimeter side is resolved when its segments are all covered by cells. Its edge cells paint the full winning border centred on the grid line. The table reserves the outside half of the widest winning border on that side and suppresses its own paint there, preventing a second band. Internal shared cell edges continue to paint half from each adjacent cell.
- A side with uncovered segments keeps the previous table-edge path rather than suppressing paint where there is no cell. Row and row-group candidates at the table perimeter, and other border origins, remain outside this measurement.
- `tests/suites/784-collapsed-table-outer-border-origin.cpp` checks the table-width win, the equal-width/style cell-origin tie, the wider cell-origin win, and the resulting pixel bands. `collapsed_table_wider_table_border_wins_outer_cell_edge` asserts a single four-pixel green band along all four sides and white immediately inside/outside it. The existing table-layout suite now distinguishes full perimeter cell borders from half-width internal shared borders.

## Verification

- `make -j2 all`: builds `build/litebird`.
- `make -j2 suite SUITE=tests/suites/784-collapsed-table-outer-border-origin.cpp`: **1/1** suite passes.
- `python3 tools/conformance/render_check.py --binary build/litebird --filter collapsed_table_wider_table_border_wins_outer_cell_edge --no-self-test --verbose`: **1/1** page matches.
- `make -j2 test`: **789/789** engine suites and **114/114** cross-origin checks pass.
- `make -j2 render-conformance`: **76/78** render pages match; the other two are the pre-existing AVIF-decoder and RTL-inline-order known failures. Body-origin pages pass **41/41** and canvas toDataURL checks pass **45,016/45,016**.
- `make -j2 asan-suite SUITE=tests/suites/784-collapsed-table-outer-border-origin.cpp`: **1/1** suite passes under ASan/UBSan.
- The other repository checks pass their recorded floors: HTML tree construction **1,973/1,973**; JS **1,154/1,158** with the everyday probe **90/90**; DOM **678/678**; URL **1,188/1,188**; XML **1,718/1,718**; WPT **9,570/9,824**, with all 254 failures listed; four differential tree runs of 1,500 pages each have zero differences. `make -j2 diff-xml` compares **4,000** documents: Litebird agrees with both Expat and libxml2 on **3,958**, with **0** differences where the references agree, and there are **13** reference disagreements; **3,000/3,000** XML trees round-trip identically. `make -j2 fuzz` reports zero findings across parser mutations (**400**), pipeline runs (**400**), network cases (**57 curated + 150 mutations**), media formats (**2,400**), CSS Color (**5,009 inputs**), Brotli (**2,000 mutations**) and XML (**600 mutations**). `python3 tools/ci/check_suites.py`, `python3 tools/ci/check_docs.py --base origin/main`, `make check-numbers`, and `git diff --check` pass.

## Scope

This resolves table-versus-cell origin conflicts on fully cell-covered collapsed-table perimeter sides, not complete CSS collapsed-border conformance. Incomplete perimeter coverage, row/row-group borders on the perimeter, column and column-group origins, side/direction tie-breakers, hidden-border geometry, and broader collapsed-border behavior remain unmeasured.
