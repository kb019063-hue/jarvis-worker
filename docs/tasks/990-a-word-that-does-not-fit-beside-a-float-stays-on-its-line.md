# A word that does not fit beside a float stays on the float's line

**Measured before Phase 1195:** `<div style="width:50px"><i style="float:left;width:47px;height:12px"></i>host</div>`
in `font: 16px/20px monospace` is `20px` high in the engine and `32px` in
Chromium 158.0.8127.0: the word is put beside the float, at `left: 47px`, where
`47px + 38.53px` is wider than the box, and Chromium puts it on the line under
the float, at `top: 12px`. A float `20px` wide in the same box, `ho st` beside
a float `47px` wide, and an inline-block `38px` wide beside it are the same:
the first item of a line that does not fit in what the float leaves is not
moved below the float. Measured on 10 December 2026 on `86fbc10e3` and on
`main`.

## Files

`src/layout/LayoutBox.cpp` (`layout_inline_formatting_context`, the line
breaking loop and `measure_band`), `tests/suites/`

## Described in

CSS 2.1 §9.5.1 (a line box beside a float);
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found while the float of a generated box was placed on the line box it comes
on, which the landing session's check of 10 December 2026 asked for. Start
from the wrap check `current_x + item.width > line_capacity`, which is only
made when the line has a fragment on it: an empty line whose first item is
wider than the band is left where it is.

**Done in Phase 1195** ([phase](../phases/1195-first-item-around-floats.md),
[finding](../findings/1195-first-item-around-floats.md)): the first unbreakable
inline item moves to a band it fits, or below the floats when it is too wide
for the whole block. Retained limitations on Unicode and intra-word break
opportunities are recorded separately in the
[min-content and line-breaking task](990-the-widest-word-is-estimated-at-0-55em-a-character.md).
