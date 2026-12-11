# An inline generated box in a grid or flex container is not blockified: its `height`, margins and padding are not applied

**Done in Phase 990** ([phase](../phases/990-a-block-level-generated-box-is-in-the-elements-flow.md),
[finding](../findings/990-a-generated-box-was-a-text-box-whatever-its-display.md)):
the box is an item of its own in a flex container and in a grid container, a
block box with the pseudo-element's own style and its text as an inline text
node inside it; an inline box with no text in it is generated there as the
empty block box it is blockified into. `blockified_generated_box`,
`normalize_flex_children` and `normalize_grid_children` in
`src/layout/LayoutTree.cpp`; the `x1` to `x4` and `x11` to `x13` rows of the
suite.

It was open at this pull request's head `88f5ed5` and on `main`: in
`<div style="display:grid"><span>a</span></div>` with
`font: 16px/20px monospace`, `::before { content: ""; display: inline; height: 10px }`
gave a host `20px` high in the engine and `30px` in Chromium 158.0.8127.0;
`content: "x"; display: inline; height: 30px; margin: 5px 0` gave `50px`
against `60px`; `content: ""; display: inline; padding: 4px; border: 1px solid #000`
`20px` against `30px`; `content: "x"; display: inline; line-height: 40px` `40px`
against `60px`. In a flex container it was the same: `20px` against `40px` for
the second, in `<div style="display:inline-flex"><span>a</span></div>`.
Chromium blockifies the box into an item, so its `height`, its vertical margins
and its padding are the item's; the engine wrapped its text in an anonymous item
and dropped them. Measured on 11 December 2026.

A real `<span style="height:10px">x</span>` in a grid container is `12.5px`
against `10px`, and `<span style="line-height:40px">x</span>` in a flex
container `12.5px` against `40px` (`font: 10px/12px monospace`): an inline
element that is an item is not blockified either, which is what
[980's row](980-an-inline-element-that-is-a-flex-item-has-no-rectangle.md)
says of its rectangle. That row is open; this one is the generated box's.

## Files

`src/layout/LayoutTree.cpp` (`generated_box`, `normalize_flex_children`,
`normalize_grid_children`), `src/layout/LayoutBox.cpp` (`layout_flex`,
`layout_grid`), `tests/suites/`

## Described in

CSS Display 3 §2.7 (blockification: the display type of a flex or grid item is
blockified); CSS Flexbox 1 §4; CSS Grid 1 §4;
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §2
and §4

## Note

Found on the widened page of 11 December: 96 of the 126 lines its grid host
still has wrong are these. It was mended with the landing session's third
send-back: start from where the text of an inline box in a flex or grid
container is wrapped — the anonymous item gets the container's style, and the
box's own style is not read.
