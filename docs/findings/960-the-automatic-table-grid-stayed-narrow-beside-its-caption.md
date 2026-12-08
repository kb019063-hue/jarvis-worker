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
assigned by the expanded grid. Fixed-layout column sizing is not changed.

## 3. How it was verified

- `make -j2 suite SUITE=tests/suites/960-caption-widens-table-grid.cpp` and
  `make -j2 asan-suite SUITE=tests/suites/960-caption-widens-table-grid.cpp`:
  **1/1 suite passed** in each build.
- `make -j2 reference-diff` → **35 pages and 308 boxes agree** with Chromium
  158.0.8127.0, with **0 disagreements**. The suite checks LTR/RTL, captions
  above/below, a spanning cell and a 20:60:60 grid; the unequal column values
  are within its **0.02px** subpixel tolerance.
- `make -j2 all && make -j2 test` → **914 suites passed** and
  **114/114** cross-origin checks. The required conformance, differential and
  fuzz checks also passed at the floors recorded in [Phase 960](../phases/960-wider-caption-expands-the-automatic-table-grid.md).

## 4. What is still open

Nothing in the reported automatic-layout case remains open. The task does not
change fixed-layout sizing or take on other table-layout differences.
