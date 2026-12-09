# An inline-block that holds a block-level box stands on its bottom margin edge, not on the baseline of its last line

**Still open:** `<div style="display:inline-block"><i style="display:block">x</i>one</div>`
in a line of `font: 10px/12px monospace` makes the line box `26.288px` high
in the engine and `24px` in Chromium 158.0.8127.0; with two block children
the same; with text alone both are `12px`. The engine aligns the
inline-block as if it had no in-flow line box — and then the baseline is the
bottom margin edge (CSS 2.1 §10.8.1) — though its last line is in an
anonymous block of its own. Measured on 9 December 2026 on the merge base
`a7a3bcee`.

With `overflow: hidden` on the inline-block the bottom margin edge is the
baseline in both, and the `26.288px` against `27px` there is the strut: the
engine's line box takes the font's own descent, `2.2881px`, where Chromium
has `3px`, which is also what an empty inline-block `20px` high on the
baseline shows (`22.288px` against `23px`).

The inline-block parent of a block-level generated box is laid out so: the
element itself is `24px` high in both, and the line it stands in is
`26.288px` here.

## Files

`src/layout/LayoutBox.cpp` (`layout_inline_formatting_context`, the baseline
of an atomic inline), `tests/suites/`

## Described in

CSS 2.1 §10.8.1 (the baseline of an inline-block);
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found through the inline-block parent of a block-level generated box. Start
from where the line's code looks for the last line box of an atomic inline.
