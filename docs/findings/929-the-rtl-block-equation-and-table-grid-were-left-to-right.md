# Finding 929 — The RTL block equation and table grid were left to right

**Found by:** [the RTL block-positioning task](../tasks/873-in-an-rtl-container-a-narrower-block-stands-at-the-left.md), measured against Chromium 158.0.8127.0.

## 1. What was wrong

In an RTL containing block, CSS 2.1 §10.3.3 assigns the over-constrained
horizontal equation's discrepancy to the left margin. A 50px child in a 784px
containing block starting at x=8 should therefore start at x=742. Litebird left
it at x=8; with `margin-left:20px; margin-right:30px`, it started at x=28
instead of x=712. The layout code resolved `auto` margins but did not balance
the equation when both margins were specified, so the unused space never
reached the physical margin selected by the containing block's direction.

The table grid had the same LTR assumption in another form. Its columns were
positioned by increasing source index from the left, putting two RTL cells at
x=8 and x=58 where the first source column belongs on the right at x=58 and
the second at x=8. The collapsed-border resolver also selected physical left
and right sides as if logical column order were always LTR.

## 2. What changed

- `LayoutBox::layout_block()` now retains signed free space and, only for an
  in-flow block with no auto margins, assigns a nonzero discrepancy to the
  containing block's left margin in RTL or right margin in LTR. Floats,
  inline-blocks, out-of-flow boxes and flex/grid children remain outside this
  equation.
- `FloatTableLayout.cpp` maps source-order columns to mirrored RTL grid
  positions, uses the visual start for spans and column groups, and translates
  logical internal/outer vertical border edges to physical sides.
- The regression suite checks the HTML `dir` attribute and CSS `direction`
  independently, including a child with its own LTR direction, and asserts
  fixed margins, source-cell positions, spans, LTR controls and collapsed
  border winners.

## 3. How it was verified

- `make -j2 suite SUITE=tests/suites/929-rtl-block-equation-and-table-direction.cpp`
  → **1 suite passed**; the same `asan-suite` command passed **1/1** under
  ASan/UBSan.
- `make fuzz` → **0 findings** across its page, layout/pipeline, XML, media,
  color, Brotli and network fuzzers.
- `make -j2 all && make -j2 test` after merging current `main` → all **895
  engine suites passed**, plus **114/114** cross-origin checks.
- `make -j2 reference-diff` → **34/34 pages and 293/293 boxes agree** with
  Chromium 158.0.8127.0, with **0 disagreements**. The 784px block page records
  the RTL width-only child at x=742 and the fixed-margin child at x=712; the
  RTL table page records both attribute and CSS-direction source order.
- The conformance and differential checks also passed: HTML **1973/1973**,
  JavaScript **1154/1158** (0 crashes or timeouts), DOM **678/678**, URL
  **1188/1188**, XML **1718/1718**, WPT **9570/9824** with all 254 remaining
  failures listed and **0 unlisted**, and four `make diff-trees` runs of 1,500
  pages each had **0 differences** against corrected parse5 output.

## 4. What is still open

A wider caption exposes an adjacent but separate table auto-sizing difference:
the wrapper grows to 200px in both engines, but Chromium expands two 50px RTL
columns to 97px each while Litebird leaves them 50px. It is tracked separately
in [the wide-caption task](../tasks/929-an-explicit-caption-widens-the-table-wrapper-but-not-the-grid.md).
