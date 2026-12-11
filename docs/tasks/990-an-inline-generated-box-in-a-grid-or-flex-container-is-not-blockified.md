# An inline generated box in a grid or flex container is not blockified: its `height`, margins and padding are not applied

**Still open:** in `<div style="display:grid"><span>a</span></div>` with
`font: 16px/20px monospace`, `::before { content: ""; display: inline; height: 10px }`
gives a host `20px` high in the engine and `30px` in Chromium 158.0.8127.0;
`content: "x"; display: inline; height: 30px; margin: 5px 0` gives `50px`
against `60px`; `content: ""; display: inline; padding: 4px; border: 1px solid #000`
`20px` against `30px`; `content: "x"; display: inline; line-height: 40px` `40px`
against `60px`. In a flex container it is the same: `20px` against `40px` for
the second, in `<div style="display:inline-flex"><span>a</span></div>`.
Chromium blockifies the box into an item, so its `height`, its vertical margins
and its padding are the item's; the engine wraps its text in an anonymous item
and drops them. Measured on 11 December 2026 on this pull request's head and on
`main`.

A real `<span style="height:10px">x</span>` in a grid container is `12.5px`
against `10px`, and `<span style="line-height:40px">x</span>` in a flex
container `12.5px` against `40px` (`font: 10px/12px monospace`): an inline
element that is an item is not blockified either, which is what
[980's row](980-an-inline-element-that-is-a-flex-item-has-no-rectangle.md)
says of its rectangle.

## Files

`src/layout/LayoutTree.cpp` (`generated_box`, `normalize_flex_children`),
`src/layout/LayoutBox.cpp` (`layout_flex`, `layout_grid`), `tests/suites/`

## Described in

CSS Display 3 §2.7 (blockification: the display type of a flex or grid item is
blockified); CSS Flexbox 1 §4; CSS Grid 1 §4;
`docs/phases/990-a-block-level-generated-box-is-in-the-elements-flow.md`, §4

## Note

Found on the widened page of 11 December: 96 of the 126 lines its grid host
still has wrong are these. Start from where the text of an inline box in a flex
or grid container is wrapped: the anonymous item gets the container's style,
and the box's own style is not read.
