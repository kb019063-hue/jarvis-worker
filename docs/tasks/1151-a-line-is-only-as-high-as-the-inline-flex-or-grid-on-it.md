# A line is only as high as the inline-flex or inline-grid on it

Found by the landing session on 16 December 2026 on the page that tried
#1135 (a grid container lays its own text out at its `line-height`;
Greenshank), and older than it: `main` at `e259f78` answers so without
#1135.

A line box is at least as high as the `line-height` of the block it is
in (the strut, CSS 2.1 §10.8.1). On `main` a line that holds an
`inline-flex` or an `inline-grid` box is as high as that box, also where
the box is lower than the block's `line-height`. An `inline-block` is
right.

| asked, in a block with `line-height: 20px`, the box with `line-height: 1` and a font of 16px: the height of the box; the top of the next block | Chromium 158 | on `main` |
| :--- | :--- | :--- |
| `display: inline-flex` with the text `text` | 16; 20 | 16; 16 |
| `display: inline-flex` with `<div>text</div>` | 16; 20 | 16; 16 |
| `display: inline-grid` with `<div>text</div>` | 16; 20 | 16; 16 |
| `display: inline-grid` with the text `text` | 16; 20 | 20; 20 |
| `display: inline-block`, both ways | 16; 20 | 16; 20 |

The fourth line has its next block right on `main` only because the
grid's own text was a box of 20px there, whatever the `line-height`.

**Landed with #1135 under the rule of 14 December 2026**
(`docs/rules/landing.md`, "What a pull request shows and did not make").
#1135 lays a grid's own text out at the grid's `line-height`, so the box
of the fourth line is 16px high as in the browser, and the line it sits
on is then 16px as in the other three: 10 lines of the page `gt` are
lost at `5b2ae4b`, the top of the block after an `inline-grid` with
`line-height: 1` and its own text (3 of the 10 stand under the row
`1151-white-space-alone-that-pre-keeps-is-a-flex-or-grid-item` too). The
control is the third line of the table, on `main`. The page has 1,153
lines; 201 are mended, 16 lost. The page, the controls and the counts
are in the note of 16 December in #1135 that says it holds.

**Landed with #1157 under the same rule** (written by the landing session
on 16 December 2026, in #1166). #1157 takes a run of white space alone
out of the items of a flex or grid container. An `inline-grid` with one
space under `white-space: pre` is then 0 high, as in the browser, and the
line it sits on is 0 high too, where the browser's is 20: 3 lines of `gt`
are lost at `c621b6e`, the top of the block after it (with no width, with
two columns of 100px and with `width: 120px`). `main` had them right only
because the space was an item of 20px. The control is the third line of
the table, which `main` and #1157 answer alike (16; 16 on the page `gk`).
`gt` has 1,153 lines, 28 mended and 3 lost; the new page `fi` has 961,
188 mended and none lost. The pages and the counts are in the note of
16 December in #1157 that says it holds.

**Still open:** a line that holds an `inline-flex` or `inline-grid` box
is at least as high as the block's `line-height`.
