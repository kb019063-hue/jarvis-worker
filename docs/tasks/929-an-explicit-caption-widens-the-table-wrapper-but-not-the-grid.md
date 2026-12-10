# An explicitly sized caption widens the table wrapper but not the grid

**Found by Phase 929** ([phase](../phases/929-rtl-block-equations-and-table-columns.md)) while measuring RTL table column order. A table with `dir="rtl"`, `border-spacing:2px`, no specified table width, a 200px caption and two 50px cells has a 200px wrapper in both engines. Chromium 158.0.8127.0 expands the grid to 200px and lays out 97px cells at x=109 and x=10 (the body starts at x=8). Litebird kept a 106px grid and 50px cells at x=62 and x=10.

**Done in Phase 960** ([phase](../phases/960-wider-caption-expands-the-automatic-table-grid.md), [finding](../findings/960-the-automatic-table-grid-stayed-narrow-beside-its-caption.md)): automatic table layout now grows the columns proportionally when an explicit caption is wider than the grid, and cells fill their assigned spans. The regression covers LTR/RTL, captions above/below, a spanning cell, unequal columns, and a fixed-layout preservation control. The proportional distribution follows Chromium; CSS 2.1 §17.5.2.2 leaves the automatic algorithm to the user agent.

**Still open:** none in this task's automatic-layout case. A fresh broader browser trial mended 12 of main's 19 differing lines with no losses. Its remaining subpixel unequal-RTL differences are within the suite's 0.02px tolerance; the fixed-layout and 300px-table/200px-caption differences are unchanged from main and outside this task's scope. See [Phase 960](../phases/960-wider-caption-expands-the-automatic-table-grid.md) for the measurements.

## Files

- `src/layout/FloatTableLayout.cpp`: automatic caption extent and proportional column-width distribution.
- `tests/suites/960-caption-widens-table-grid.cpp`: per-PR regression suite.
- `tests/reference/corpus/table-caption-widens-grid.html`, `tests/reference/pages.json` and `tests/reference/ledger.json`: Chromium differential case and its ledger entry.

## Described in

- [Phase 929](../phases/929-rtl-block-equations-and-table-columns.md), which isolated the mismatch while fixing source-column order.
- CSS 2.1 §§17.4 and 17.5.2.2: captions and the table wrapper; automatic table layout is user-agent-defined.

## Note

The discovery probe was not kept in the passing corpus. The permanent reference page covers both directions and caption sides, spanning cells, and the unequal 20:60:60 column case.
