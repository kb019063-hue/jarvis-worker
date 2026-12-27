# Finding 1375 — The split anonymous box swallowed the share, and the atomic branch never received it

- **Phase:** [1375 — a percentage height survives the block-in-inline split](../phases/1375-a-percentage-height-survives-the-block-in-inline-split.md)
- **Task:** [An image takes no margin, and a percentage in its width is dropped](../tasks/898-an-image-takes-no-margin-and-no-percentage-width.md) (row 111)
- **Suite:** `tests/suites/1375-a-percentage-height-in-a-split-line.cpp`
- **Date:** 2026-12-23

## What a page saw

Row 111's width table held on main — a percentage width, `max-width`,
`min-width`, and the one-dimension intrinsic ratio of CSS 2.1 §10.4 were
all Chromium's answers when measured on 23 December (the row's note that
`width: 200px` on a 96x96 picture is `200x96` here is stale: it is
`200x200`, the ratio's transfer, since Phase 1279). The height side of
the same family was open:

```html
<div style="width:400px;height:300px">
  <img src="40x20.png" style="width:200px;height:50%">
  <div>plain</div>
</div>
```

```text
                                   Chromium 158   main before   Phase 1375
the picture's box                     200 x 150      200 x 100     200 x 150
the same with no width declared       300 x 150       40 x 20      300 x 150
an `inline-block` of `height:50%`
  alone in the 300px block            200 x 150      200 x 19      200 x 150
the same with the block sibling       200 x 150      200 x 19      200 x 150
```

The share of `height: 50%` is of the containing block's height (CSS 2.1
§10.5): 150 of the 300px block. Here it resolved against nothing and
became `auto` — the picture then fell back to its ratio's transfer of
the declared width (100), or to its intrinsic size (40 x 20) when no
width was declared either, and an `inline-block` to its text's 19.

## Why two different drops, both around the same page

**The split anonymous box.** A block-level sibling among inline children
makes the tree builder wrap each inline run in an anonymous block
(CSS 2.1 §9.2.2.1, `normalize_block_children`). That box's style is the
parent's inherited properties with `display: block` — it has no declared
height, and its height is its content's. The inline formatting context
took its children's percentage-height base from *that* box
(`item_containing_height` in `layout_inline_formatting_context`): no
declared height, so `-1`, so the share dropped. Chromium 158 does not
let the generated box swallow it — the children's share stays of the
height **it** was laid out against, which the outer block handed down as
its definite 300. The box is marked `split_from_inline` (one more bit in
LayoutBox's flags byte; `sizeof` unchanged) and the context falls back to
the containing height it received.

What must not follow from that: a real block whose height is
content's still makes the share indefinite. The same picture inside an
auto-height middle div is the ratio's `200 x 100` in both engines, and
an auto-height outer is too — the rule is the containing block's own
height, not the nearest declared ancestor's. Split anonymous boxes never
nest (normalization runs once, at the parent level, and an anonymous box
holds only inline content), so one fallback hop is the whole chain.

**The atomic branch.** An `inline-block` (or inline flex/grid) on a line
was laid out with `box->layout(available_width)` — width only, whatever
the context knew of heights. So `height: 50%` on an `inline-block` never
saw a containing height anywhere, split or not: an `inline-block` alone
in a 300px block was 19 tall where Chromium 158 has 150. The branch now
passes the height it is offered, the same as the replaced branch
(`layout_as_inline_item`) already did.

## Where the fix lives

- `src/layout/LayoutTree.cpp` — `normalize_block_children` marks the box
  it creates `split_from_inline`.
- `include/litebird/layout/LayoutBox.hpp` — the bit; `layout_block` and
  `layout_inline_formatting_context` take the containing height.
- `src/layout/LayoutBox.cpp` — `layout()` hands its `containing_height`
  to `layout_block`, which hands it to the context; the context's
  `item_containing_height` falls back to it for a split anonymous box;
  the atomic-inline branch passes it into `layout()`.

The suite pins eleven rows, every expected number Chromium's own answer
measured with `tools/watch/chrome.sh --files` on 23 December: the four
above, the ratio- and percentage-width rows that must not move, the
`max-height` clamp on the share (100), and both one-dimension
intrinsic-ratio rows (`200 x 100` for the 40x20, `200 x 200` for the
96x96 square).
