# An inline generated box takes no padding, border or margin: it is laid out as its text alone

**Still open:** `<div style="display:inline-block">host</div>` with
`#h::before { content: "x"; display: inline; padding: 4px; border: 1px solid #000 }`
is `48.16px` wide in the engine and `58.17px` in Chromium 158.0.8127.0; with
`content: ""` `38.53px` against `48.53px`, and with `margin: 0 5px` beside that
padding and border `38.53px` against `58.53px` — the `10px` of padding and
border, and the margins, are nowhere in the line, which is as wide as the text
alone. A real `<span style="padding:4px;border:1px solid #000"></span>` in the
same host is counted (`48.53px` in both), and `getComputedStyle(h, "::before")`
answers `inline`, `auto`, `auto`, `4px` and `1px` in both. Measured on 11
December 2026 on this pull request's head and on `main`, in
`font: 16px/20px monospace`. In a flex or grid container the box is blockified
into an item, which has its padding and border, since the fourth change of
Phase 990; what is open is the inline box of a block or inline-block host, and
an inline box with no text in it, which is not generated at all there.

## Files

`src/layout/LayoutTree.cpp` (`generated_box`, the inline branch),
`src/layout/LayoutBox.cpp` (`layout_inline_formatting_context`,
`collect_items`: where an inline box's edges reach the line), `tests/suites/`

## Described in

CSS 2.1 §9.2.2 and §10.3.1 (the horizontal margins, borders and padding of a
non-replaced inline box are respected); CSS Pseudo-Elements 4 §4.1;
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found on the widened page of 11 December, where the landing session's box
`content '' padding 4 border 1` is `10px` short in every host that shrinks to
fit. The inline branch is the text box of Phase 215, which has no edges: start
from what an `InlineNode` with a padding does in `collect_items` that a
`TextNode` with the same style does not.
