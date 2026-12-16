# A logical margin or padding on an element with `dir="rtl"` is on the left-to-right side in the layout

Found by the landing session on 16 December 2026 on the pages that tried
#1150 (the layout applies a logical margin or padding; Ptarmigan). Before
#1150 the layout applied no logical margin or padding at all; with it the
inline ones go to the side the direction names. Where the direction comes
from `direction: rtl` (in the style attribute before or after the
declaration, from a rule, inherited, or from `dir="rtl"` on an ancestor)
that side is the browser's. Where it comes from the element's own
`dir="rtl"`, the layout takes the left-to-right side, and the computed
value takes the right one: the two disagree.

| asked, in a block 400px wide | Chromium 158 | `main` before #1150 | with #1150 |
| :--- | :--- | :--- | :--- |
| `<div dir="rtl" style="margin-inline-start: 30px">`: the box's left and width | 0, 370 | 0, 400 | 30, 370 |
| the same with `margin-inline-end: 30px` | 30, 370 | 0, 400 | 0, 370 |
| the same with `margin-inline: 10px 30px` | 30, 360 | 0, 400 | 10, 360 |
| `<div dir="rtl" style="padding-inline-start: 30px"><div>x</div></div>`: the left and width of what is in it | 0, 370 | 0, 400 | 30, 370 |
| the first line's computed `margin-left` and `margin-right` | `0px`, `30px` | `0px`, `30px` | `0px`, `30px` |
| `<div style="direction: rtl; margin-inline-start: 30px">`: the box's left and width | 0, 370 | 0, 400 | 0, 370 |

No line is lost by it: every one of these was wrong before #1150 too. The
pages are `rt` and `pi` in the note of 16 December in #1150 that says it
holds (`rt` 325 lines, 3 of them these; `pi` 71 lines, 14 of them these),
and 5 lines of `rv` on a `ul` with `dir="rtl"`.

**Open:** an element's own `dir` attribute decides the side of its logical
margins and paddings in the layout, as its `direction` does. As the
landing session read the diff: `apply_longhand` maps the logical name with
the direction the style has when the declaration is applied, and the
attribute's hint is applied after the block.
