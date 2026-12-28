# Finding 1171 — a block box that holds inline content takes no `min-height`, `max-height` or `box-sizing: border-box` height

Status: **fixed by Phase 1171** (this pull request). Row 132 of the table,
`docs/tasks/990-a-block-box-of-inline-content-takes-no-min-or-max-height.md`.
Oracle: Chromium 158.0.8127.0 through `tools/watch/chrome.sh`; jsdom 31.0.0 has
no layout and grades nothing here.

## The cause

One function, two exits, neither of them step 4. `layout_block` resolves a
block's height in four steps and step 4 is the whole of CSS 2.1 §10.6.3 and
§10.7 for it: the declared height is a content-box height unless `box-sizing`
says otherwise, and the used height is then clamped by `min-height` and
`max-height`. A block that holds inline content does not reach step 4 —
`layout_block` calls `layout_inline_formatting_context` and returns — and that
function set

    dimensions.content.height = (s.height >= 0.0f) ? s.height : y_cursor;

at the end of the line layout, and `(s.height >= 0.0f) ? s.height : 0.0f` at
its empty-items return. The declared height went in as a content-box height
whatever `box-sizing` said, and nothing clamped it at all. A block with no
inline content was right by construction, which is how the defect stayed
invisible until a block with text in it was measured:

    min-height: 20px on a one-line box   engine 24px   Chromium 32px
    max-height: 4px, overflow: hidden    engine 24px   Chromium 16px
    box-sizing: border-box, height: 30, padding: 5
                                          engine 40px   Chromium 30px

Step 4 itself had the pair the other way round: minimum then maximum, so
`min-height: 40px; max-height: 20px` answered 20 where Chromium 158 answers
40 on every path — an empty block included. CSS 2.1 §10.4 sets the maximum to
the minimum when the pair is over-constrained.

## The fix

`content_height_from(auto_height)` in `layout_inline_formatting_context`
is step 4's resolution — declared height with `box-sizing`, maximum, then
minimum — applied at both exits; step 4 in `layout_block` swaps its two clamps
to the same order. Widths were already right in both functions.

## What is still open of the row's subject

Floats intruding on an inline path's height: the growth to the lowest float is
`layout_block`'s (row 168), and the inline path does none of it. Percentage
heights against an intrinsic-height parent, and writing modes other than
`horizontal-tb`, were not measured.
