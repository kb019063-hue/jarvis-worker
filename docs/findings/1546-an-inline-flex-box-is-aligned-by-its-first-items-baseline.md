# Finding 1546 — an inline-flex box is aligned by its last item's line

`inline_block_baseline` in `src/layout/LayoutBox.cpp` gave an `inline-flex` box the
baseline of the **last** line in its flow (`last_line_in_flow`), which is the rule
for an `inline-block`. A row flex container's baseline is the first flex item's
(CSS Flexbox 1 §8.5). The box rectangle agrees in both, so the error is in the line
it sits on: the line is as high as the baseline is far from the box's top and bottom.

Chromium 158.0.8127.0 with a `16px/20px serif` body and `line-height: 20px` on the
block: `<span style="font-size:30px">a</span><span>b</span>` as the items of an
`inline-flex` puts the block after at 25px, and the engine at 20px. Reversed, the
browser has 20 and the engine 25.

Phase 1546 takes the baseline from the first item in order-modified order (`order`, then
document order), reversed for `row-reverse`, that has one: its first line, or an image's
bottom edge. An item that participates in baseline alignment (`align-self: baseline`)
and has a baseline gives it first. The three rules were found by the landing session's
trial (Virel, 28 December 2026): `order`, `row-reverse` and the `align-self: baseline`
sibling, each of which the first version answered wrong where `main` had them right.

What the finding does not settle: layout does not place items by `order`, and does not
baseline-align items for `align-self: baseline` or `align-items: baseline`, so those
items are not where the browser has them, though the baseline reported is the browser's.
A span that is a flex item has a 35px rectangle where the browser has 20px, and an empty
`inline-flex` is not yet placed as the browser has it. These are not part of phase 1546.
