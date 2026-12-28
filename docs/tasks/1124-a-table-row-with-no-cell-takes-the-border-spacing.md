# A table row with no cell takes the border spacing above and below it

Found by the landing session on 14 December 2026 on the page that tried
#1113 (a table box's height is the greater of its `height` and what its
rows need; Avocet), and older than it: `main` at `f102262` answers so
without #1113.

`<table><tr></tr></table>`, a table whose only row has no cell, with no
`height` of its own. Chromium 158 gives the row nothing, so the table is
as high as its padding and border. `main` adds the border spacing above
the row and below it (2px each by default), as if the row held a cell:

| the table has | `offsetHeight` in Chromium 158 | on `main` |
| :--- | ---: | ---: |
| nothing more | 0 | 4 |
| `box-sizing: border-box; padding: 4px` | 8 | 12 |
| `padding: 4px` | 8 | 12 |
| `border: 3px solid` | 6 | 10 |
| `border-collapse: collapse; border: 3px solid` | 0 | 6 |
| `border-spacing: 5px` | 0 | 10 |

The element after the table begins that much too low, and the computed
`height` says the same (`4px` for `0px`). The loop is the one in
`layout_table` (`src/layout/FloatTableLayout.cpp`) that walks the rows
and moves `y_cursor` by the spacing for every row, whether or not it
has a cell.

**Landed with #1113 under the rule of 14 December 2026**
(`docs/rules/landing.md`, "What a pull request shows and did not make").
Until #1113 a `height` on the table was taken as it stood and the rows
were not asked, so with `height: 0` (or `height: 10px` beside
`box-sizing: border-box; padding: 4px`) `main` had the browser's answer
by accident. #1113 makes the height the greater of the two, as the
standard says, and the figure of the table above comes through: 20 lines
of the page `th` are lost (17 with `height: 0`, 3 with `height: 10px`),
each of them answering what `main` answers for the same table with no
`height`. The page has 8,283 lines (1,616 tables); 1,087 are mended and
nothing else is lost. The page, its script and the counts are in the
note 7695835386 in #1113; the same counts on `main` `f102262` are in the
note of the watch that landed it.

**Done in Phase 1126** (`docs/phases/1126-a-table-row-with-no-cell-takes-no-border-spacing.md`,
`docs/findings/1126-a-row-with-no-cell-still-stepped-y-cursor-by-border-spacing.md`):
a table with zero materialized columns (`column_count == 0`) adds neither
horizontal nor vertical `border-spacing` around cell-less rows, while a
cell-less row inside a table with `column_count >= 1` keeps its grid row
spacing as Chromium 158 does, and row-less row groups (`<thead></thead>`,
`<tbody></tbody>`, `<tfoot></tfoot>`) take zero spacing and sit at their flow
position. (`border-collapse: collapse; border: 3px solid` on a zero-column
table remains `6px` until collapsed-border resolution suppresses table borders
when the grid has no cells/columns.)
