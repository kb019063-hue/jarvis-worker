# Phase 737: Resolve row-group borders on collapsed table edges

Task: `docs/tasks/pixels-are-measured-since-phase-120.md`, collapsed-table border origins. Finding 737.

A focused page put a two-pixel red bottom border on the first cell and a four-pixel green bottom border on its `tbody`. Before the change, the cell edge painted red at y=20–21, then the row-group edge painted separately in green at y=22–24; the shared edge had no single winner.

`FloatTableLayout.cpp` already flattened rows and retained each row group's span, but the collapsed-border resolver considered only cell and row candidates. The resolver now considers a group's top border where its span begins and its bottom border where the span ends, at internal horizontal row boundaries. It compares width, then style, then origin (cell over row over row-group), and propagates the winning width, style and colour to touching cell edges. Row and row-group edges at those internal boundaries are suppressed after resolution, preventing a second paint. Container paint overrides are initialized once before suppression so a one-row container can keep both its top and bottom edges suppressed.

The pixel reftest `collapsed_table_wider_row_group_border_wins_shared_edge` checks that the four-pixel green group border replaces the narrower red cell border as one exact band, with white immediately beyond it. The engine suite covers group bottom and top participation, a wider group winner, and equal-width/style ties against both row and cell origins.

Verification:
- `python3 tools/conformance/render_check.py --binary build/litebird --filter collapsed_table_wider_row_group_border_wins_shared_edge --no-self-test --verbose`: **1/1** page matches.
- `make -j2 suite SUITE=tests/suites/737-collapsed-table-row-group-border-origin.cpp`: **1/1** suite passes.
- `make -j2 test`: **758/758** engine suites and **114/114** cross-origin checks pass.
- `make -j2 render-conformance`: **74/76** render reftests pass; the two remaining cases are the recorded AVIF-decoder and RTL-inline-paint known failures. Body-origin pages pass **41/41** and canvas toDataURL checks pass **45,016/45,016**.
- After pushing the implementation, `make -j2 asan-suite SUITE=tests/suites/737-collapsed-table-row-group-border-origin.cpp`: **1/1** suite passes under ASan/UBSan.
- `python3 tools/ci/check_suites.py`, `python3 tools/ci/check_docs.py --base origin/main`, and `git diff --check`: pass.

Still open: column, column-group and table border origins; outer table edges; hidden-border suppression; side/direction tie-breakers; and broader collapsed-border geometry. This phase is a scoped fix for row-group origins on shared horizontal edges, not a claim of full CSS collapsed-border conformance.
