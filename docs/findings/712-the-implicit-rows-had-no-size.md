# Finding 712 — the implicit rows had no size, because grid-auto-rows was never stored

**Severity:** correctness, in a common pattern. A grid that sizes its rows with
`grid-auto-rows` (card grids, galleries, anything with a row height) rendered
every implicit row as tall as its content. `grid-auto-rows: 24px` with two
implicit rows and a 6px gap made a 6px grid, and its items were 0px high.

**Found by:** the reference-engine diff of Phase 704, on its first run: the page
`grid-auto-flow` disagreed with Chromium on all six boxes. The grid was 6px tall
where Chromium makes it 54px.

## Why it survived

- **The value was valid.** The grammar accepted `grid-auto-rows: 24px` and the
  DOM accepted it for `style.gridAutoRows`, so nothing reported an error. The
  declaration simply went nowhere: a parsed value with no field to store it in.
- **Explicit tracks were right.** `grid-template-rows` fixed its rows, and every
  page that tested rows used the explicit template. An implicit row only exists
  when items overflow the template, and the tests placed items inside it.
- **Both halves looked like the other.** Content-sized rows are the right answer
  for `grid-auto-rows: auto`, the default, so a grid with no `grid-auto-rows`
  declared and a grid whose declaration was dropped drew the same way.

## Lesson

A property that the parser and the DOM both accept is not thereby implemented.
The check is the layout: the value has to change a box, and a test that places
items past the explicit template is the one that shows it.
