# A float inside an inline box is not laid out

**Still open:** `<div style="display:inline-block"><span>one<i style="float:left;width:20px;height:10px"></i>two</span></div>`
in `font: 16px/20px monospace` is `57.8px` wide in the engine and `77.81px`
in Chromium 158.0.8127.0, and the float has no box at all: its rectangle is
`0px` by `0px` where Chromium gives `20px` by `10px` at the top left of the
host, with the text beside it. The float is a child of an inline box, and
neither the block path (`layout_block`, which places the floats among its own
children) nor the inline formatting context (`layout_inline_formatting_context`,
step 2b, which places the floats among its own children) sees it. A generated
box that floats in a `span` host is dropped the same way. Measured on 10
December 2026 on `86fbc10e3` and on `main`.

## Files

`src/layout/LayoutBox.cpp` (`layout_inline_formatting_context` step 2b,
`collect_items`), `src/layout/LayoutTree.cpp` (`normalize_block_children`),
`tests/suites/`

## Described in

CSS 2.1 §9.5 (a float is placed in the block formatting context its box is in,
whatever inline box holds it);
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found through the `span` host of the landing session's page of 10 December
2026, whose floated generated boxes are not laid out. Start from where the
inline formatting context places the floats that share it: it walks
`children` of the box that has the lines, and an inline box's children are
not in that list.
