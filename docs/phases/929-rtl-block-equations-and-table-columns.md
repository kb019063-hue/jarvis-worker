# Phase 929 — RTL block equations and table columns

**Finding:** [`docs/findings/929-the-rtl-block-equation-and-table-grid-were-left-to-right.md`](../findings/929-the-rtl-block-equation-and-table-grid-were-left-to-right.md)

The task's measurements, in a 784px containing block starting at x=8, showed
the same direction being ignored in two layout paths: an RTL 50px block started
at x=8 instead of x=742, and the table's first and second 50px cells started at
x=8 and x=58 instead of x=58 and x=8. With left and right margins of 20px and
30px, the block started at x=28 instead of x=712. Text, inline-blocks and
`float:right` already followed direction.

## 1. What was wrong

`LayoutBox::layout_block()` computed the horizontal space left after the
content, padding, border and margins, but used it only to resolve `auto`
margins. When every term was specified, CSS 2.1 §10.3.3 still requires the
equation to balance: the right margin is ignored in an LTR containing block;
the left margin is ignored in an RTL containing block. The engine left both
specified margins alone, so a narrower child stayed at the left edge. The
answer belongs to the containing block's direction, not the child's own
`direction` value.

`LayoutBox::layout_table()` likewise treated a source-order column index as an
x-position counted from the left. For RTL tables, the first source column is on
the right. The collapsed-border resolver also treated logical first/last
columns as physical left/right edges, which would have associated outer and
internal vertical borders with the wrong cells after the grid was reversed.

## 2. What changed

- **`src/layout/LayoutBox.cpp`:** the block equation now keeps its signed free
  space. If all margins are specified and the equation is over-constrained, it
  adds that free space to the containing block's left margin in RTL, or to the
  right margin in LTR. This is limited to in-flow block boxes; inline-blocks,
  floats, out-of-flow boxes and flex/grid children stay on their own layout
  paths. Auto-margin resolution remains unchanged.
- **`src/layout/FloatTableLayout.cpp`:** source-order columns are mirrored within
  the grid for RTL. Cell spans and column-group boxes use the visual start of
  their span. The collapsed-border resolver maps logical vertical boundaries
  and the first/last source columns to their physical border sides in the
  table's direction.
- **`tests/suites/929-rtl-block-equation-and-table-direction.cpp`:** checks
  `dir=rtl` and CSS `direction:rtl` blocks and tables, fixed margins with a
  child whose own direction differs, LTR controls, separated cells and a
  `colspan`, plus the physical outer and internal sides of a collapsed RTL
  table's borders.
- **`tests/reference/corpus/rtl-block-margin-equation.html` and
  `rtl-table-column-order.html`:** add measured RTL/LTR controls. The latter
  checks both `dir=rtl` and CSS `direction:rtl`; `tests/reference/pages.json`
  explains their geometry and `tests/reference/ledger.json` records the
  Chromium measurements.

## 3. How it was verified

- `make -j2 suite SUITE=tests/suites/929-rtl-block-equation-and-table-direction.cpp`
  → **1 suite passed**, including the collapsed-border side assertions.
  `make -j2 asan-suite SUITE=tests/suites/929-rtl-block-equation-and-table-direction.cpp`
  → **1 suite passed** under ASan/UBSan.
- `make fuzz` → **0 findings** across 400 page mutations, 400 pipeline runs,
  600 XML mutations, 2,400 media cases, 5,009 color inputs, 2,000 Brotli
  mutations, and 57 curated plus 150 mutated network cases.
- `make -j2 all && make -j2 test` after merging current `main` → all **895
  engine suites passed** and the cross-origin suite passed **114 checks,
  0 failures**.
- `make -j2 reference-diff-write` → **34 pages, 293 boxes; 34 pages agree
  with Chromium 158.0.8127.0, 0 boxes disagree**; wrote the ledger.
  `make -j2 reference-diff` → the same **34/34 pages and 293/293 boxes**,
  with **0 disagreements** against the clean ledger.
- The CI conformance checks passed: `make conformance` **1973/1973**;
  `make js-conformance` **1154/1158** (0 crashes, 0 timeouts);
  `make dom-conformance` **678/678**; `make url-conformance` **1188/1188**;
  `make xml-conformance` **1718/1718**; and `make wpt` **9570/9824** with
  all **254** remaining failures listed and **0 unlisted**.
- `make diff-trees` → four 1,500-page runs, **0 differing trees** against
  corrected parse5 output.
  `make diff-xml` → **3,958/4,000** generated documents agreed with both
  parsers, **0 Litebird differences** where the parsers agreed, and
  **3,000/3,000** round trips matched both Litebird and Expat.
- `python3 tools/ci/check_docs.py --base origin/main` → **0 failures**;
  `python3 tools/ci/check_suites.py` → **505 suite files** pass the shape
  check after merging current `main`.

## 4. What is still open

The block equation and RTL source-column order from the task are covered. While
probing a wider caption, Phase 929 also found a separate automatic table sizing
difference: Chromium expands the grid to the caption width, while Litebird keeps
the narrower grid. That is left open as [the wide-caption task](../tasks/929-an-explicit-caption-widens-the-table-wrapper-but-not-the-grid.md),
not folded into this fix.
