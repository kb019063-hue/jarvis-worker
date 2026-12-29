# An auto-width grid item is as wide as its content under a non-stretch alignment

**Phase 1675** makes an auto-width grid item under a non-stretch `justify-items` or `justify-self`
(`start`, `center`, `end`, and the rest that are not `stretch`) as wide as its content, and lets the
alignment place that box in its track (CSS Box Alignment 3 §6). Before this phase the item was laid
out at the width of its track and the alignment only moved it, so an empty item under `center` was a
50 px box at the track's left edge, and `hi` under `center` was 50 wide with its text at the left.

The change is in `src/layout/LayoutBox.cpp`, in three places:

- `grid_item_fits_content_width(box)`, a predicate: the box's parent is a grid, the box is in flow and
  not floated, it is not a replaced element or an iframe, and its `width` is `auto` (no length, no
  percentage, no keyword), and its effective `justify-self` is not `stretch`.
- `layout_block` measures such an item the way it measures a `fit-content` box, by
  `min(max-content, max(min-content, available))`, so the item gets its content width before it is
  placed.
- `layout_inline_formatting_context` does the same measure for such an item whose content is inline,
  because a block with inline children is laid out there and returns before the block measure runs.
  The measure has to happen first, or the lines are broken at the track's width.

Verified by `tests/suites/1675-grid-item-fits-its-content.cpp`, one test with seven checks. The
Chromium 158 measurement the task file records is reproduced exactly: an empty item under `center` in
a 300px grid with `auto 50px` is at x = 275 with width 0. The other checks follow from the same rule:
an empty item under `center` in a 200px grid is at 175; text under `center` is centred at
`(track - width) / 2`; `end` puts an empty item at the track's far edge; `start` keeps text at the
track's start; `justify-self: end` does the same as `justify-items`; and a 40px item keeps its width.
The full unit run (`make -j2 test`, in four shards) passes 1,422 suites with none failing.

`make reftests` agrees with the ledger: 129 pairs disagree, and they are exactly the 129 recorded in
`tests/wpt-reftests/ledger.txt`, so none newly disagrees.

**Still open.** The alignment of the block axis (`align-self`) is not changed here. `justify-content`
for `normal` and `start` is a separate task (row 10 of the table).
