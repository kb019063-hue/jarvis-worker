# Finding 1696 — a flex container painted its items in document order

Phase 1667 placed a flex container's items in `order`, and their boxes were then where the
browser has them. The paint walks read `box->children`, which is document order, so an
overlapping item with a larger `order` was painted under its neighbour. `--dump-paint` showed
the blue box last in both rows of the probe, where Chromium 158 has the red one on top.

The defect is in the paint walk, not in the placement: the placement sort in `layout_flex`
orders only the in-flow vector. A walk over `children` never saw that order. The fix is one
helper used by the four walks that paint in-flow children (Phase 1696).

Not settled here: hit testing. `document.elementFromPoint` returns `null` in this engine, so
a page cannot see which of two overlapping items is on top, whatever the paint does. That is
its own row.
