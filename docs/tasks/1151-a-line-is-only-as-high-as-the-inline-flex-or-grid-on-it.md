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

**Still open:** a line that holds an `inline-flex` or `inline-grid` box
is at least as high as the block's `line-height`.

**Done in Phase 1158:** an `inline-flex` or `inline-grid` box is an atomic inline in its line, so the line is at least the block's `line-height` high; its baseline is its first line's when it has no line of its own in flow, and whatever its `overflow`; and with `width: auto` it shrinks to its content (see [phase 1158](../phases/1158-a-line-is-only-as-high-as-the-inline-flex-or-grid-on-it.md)). Still open, as rows of their own: two inline items of an `inline-flex` in a line (the line after is 22 where the browser has 20), and an `inline-block` with `overflow: hidden` puts what follows at 20.46px where the browser has 21px.
