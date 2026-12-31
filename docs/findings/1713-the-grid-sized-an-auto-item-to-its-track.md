# Finding 1713 — the grid sized an auto item to its track

A grid item whose `width` is `auto` under a non-stretch alignment (`justify-items` or
`justify-self` other than `stretch`) was laid out at the width of its track, and the
alignment then only moved it. There was no width to centre, so the item's left edge was
the track's.

Measured against Chromium 158.0.0 through `getBoundingClientRect()`: in a 300px grid with
`grid-template-columns: auto 50px`, an empty second item under `justify-items: center` is
at x = 275 with width 0 in the browser, where the engine put it at x = 250 with width 50.
The 50px track runs from 250 to 300, so the browser's box is the middle of the track with
no width, and the engine's is the whole track.

The cause is in the sizing, not in the placement: `layout_grid` gives the item the width
of its area, and the item's own width was that width because a block-level grid item
fills the space it is given. The alignment branch computes its offset from the width the
item already has, so with the item at the track's width every offset was zero. The fix
measures the item's content width first and lets the alignment place that (Phase 1713).

Not settled here: the block axis. An item under `align-items: center` is as tall as its
content for the same reason, and the engine stretches it to the row instead.
