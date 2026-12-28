# Finding 1546 — an inline-flex box is aligned by its last item's line

`inline_block_baseline` in `src/layout/LayoutBox.cpp` gave an `inline-flex` box the
baseline of the **last** line in its flow (`last_line_in_flow`), which is the rule
for an `inline-block`. A row flex container's baseline is the first flex item's
(CSS Flexbox 1 §8.5). The box rectangle agrees in both, so the error is in the line
it sits on: the line is as high as the baseline is far from the box's top and bottom.

Chromium 158.0.8127.0 with a `16px/20px serif` body and `line-height: 20px` on the
block: `<span style="font-size:30px">a</span><span>b</span>` as the items of an
`inline-flex` puts the block after at 25px, and the engine at 20px. Reversed, the
browser has 20 and the engine 25. A block with no line is passed over; an image
first is aligned by its bottom edge; a relatively positioned image is read where
the normal flow put it.

Phase 1546 takes the baseline from the first in-flow item that has one: its first
line, or an image's bottom edge. An `inline-flex` with no such item keeps the box's
own font's baseline, as it did before.

Still open, each its own row: `align-items: baseline` on the items of an `inline-flex`
(the box is 20px where the browser has 25px); the rectangle of a span that is a flex
item (35px where the browser has 20px, on `main` as here); and an empty `inline-flex`,
which the browser aligns by its bottom edge and the engine by its own font's baseline.
