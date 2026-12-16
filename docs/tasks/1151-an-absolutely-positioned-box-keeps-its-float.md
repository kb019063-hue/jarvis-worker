# An absolutely positioned box keeps its float

Found by the landing session on 16 December 2026 on the page that tried
#1129 (a generated box with no text that is floated or positioned has a
box; Whimbrel), and older than it: `main` at `e259f78` answers so
without #1129.

CSS 2.1 §9.7: a box with `position: absolute` or `fixed` has the computed
`float` of `none`. On `main` it keeps its `float` and is laid out as a
float: the text beside it moves over.

| asked, the box `position: absolute; float: left; left: 300px; top: 40px; width: 40px; height: 30px` before the word | Chromium 158 | on `main` |
| :--- | :--- | :--- |
| a `<span>`: the left of the word; its computed `float` | 0; `none` | 40; `left` |
| a `::before` with `content: "x"`: the same | 0; `none` | 40; `left` |
| a `::before` with `content: ""` and `display: block`: the same | 0; `none` | 40; `left` |
| a `::before` with `content: ""`: the same | 0; `none` | 0; `left` |

The last line is right on `main` only because a generated box with no
text had no box at all there.

**Landed with #1129 under the rule of 14 December 2026**
(`docs/rules/landing.md`, "What a pull request shows and did not make").
#1129 gives that last box its box, as the browser does, and the box then
floats as every other absolutely positioned box of `main` does: 24 lines
of the page `gp` are lost at `6ce0fc4`, the left of the word beside a
`::before` or `::after` with `position: absolute; float: left` and
`content: ""`, in a block, an inline-block, a table cell and a list item,
with no `display`, `inline` and `inline-table`. The control is the same
box with `content: "x"`, on `main`: 40 where the browser has 0, in all
24; and the first line of the table, an element. The page has 15,361
lines; 160 are mended, 24 lost. The pages, the control and the counts are
in the note of 16 December in #1129 that says it holds.

**Done in Phase 1161** ([phase](../phases/1161-an-absolutely-positioned-box-does-not-keep-its-float.md),
[finding](../findings/1161-out-of-flow-a-float-is-no-float.md)): the cascade
clears `float_type` for a box that is out of flow — in `resolve_style`, after
the blockification of Phase 940, and in `resolve_pseudo_element` for a
generated box — so nothing is floated, and the read path answers `none` where
the declaration says `left`. The declaration is untouched: `cssText` and
`style.getPropertyValue('float')` keep `left`, and a box that comes back into
flow reads its float again. On the page written for the phase (65 lines, 15
cases) `main` differs from the browser at 17, this branch at 3, mended 14,
LOST 0; the 3 are the word's left as a font metric.

**Still open:** nothing of this row. A `::backdrop`'s `float` is not asked —
the top layer's `position` is not written by anything here — and the word's
left as a font metric (`9.6328125` against Chromium's `9.640625`) is no
float's business.
