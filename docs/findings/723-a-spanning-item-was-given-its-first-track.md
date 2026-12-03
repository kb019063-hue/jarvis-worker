# Finding 723 — a grid item that spans tracks took the first one, and the next item went over it

**Severity:** correctness, in a common pattern. A grid whose items span columns
(a wide header card, a full-width item in a gallery) laid out the spanning item
at one track's width, and the items after it were placed on top of it. On the
reference page `grid-tracks`, the spanning item was 100px where Chromium makes it
202.656px, and the next item was 108px where Chromium puts it at 210.656px.

**Found by:** the reference-engine diff of Phase 704, on the second page of the
corpus that disagreed (`grid-tracks`, 2 boxes), and the same cause in
`grid-auto-flow` (`#e`).

## Why it survived

- **The value was valid.** `grid-column: 1 / span 2` passed the grammar and the
  DOM accepted it for `style.gridColumn`, so nothing reported an error. The
  declaration went nowhere: the cascade had no branch for it, and only `grid-area`
  set the fields it writes.
- **`grid-area` worked.** The `grid-area` shorthand used the same fields and the
  same span arithmetic, so a test that used `grid-area` passed. The bug was in
  which property wrote the values, not in the layout.
- **Explicit placement looked fine alone.** A grid with one spanning item and
  nothing after it draws the span at the wrong width, but a test that checks only
  the item's position (x = 0) passes. The second item is what shows the overlap.
- **Auto placement never saw the explicit items.** An item placed after the span
  restarted from column 1 of row 1, so it was drawn over the span. A grid where
  every item is auto-placed has no such overlap, so no test had both.

## Lesson

A longhand that the grammar and the DOM accept is not thereby applied. The check
is that the value changes a box. And a span is only proven by the item after it:
a single spanning item cannot show that the tracks it crosses are taken.
