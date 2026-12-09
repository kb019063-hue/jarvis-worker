# A flex or grid container lays its raw text out at `line-height: normal`

**Still open:** `<div style="display:flex">x</div>` with
`font: 10px/12px monospace` is `12.5px` high in the engine and `12px` in
Chromium 158.0.8127.0; with `line-height: 30px` on the container, `12.5px`
against `30px`; a grid container the same; beside a block child, `12.5px`
against `12px` (flex) and `24.5px` against `24px` (grid). The anonymous item
that wraps the raw text takes `line-height: normal` — 1.25 times the font
size — and not the container's. Measured on 9 December 2026 on the merge
base `a7a3bcee`.

The block-level generated box of Phase 990 in a flex or grid container
shares the row: the box is an item beside the text's anonymous one, and the
container is `12.5px` or `24.5px` where Chromium has `12px` or `24px`.

## Files

`src/layout/LayoutBox.cpp` (`layout_flex`, `layout_grid`, the style of the
anonymous item), `tests/suites/`

## Described in

CSS 2.1 §9.2.3 (anonymous block boxes), §10.8.1; CSS Flexbox 1 §4; CSS Grid 1
§4; `docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`,
§4

## Note

Found through the generated box, which is an item beside the text's
anonymous one. Start from the style that item is made with.
