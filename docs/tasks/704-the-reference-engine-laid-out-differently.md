# The reference-engine diff found four layout defects, and they are open

Found on the first run of `make reference-diff` (Phase 704, finding 704): the
pages are in `tests/reference/corpus/`, the numbers in
`tests/reference/ledger.json`, and every one of them is reproducible in one
command — `./build/litebird tests/reference/corpus/<page>.html --dump-layout`
beside the reference JSON the harness writes to `build/reference/boxes.json`.

Each row below is one pull request's work, not four in one. Fixing one falls out
of the ledger by itself: a page recorded with disagreements that now has none
prints `FIXED` and fails the build until its entry comes out, and
`make reference-diff-write` rewrites the file from the run.

## 1. ~~`flex-grow` is a weight, and `flex-basis` is a size~~ — **done in Phase 710**

**Done in [Phase 710](../phases/710-flex-grow-is-a-weight-and-flex-basis-is-a-size.md), [finding 710](../findings/710-flex-grow-was-shared-equally.md):** the row path now sizes every item by `flex-basis`, then `width`, then the content size (§9.2.3), clamped by `min`/`max-width`; collects lines by that hypothetical size; subtracts `column-gap × (count − 1)` before any share; shares positive free space by the grow factors, with `flex-grow: 0` taking no part; and resolves negative free space by the shrink factors weighted by the base size, floored at min-width, the floored item's excess falling to the rest. `flex-grow-weighted` and `flex-grow-shrink` agree with Chromium box for box and the ledger was rewritten from the run: 23 boxes disagreeing → 15, 23 agreeing pages → 25, and no page that agreed before disagrees now. The suite is `tests/suites/710-flex-grow-is-a-weight-and-flex-basis-is-a-size.cpp` (eight blocks: the four grow rows, the weighted shrink, the min-width floor, the hypothetical-size clamp, the wrapping line). What §9.7 would also want — the post-growth `max-width` clamp with redistribution, percentage bases against the container, a re-measured item — is recorded in the phase doc and asked by no page yet.

What the defect was, as found:

`src/layout/LayoutBox.cpp` — the flex sizing and `distribute_justify`. A line
divides `remaining` by the item count and gives every item an equal share:
`flex-grow: 2` beside `flex-grow: 1` is 400 and 400 where it is 533.333 and
266.667, and `flex: 0 0 120px` is grown to 400 as well. CSS Flexbox §9.7
(§9.2 for the basis) is the text; the reference's numbers are the table in
finding 704. Two things to land at once, because a weighted share that is not
first reduced by the inter-item gaps still overflows the line:

- resolve each item's hypothetical main size from `flex-basis` (and
  `width`/`content` behind it), clamp it by `min`/`max`, then distribute the
  free space by the grow factors, and shrink by the shrink factors weighted by
  base size;
- subtract `column-gap × (count − 1)` — and the row gap for a column container —
  before there is any free space to distribute.

Reproduces: `flex-grow-weighted`, `flex-grow-shrink` (4 boxes each).
`flex-justify`, `flex-wrap`, `flex-column` and `flex-align-content` agree today
and must keep agreeing; `make wpt` runs `css-flexbox`, and
`make render-conformance` has the flex pages from Phase 122.

**Phase 761** ([phase](../phases/761-flex-growth-freezes-at-maximum.md), [finding](../findings/761-flex-growth-passed-the-maximum.md)) handles the post-growth `max-width` clamp and redistribution for row flex lines, and respects grow-factor sums below one. The new 22-box reference page agrees with Chromium. Column sizing, shrink-side maximum violations, percentage bases and descendant re-layout remain open.

## 2. `grid-auto-rows` never reaches the implicit rows

**Done in Phase 712** ([`docs/phases/712-grid-auto-rows-reach-the-implicit-rows.md`](docs/phases/712-grid-auto-rows-reach-the-implicit-rows.md), finding 712): the implicit rows take `grid-auto-rows`, cycled over them, and `grid-auto-flow` now disagrees on one box (`#e`, section 3). What is still open is listed in that phase.

`src/layout/LayoutBox.cpp`, where tracks are built and then distributed
(`grid_auto_fit_*` is the existing path for `auto-fit` columns and is applied
correctly, so the shape to copy is there). `grid-auto-rows: 24px` with two
implicit rows leaves the container 6px tall — the gap alone — and its items 0
high. Explicit tracks are already right, which is why no test noticed.
`grid-auto-flow` (6 boxes) reproduces it, and `make wpt` runs `css-grid`.

## 3. A grid item that spans tracks is given the first track alone — fixed in Phase 723; Phases 739 and 758 take its open items

**Done in Phase 723** ([`docs/phases/723-grid-span-takes-its-tracks.md`](docs/phases/723-grid-span-takes-its-tracks.md), finding 723): `grid-column` and `grid-row` (and their longhands) are applied, a `span N` on the end side counts its tracks, and auto placement skips the cells that items placed before it hold. `grid-tracks` and `grid-auto-flow` now record 0 disagreements. What is still open is listed in that phase. [Phase 739](docs/phases/739-a-span-with-no-start-takes-the-first-free-tracks.md) (finding 739) takes two of what Phase 723 left open: a `span N` with no start line takes the first free run of tracks, and a span on the end side is kept as its own count, so the order of the longhands does not matter. [Phase 758](docs/phases/758-an-explicit-grid-row-is-part-of-the-height.md) (finding 758) takes the third: an explicit row that no item reaches is part of the grid's height, and an empty grid with explicit rows is that tall too. [Phase 783](../phases/783-implicit-grid-columns.md) takes implicit columns and the `grid-auto-columns` longhand; the new reference page agrees on all 40 boxes. **Still open:** named grid lines (Phase 739), and the sizing and placement limitations listed in Phase 783.

`grid-column: 1 / span 2` across `100px 1fr 2fr` with `gap: 8px` was 100px wide
in the engine and 202.656 in the reference: the span neither summed the tracks it
crossed nor added the gap between them, and the item placed after it landed in
the column the spanning item should have taken.

## 4. The UA sheet gives a table no `border-spacing` — fixed in Phase 709

`ComputedStyle` defaulted `border_spacing_x`/`_y` to 0 and the layout UA sheet
had no override, so a separate-border table that declared nothing put its
cells at `x=0` where HTML's CSS rendering section puts them at `x=2`. Phase 709
added the `border-spacing: 2px` UA default and aligned row and row-group boxes
to the grid inside the table's outer gaps. `table-ua-spacing` now records 0
disagreements across all 7 boxes; `table-cells`, which declares
`border-spacing: 0`, still agrees. See [Phase 709](../phases/709-ua-table-border-spacing.md)
and [finding 709](../findings/709-ua-table-border-spacing-default.md).

## Not defects, and recorded so nobody re-litigates them

- **Chromium's `td { padding: 1px }` is a legacy hint with no standard behind
  it.** The engine does not carry it and should not. `tests/reference/corpus/`
  pins `padding: 0` on cells so the table pages compare grids and not hints.
- **The reference rounds layout to 1/64 px.** `1fr 2fr` across 392px is
  94.656 there and 94.667 here. That is the whole of the 0.75px tolerance, and
  a page that needs more says so in `tests/reference/pages.json`.
- **The corpus is 28 pages, not the web.** `ROADMAP.md` row 38's other halves are
  still open: no WPT reftests are vendored (`find tests/wpt -name '*-ref*'` is
  still 0) and glyph *shape* is still not compared. Growing this corpus is one
  page at a time, in `tests/reference/README.md`'s form.
