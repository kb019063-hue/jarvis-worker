# Finding 960 — the automatic table grid stayed narrow beside its caption

**Found by:** [the wide-caption task](../tasks/929-an-explicit-caption-widens-the-table-wrapper-but-not-the-grid.md), while measuring RTL table column order against Chromium 158.0.8127.0.

## 1. What was wrong

An explicit caption width contributed to the table wrapper's extent but not to
the automatic grid. A table with a 200px caption, two 50px cells and 2px
spacing therefore had a 200px wrapper but a 106px grid in Litebird; Chromium
expanded the grid to 200px and gave each cell 97px. The grid's source order and
span placement must continue to follow `direction`, and unequal columns must
keep their relative widths as the grid grows.

CSS 2.1 §17.4 describes captions as part of the table wrapper; §17.5.2.2
leaves automatic table layout to the user agent. Chromium is the measured
reference for the width distribution chosen here.

## 2. What changed

When an explicit caption is wider than the automatic grid, its excess width is
used to scale the columns proportionally, after accounting for border spacing.
Zero-width columns share the available extent evenly. Cells then fill the spans
assigned by the expanded grid. Fixed-layout column sizing is unchanged and has
a preservation control in the regression suite.

## 3. How it was verified

- The targeted suite and its ASan/UBSan run each passed **1/1**.
- `make -j2 reference-diff` → **35 pages and 308 boxes agree** with Chromium
  158.0.8127.0, with **0 disagreements**. The reference page checks LTR/RTL,
  captions above/below, a spanning cell and the unequal 20:60:60 grid; the
  separate suite allows **0.02px** for subpixel rounding.
- The browser trial against `main` at `0870c98` mended **12/19** of its
  differing lines with **0 LOST**. The three remaining unequal-RTL lines are
  within 0.011px. Two fixed-layout widths (50px here, 97px in Chromium) and two
  explicitly-wide-table cell widths (50px here, 147px in Chromium) are
  unchanged from `main` and outside the automatic caption-widens-grid case.
- On the merged tree, `make -j2 all && make -j2 test` passed **917 suites** and
  **114/114** cross-origin checks. HTML tree construction passed **1973/1973**;
  JS **1154/1158**; DOM **678/678**; URL **1188/1188**; XML **1718/1718**; and
  WPT **9570/9824**, with all 254 remaining failures listed and none unlisted.
  The differential and fuzz checks also passed; details are recorded in
  [Phase 960](../phases/960-wider-caption-expands-the-automatic-table-grid.md).

## 4. Scope

The requested automatic-layout behavior is complete. The fixed-layout and
explicitly-wide-table differences above remain known, unchanged browser
mismatches outside this task; they are not represented as passes in the
automatic-only reference corpus.
