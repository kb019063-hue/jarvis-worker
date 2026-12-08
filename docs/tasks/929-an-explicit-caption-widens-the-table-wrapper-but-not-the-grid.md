# An explicitly sized caption widens the table wrapper but not the grid

**Found by Phase 929** ([phase](../phases/929-rtl-block-equations-and-table-columns.md)) while measuring RTL table column order. A table with `dir="rtl"`, `border-spacing:2px`, no specified table width, a 200px caption and two 50px cells has a 200px wrapper in both engines. Chromium 158.0.8127.0 expands the grid to 200px and lays out 97px cells at x=109 and x=10 (the body starts at x=8). Litebird keeps a 106px grid and 50px cells at x=62 and x=10. This is table auto-sizing in the presence of a wider caption, not the source-order reversal fixed by Phase 929.

**Still open:** determine and implement the auto table layout required when an explicitly sized caption is wider than the grid. Cover the caption's effect on grid/column widths with LTR and RTL tables, and compare the results with Chromium and CSS 2.1.

## Files

- `src/layout/FloatTableLayout.cpp`: caption extent and automatic column-width distribution.
- `tests/reference/corpus/rtl-table-column-order.html`: candidate differential page to extend when the mismatch is fixed.

## Described in

- [Phase 929](../phases/929-rtl-block-equations-and-table-columns.md), which isolated this sizing difference while fixing source-column order.

## Note

The probe that found this was not kept in the passing reference corpus: adding it produced two expected Chromium disagreements and would have made the corpus ledger fail. Reproduction: a separate-layout RTL table with a 200px-wide caption above two 50px cells and 2px border spacing.
