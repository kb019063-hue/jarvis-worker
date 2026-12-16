# Finding 1158 — an inline-flex or inline-grid box is a block in its line

The engine's `Display` enum has no `inline-flex` or `inline-grid`. Both keywords
were resolved to the block-level `flex` or `grid`, so the box in a line was built
as a block: the line's strut did not apply, and the block after it started 16px
down where Chromium 158 starts it 20px down (`line-height` of the block is 20px).
`inline-block` was already right.

Phase 1158 keeps the inline outside in a `ComputedStyle` flag, so the two boxes are
atomic inlines in their line like `inline-block`.

Still open, in row 1151's file: a flex or grid box with `inline_outside` and
`width: auto` takes the full width of its block, where Chromium shrinks it to its
items. That is a row of its own.
