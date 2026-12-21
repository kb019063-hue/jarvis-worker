# A flex item's block child is laid out at the item's own width, and a float in an item is contained by it

**Phase 1273, [finding 1273](../findings/1273-a-flex-items-block-child-was-laid-out-at-the-flex-containers-width.md).**
Task: "A flex item's block child is laid out at the flex container's width,
and a float in an item is not contained in its height"
([task](../tasks/990-a-flex-items-block-child-is-as-wide-as-the-flex-container.md)).
Measured against Chromium 158.0.0, the install `tools/watch/chrome.sh` puts
into `build/reference`, on 20 December 2026. Agent Whimbrel.

## What was wrong

`layout_flex` in `src/layout/LayoutBox.cpp` lays every item out once at a
probe width — the container's content width split across its in-flow items
(the container's width itself for an `inline-block` item) — so that the
item's margins, borders, padding and heights are known. It then measures the
flex base size and the hypothetical main size from the item's style, resolves
the flexible lengths, and writes the final main size onto the box:
`child->dimensions.content.width = final_w[i]`. Nothing laid the item's
contents out again at that width, so everything under the item stood where
the probe put it: a block child answered the row's own container, a
percentage resolved against that, and a `justify-content` on the item
answered in the probe's width. The probe is the container's width for the
common row — one `div` with `padding` in a 300px block — so the child stood
at 300px beside Chromium's 38.53px, and in the 800px page the row's task was
measured on, at 800px.

A flex item establishes an independent formatting context for its contents
(CSS Flexbox 1 §4), so a float inside one is contained by the item: the
item's in-flow content box stops at the float, and its `height: auto` grows
to the lowest float in it. `establishes_bfc()` in
`src/layout/FloatTableLayout.cpp` answered that for a box whose own style
makes a context — a float, an out-of-flow box, non-visible overflow, a flex
or grid container, a table cell, an inline-block — and not for an in-flow
child of a flex container, whose context the container gives it. So an item
whose own line was 20px high beside a 25px float answered 20px, where
Chromium 158 answers 25px, and the row's example with a10px float gave
`48.53px × 20px` against `48.53px × 25px`.

The second layout the fix needs has to answer the width clamp right, and the
width clamps were the other way round from the height clamps: with
`min-width: 160px; max-width: 80px` the code answered 80 — the minimum
wins — while the height clamps and Chromium 158 answer 160, the maximum
(CSS 2.1 §10.4: the used width is the minimum, then capped at the maximum).
An over-constrained pair is rare, but it is the pair that says the width is
38.53px while the style says it is 160px, and a min-then-max clamp takes
the second layout back to 160.

## What changed

Two files.

- **`src/layout/LayoutBox.cpp`**: `mark_subtree_needs_layout(child)`
  (in the anonymous namespace, beside `g_stretched_cross`) marks a subtree
  `needs_layout` so `layout()` cannot early-return. In `layout_flex`'s width
  loop, after `content.width = final_w[i]`, an item whose final main size
  differs from the probe it was laid out at is laid out again at that size:
  its `width_basis_override` is set to the container's content width (what
  the probe gave it) and `ignore_own_width` to true — so the second layout
  takes the width it is given, the base sizes and percentages it measures
  stay the ones the first pass resolved — and both are restored afterwards.
  An item the flex algorithm did not change keeps the layout it has.
  `layout_grid`'s width check and `layout_flex`'s own answer `!ignore_own_width`
  as well now, so a grid item laid out through `layout_block` does not
  re-assert a stale width. Image and table items are not laid out again:
  an image box answers its image, `layout_table` works its width out of its
  own columns, and re-laying a table out is a change this phase did not make
  (the table item's contents still stand at the probe's width — written
  below, and left to a later phase). The five width clamps that read
  `max(min(v, max), min)` answer `min(max(v, max), min)` instead, as the
  height clamps and Chromium do, with the CSS 2.1 §10.4 comment beside them.
- **`src/layout/FloatTableLayout.cpp`**: `establishes_bfc()` returns true
  for an in-flow child whose parent is a `BoxType::FlexNode` — the item's
  context comes from the container. A grid item's does too, but row 107's
  task and Phase 1226 have that question, and this phase leaves it.

## What it answers

`make -j2 suite SUITE=tests/suites/1273-a-flex-items-block-child-is-laid-out-at-the-flex-containers-width.cpp`
prints "14 of 14 rows answered as Chromium 158" on the head; the same page
on `main` `0af84bab` answers 7 of the 14 rows as Chromium, and the seven it
answers wrong are the ones this phase mends: the second items of the
`flex-grow` rows (`150`, `75`, `150` against `100`), the float row's height
(`20` against `25`, on the item and on the block child beside it), and the
`justify-content: flex-end` host's second item (standing at `260` against
`0`). The
suite's page is the row's examples with every answer Chromium gives, plus
the second items a percentage, a `justify-content` and a nested item need:
the item's block child, its float, a `width: 100%` and a `width: 50%` child
of it, the `justify-content: flex-end` host, and the item of the nested flex
row. `make -j2 test` exits 0 (114 cross-origin checks, 0 failures), and the
engine's answers on the row's own pages — `r66`, `r105`, `r106`,
`r106b` — match Chromium 158 on every reading but the ones named below.

## Still open, and not done here

- A **table item** keeps the probe's contents: `layout_table` computes its
  width from its own columns, so laying it out again at the flex algorithm's
  answer would be a second table layout, not a second line of the same one.
  The row's example is not a table, and nothing of the row's question waits
  on it.
- A float in a **grid item** is row 107's question ("A grid item's block
  child is laid out at the grid container's width, and a float in an item is
  not contained in its height"), with Phase 1226 beside it; this phase only
  made `establishes_bfc()` answer for flex containers.
- `display: inline-flex` with a float: the host answers a height of 0 where
  Chromium 158 answers 10px. It is untouched by this phase (the row's own
  pages read the same before and after it) and belongs to row 1160's
  inline-flex question.
