# A float that overflows its block does not band the following sibling's line

A float belongs to the block formatting context it is in, not to the block it is
written in (CSS 2.1 §9.5). When the block that holds a float is not itself a block
formatting context, and the float reaches below that block's bottom, the float still
shortens the lines of the block after it: the next sibling's line starts beside the
float. The engine keeps a float's band in the block that holds it, so a sibling never
sees a band that overflows its block. The sibling's text starts at 0 where Chromium 158
starts it beside the float.

Measured on 3 December 2026 at 800 px wide, `font: 16px/20px serif`, margins zero:

    <div id=c style="width:300px"><div id=f style="float:left;width:60px;height:100px"></div></div>
    <p><span id=t>word here</span></p>

| the answer | Chromium 158 | the engine on `main` at `2ad04f9` |
| :--- | :--- | :--- |
| `#t` left edge | 60 | 0 |
| `#c` height | 0 | 0 |

A float inside its block that does not overflow it cannot band a sibling: the sibling
starts below the block's bottom, where the float is not. So only an overflowing float
shows the defect. It is the third row of the three the row 873 holds; the first two are
fixed (Phase 940), and the static-position part is Phase 1420.

## What is open

- A non-BFC block's floats that reach below its bottom are not carried to the block that
  holds it, so the following sibling's lines are not shortened by them.
- Not part of this task: the `rtl` line's pen, and a block-level positioned box's
  block-start edge in a vertical writing mode (the rest of row 873).

## Files

`src/layout/LayoutBox.cpp` (the float bands of a block and the bands it hands its children),
`tests/suites/`.

## Described in

CSS 2.1 §9.5 (floats in the block formatting context); CSS 2.1 §9.5.1 (the float's
position); `docs/tasks/873-an-absolutely-positioned-box-among-text.md`, the file of row 873.

## Note

Verify the line position with `getBoundingClientRect` of the sibling's span in Chromium,
and with `--dump-paint` in the engine, which draws the word at its line's pen.

## Done by Phase 1787

A block child's floats that reach below it are carried to the block that holds it, in its
coordinates, so the lines after it are shortened by them (
[phase](../phases/1787-a-float-that-overflows-its-block-bands-the-following-sibling.md),
[finding](../findings/1787-a-float-that-overflows-its-block-bands-the-following-sibling.md)).
The rest of row 873 stays open: the `rtl` pen and the vertical block-start edge.
