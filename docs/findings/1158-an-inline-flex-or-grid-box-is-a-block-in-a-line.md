# Finding 1158 — an inline-flex or inline-grid box is a block in its line

The engine's `Display` enum has no `inline-flex` or `inline-grid`. Both keywords
were resolved to the block-level `flex` or `grid`, so the box in a line was built
as a block: the line's strut did not apply, and the block after it started 16px
down where Chromium 158 starts it 20px down (`line-height` of the block is 20px).
`inline-block` was already right.

Phase 1158 keeps the inline outside in a `ComputedStyle` flag, so the two boxes are
atomic inlines in their line like `inline-block`.

A flex or grid box with `overflow` other than `visible` keeps its baseline, as the
browser does; only an `inline-block` is aligned by its bottom edge.

Still open, in row 1151's file: a flex or grid box with `inline_outside` and
`width: auto` takes the full width of its block, where Chromium shrinks it to its
items. That is a row of its own.

Found in passing, not in this row: an `inline-block` with `overflow: hidden` and a
letter in a block with `line-height: 20px` puts what follows at 20.46px where the
browser has 21px. That is `main`'s and is left to its own row.
