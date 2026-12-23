# In an `rtl` container a table, a flex container and an absolutely positioned box with no inset stand at the left, and a block with `margin-inline-start` stands where one with `margin-left` does

**Done in Phase 1304**
([phase](../phases/1304-rtl-tables-flex-grid-abspos-and-logical-margins.md),
[finding](../findings/1304-rtl-tables-flex-grid-abspos-and-logical-margins.md)):
every case in the table below now matches Chromium 158 (`26/26` boxes on the
measurement page, up from `2/26` on `origin/main` at `2b9a8acdf`).
`resolve_in_flow_horizontal_margins` now runs after `layout_flex`,
`layout_grid`, and `layout_table` as well as `layout_block`; `Display::InlineTable`
is parsed, blockified, and aligned as an atomic inline (including after text
in RTL lines via `U+FFFC`); `layout_flex` and `layout_grid` honour
`direction: rtl` along the inline/main axis; `resolve_out_of_flow_positions`
uses the inline-start (right) static edge when `static_parent` is RTL;
the `dir` presentational hint settles before `settle_axis` resolves logical
properties; and automatic definite-width tables resolve percentage widths and
grow `auto` columns toward `max-content` before fixed columns while setting
`ignore_own_width = true` on all cells.

Measured on 8 December 2026 against Chromium 158, re-verified in Phase 1304
on all 12 rows (in a `<div style="direction:rtl;width:400px">` unless noted):

| the box | `origin/main` (`2b9a8acdf`) | Phase 1304 & Chromium 158 |
| :--- | :--- | :--- |
| a `<table>` of two cells, 100px and 60px, with no `direction` of its own: the table | `0 0 160 20` | `240 0 160 20` |
| its first cell | `60 0 100 20` | `300 0 100 20` |
| the same table as `display: inline-table`: its first cell | `60 0 100 20` | `300 0 100 20` |
| a table with `direction: ltr` in the container: its first cell | `0 0 100 20` | `240 0 100 20` |
| `<table style="direction:rtl; margin-left:auto">`, one cell of 100px, in an `ltr` container: the table | `0 0 100 20` | `300 0 100 20` |
| a table with `margin: 0 auto`, one cell of 100px: the table | `0 0 100 20` | `150 0 100 20` |
| `<div style="display:flex; width:100px; height:20px">` | `0 0 100 20` | `300 0 100 20` |
| the container itself `display:flex; direction:rtl`: its first item, 100px wide | `0 0 100 20` | `300 0 100 20` |
| `<div style="position:absolute; width:100px; height:20px">` with no inset, the container `position:relative` | `0 0 100 20` | `300 0 100 20` |
| a block of 100px with `margin-inline-start: 30px` (`dir="rtl"` on self -> `margin-right: 30px`, `0 0 100 20` vs `30 0 100 20`; in RTL parent `margin-left: 30px` -> `0 0 100 20` vs `30 0 100 20`) | `270 0 100 20` / `30` | `270 0 100 20` / `0` |
| `<table style="direction:rtl; width:300px">`, its first cell `width:100px`, the other with no width | `104.4 0 100 20` | `200 0 100 20` |
| `<table style="direction:rtl; width:100%">`, cells of `width:100px` and `width:60px`: the last cell | `0 0 60 20` | `0 0 150 20` |

**Still open:** nothing from this row.

## Files

`include/litebird/css/StyleResolver.hpp`, `src/css/StyleResolver.cpp`,
`src/layout/LayoutBox.cpp`, `src/layout/FloatTableLayout.cpp`,
`tests/suites/1304-rtl-tables-flex-grid-abspos-and-logical-margins.cpp`,
`tests/suites/1112-table-cell-user-agent-padding.cpp`,
`tests/test_suite.cpp`, `tests/render/reftests.json`

## Described in

`docs/phases/1304-rtl-tables-flex-grid-abspos-and-logical-margins.md`;
CSS 2.1 §10.3.3, §10.3.7, §10.8.1, §17.5.2; CSS Display 3 §2.1;
CSS Flexbox 1 §9; CSS Grid 1; CSS Logical Properties 1 §4.
