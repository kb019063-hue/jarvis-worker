# A table cell's 1px padding is answered by `getComputedStyle` and not laid out

**Done in Phase 1112** ([phase](docs/phases/1112-table-cell-padding.md),
[finding](docs/findings/1112-table-cell-padding.md)): plain HTML cell padding
now reaches layout and computed style as an HTML presentational hint. A table's
`cellpadding` and author cascade override it. Other table sizing and logical
padding discrepancies remain as recorded in the phase.

Before the fix, `<td>host</td>` with `font: 16px/20px monospace` was `20px`
high and `38.53px` wide in the engine, and `22px` and `40.53px` in Chromium
158.0.8127.0, while `getComputedStyle(td).paddingTop` was `1px` in both.
Measured on 10 December 2026 on `86fbc10e3`.

The table-cell rows of the suite of Phase 990 give their cells a padding
and a border of their own, so that this does not stand between them and
Chromium.

## Files

`include/litebird/dom/TableCellPadding.hpp`, `src/css/StyleResolver.cpp`,
`src/js/DomStyleBindings.cpp`, `src/layout/FloatTableLayout.cpp`,
`src/layout/LayoutBox.cpp`, `src/layout/LayoutTree.cpp`, `tests/suites/`

## Described in

`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found while the table-cell rows of the suite of Phase 990 were measured
against Chromium, on 10 December 2026. Although the two UA sheets prompted the
investigation, the browser comparison showed that the padding has the cascade
semantics of a presentational hint, not a UA declaration.
