# Finding 1269 — The inline-block kept the line's place

- **Phase:** [1269 — a relatively positioned inline-block is moved by its own insets](../phases/1269-a-relative-inline-block-takes-its-own-insets.md)
- **Task:** [A `position: relative` floated box or inline box is not moved by `left` and `top`](../tasks/1156-a-relative-floated-or-inline-box-is-not-moved-by-left-and-top.md) (row 148, the residue Phase 1175 left)
- **Suite:** `tests/suites/1269-a-relative-inline-block-takes-its-own-insets.cpp`
- **Date:** 2026-12-20

## What a page saw

CSS 2.1 §9.4.3 has one rule for every relatively positioned box: the flow puts
it where it puts it, and `left`/`right` and `top`/`bottom` move what is painted
of it from there. Phase 1175 gave that rule to a floated box and to an inline
box's fragments. An `inline-block` had neither: its place is taken from its
fragment in the atomic-inline pass, after the pass that moves fragments, and
that later pass never read the insets.

```html
<div style="font:16px/20px monospace;width:400px">
  <span id=b style="display:inline-block;width:20px;height:10px;position:relative;left:50px"></span>x
</div>
```

```text
                      Chromium 158   main aaa30ff   Phase 1269
the box's left                50            0              50
the word's left                0            0               0
the line's height             20           20              20
```

`left: 10%` of the 400px block is `40` in Chromium and was `0` here; `right:
30px` is `-30`; a relative span of `left: 20px` around a box of `left: 30px`
puts the box at `50` in the browser and at `20` here, the outer offset only.

## Why it was invisible to the pass that fixed the rest

Phase 1175's comment said why: an inline box "has no place of its own apart
from its fragments", so moving its fragments was the whole of the work. An
atomic inline is the opposite case — it *has* a place of its own, and it is
given that place afterwards, from a fragment's rectangle, by
`layout_inline_formatting_context`'s last loop. Two passes, each believing the
other owned the offset.

The fix is inside that second pass, and the offsets are recorded
(`relative_offset_x`, `relative_offset_y`) as the float path records them,
because the numbers the surrounding boxes read must stay the flow's: an
`inline-block`'s baseline is its last in-flow line's, and the flow did not
move, only the picture did.

## The row's second residue was already gone

The row also named an inline box's vertical padding and border not reaching its
rectangle: a span with `padding: 3px; border: 2px solid` in a 20px line read
`38.90 by 20`. Re-measured on `aaa30ff`, both engines answer `29.27 by 29` at
`y=15`, so it was mended by the fragment geometry the phases after 1175
landed. Only the inline-block was left, and the row is struck through.

## What the next reader should not expect

The inline-block's top is `5.54` here where Chromium has `5.00` for the same
box on the same line, in every case, moved or not. That is not this rule: the
strut takes the face's own descent (`4.46` of a 20px line where the browser's is
`5`), which is row 120's question, and a relative inset cannot be measured to a
whole pixel until that row lands. The suite therefore asserts the *difference*
an inset makes and never a coordinate.
