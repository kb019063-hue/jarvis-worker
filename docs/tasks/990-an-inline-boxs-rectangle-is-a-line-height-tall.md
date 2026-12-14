# An inline box's rectangle is as tall as its line-height, where Chromium 158 gives the font's own height

**Still open:** `<span>one</span>` in a line of `font: 10px/12px monospace`
has a `getBoundingClientRect().height` of `12px` in the engine and `11px` in
Chromium 158.0.8127.0; with `line-height: 30px` on the span, `30px` against
`11px`. An inline element's rectangle is the union of its line-box
fragments, and a fragment is as tall as the line. Measured on 9 December
2026 on the merge base `a7a3bcee`.

With a block-level box inside the inline — a `<div>` in the span, or the
block-level generated box of Phase 990 — the inline's rectangle is `24px`
here and `23px` in Chromium: the block's `12px` and one line of the inline,
which Chromium measures at the font's own height.

## Files

`src/layout/LayoutTree.cpp` (the union of line-box fragments for an inline
element), `src/layout/LayoutBox.cpp` (`layout_inline_formatting_context`),
`tests/suites/`

## Described in

CSSOM View §6 (`getBoundingClientRect` is the union of the border boxes);
CSS 2.1 §10.8.1 (the inline box and the line box); Chromium 158.0.8127.0,
measured on 9 December 2026;
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found through the inline element that holds a block-level generated box;
wrong on every inline element. What the two should be is not settled here:
the standard's inline box is a line-height tall, and Chromium's rectangle is
the font's.
