# A line box that holds an atomic inline is taller than Chromium's: the strut's descent is the font's own

**Still open:** `<div>x<span style="display:inline-block;height:20px"></span></div>`
in `font: 16px/20px monospace` is `24.46px` high in the engine and `25px`
in Chromium 158.0.8127.0; `overflow: hidden` on an inline-block that holds a
block, or on one with text of its own, gives the same two numbers, and in
`font: 10px/12px monospace` an inline-block `10px` high gives `12.2881px`
against `13px`. The line box takes the strut's descent from the font's own
metrics — `15.54px` above the baseline and `4.46px` below it at `16px/20px`
— where Chromium has `15px` and `5px`. Measured on 10 December 2026 on
`86fbc10e3`.

An inline-block that holds a block-level box stood on its bottom margin
edge, as if it had no in-flow line box, until this pull request: it now
stands on the baseline of its last line box in the normal flow (CSS 2.1
§10.8.1), which is `20px` in both for
`<div>x<span style="display:inline-block"><div>y</div></span></div>`.

## Files

`src/layout/LayoutBox.cpp` (`layout_inline_formatting_context`, the strut
and the baseline of an atomic inline), `tests/suites/`

## Described in

CSS 2.1 §10.8.1;
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found through the inline-block parent of a block-level generated box. Start
from `text_baseline` in `layout_inline_formatting_context`, which puts half
the leading above the font's ascent, and from what Chromium's strut is for
this font.
