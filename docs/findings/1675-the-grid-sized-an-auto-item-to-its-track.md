# The grid sized an auto-width item to its track, and the alignment only moved it

**Finding 1675.** An auto-width item of a grid, under `justify-items` or `justify-self` other than
`stretch`, was laid out at the width of its track. The alignment then placed it, but a box as wide as
its track has no room to be centred or pushed to the end. In Chromium 158 the box is its content's
width, so an empty item is zero wide and sits where its alignment puts a point.

The cause is that the grid lays each item out with the track's width as its containing width, and the
block path measures a `fit-content` box only for an `inline-block` or for an item that the grid
stretches. A block with inline content takes a separate route, and that route also ignored the item's
alignment. Both routes had to change, or text would still be laid out at the track's width.

The fix and its checks are in the phase write-up (`docs/phases/1675-an-auto-grid-item-is-as-wide-as-its-content.md`).
The Chromium measurement that the task was opened on is reproduced: an empty item under `center` in a
300px grid with `auto 50px` is at x = 275 with width 0.

**Still open:** the block axis (`align-self`) and `justify-content` for `normal` and `start`
(row 10 of the table), which is another piece of work.
