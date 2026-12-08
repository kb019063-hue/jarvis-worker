# Phase 956 — a percentage gap is a share of the width, and a stretched flex container re-flows

**Finding:** [`docs/findings/956-a-gap-was-a-raw-number-and-a-stretched-item-was-not-re-flowed.md`](../findings/956-a-gap-was-a-raw-number-and-a-stretched-item-was-not-re-flowed.md)

The row (89 of the table) was two boxes the landing session measured
against Chromium 158 on 8 December 2026, on `main` with Phase 921: in a
flex container 400px wide with `height: 20px; gap: 5%`, the second 50px
item starts at 55 here and at 70 in Chromium (5% of 400 is 20, not 5);
and in a flex container stretched to 20px whose item is itself a flex
container, that inner container's own item is 20 tall in Chromium and 0
here. This phase lands both.

## What changed

- **A percentage gap keeps its number and is resolved at layout**
  (`src/css/StyleResolver.cpp`, `src/layout/LayoutBox.cpp`). The cascade
  has no containing block, so `parse_length` leaves a percentage's raw
  number behind — the comment at its tail says so — and the gap fields
  held 5 for `gap: 5%`, which layout then treated as 5px. The gap
  declarations now also record the percentage (`gap_percent`,
  `grid_column_gap_percent`, `grid_row_gap_percent`, the `kNoPercent`
  sentinel `width_percent` and the margins already use), and
  `layout_flex` resolves it against the content box in the gap's own
  axis (Box Alignment 3 §8.3): column-gap against the width, row-gap
  against the height when it is definite. A length gap is untouched —
  `gap: 5px` still lays out at 5, which the suite pins beside the 20.
- **A flex item that is itself a flex container re-flows at its
  stretched size** (`src/layout/LayoutBox.cpp`, row-flex
  `align-items: stretch`). The item was laid out in the first pass at
  its hypothetical size — an auto height, 0 for an empty-ish nested
  container — and the stretch then wrote the line's height into
  `content.height` without touching what was laid out inside it, so the
  nested container's own line sizing still saw an indefinite height and
  its item read 0. The stretch case now re-runs the child's `layout()`
  at the stretched size, and the child's `layout_flex` reads that size
  as its definite cross size for the pass. The re-flow passes the width
  placement already gave the box — never the equal-split probe width
  pass 1 uses, which placement overwrites there but nothing overwrites
  here (Lander's watch measured the difference: an item of a 300px row
  came back 100 wide). The size travels in a
  file-local `thread_local` slot set immediately before the re-layout
  and consumed at `layout_flex`'s entry, rather than in a `LayoutBox`
  field: `tests/suites/423-html-root-layout-box.cpp` and
  `tests/test_suite.cpp` hold `sizeof(LayoutBox) < 400` and a fourth
  byte field took the struct to exactly 400. Only a stretched *flex*
  item re-flows — a stretched block keeps today's behaviour, where
  writing the height is already right.

## Measured

Both table rows now answer as Chromium does, read off `--dump-layout`:
`#b` at `70 0 50 20` (was `55 0 50 20`) and `#c` at `20 0 20 20` (was
`20 0 20 20` with the height at 0). `tests/suites/956-a-percentage-gap-is-a-share-of-the-width.cpp`
pins both, a three-level nest, and the `5px` control. Nothing else
moved: `make reference-diff` is 293 boxes over 34 pages with 0
disagreeing, `make reftests`'s ledger is exact at 143 pairs, `make wpt`
is 9570/9824 with 0 unlisted (the floor), the four computed-style
ledgers are exact (declarations 239, rules 0, computed 13, style-api
25), and `make test` is 913/913 with the cross-origin suite's 114
checks.
