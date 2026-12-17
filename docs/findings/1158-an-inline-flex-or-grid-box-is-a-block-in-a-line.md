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

A flex or grid box keeps its baseline whatever its `overflow`, and one with no line of
its own in flow takes the baseline of its own first line of text. An inline-level one
with `width: auto` shrinks to its content, as the browser does. An `inline-block`
with `overflow` other than `visible` is still aligned by its bottom edge.

Still open, in row 1151's file: two inline items of an `inline-flex` in a line leave
the line after at 22 where the browser has 20; and an `inline-block` with
`overflow: hidden` puts what follows at 20.46px where the browser has 21px. Both are
rows of their own.
