# A grid container lays its raw text out at `line-height: normal`

**Still open:** `<div style="display:grid">x</div>` with
`font: 10px/12px monospace` is `12.5px` high in the engine and `12px` in
Chromium 158.0.8127.0; with `line-height: 30px` on the container, `12.5px`
against `30px`; beside a block child, `24.5px` against `24px`. Measured on 11
December 2026 on this pull request's head and on `main`.

A flex container is mended since this pull request. `normalize_flex_children`
in `src/layout/LayoutTree.cpp` wraps each run of its raw text in an anonymous
block container flex item (CSS Flexbox 1 §4), which is laid out as line boxes
at the container's used `line-height`: `12px` and `30px` in the two cases
above, and `12px` beside a block child. The grid has no such step, and its text
is laid out at `line-height: normal` — 1.25 times the font size. A grid
container that holds an inline element is wrong in the same way, on the
element: `<span style="line-height:40px">x</span>` in it gives `12.5px`
against `40px`. [980's row](980-an-inline-element-that-is-a-flex-item-has-no-rectangle.md)
is the empty rectangle of such an item.

## Files

`src/layout/LayoutBox.cpp` (`layout_grid`, the style of the anonymous item),
`src/layout/LayoutTree.cpp`, `tests/suites/`

## Described in

CSS 2.1 §9.2.3 (anonymous block boxes), §10.8.1; CSS Grid 1 §4;
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found through the generated box, which is an item beside the text's anonymous
one. Start from the style that item is made with.
