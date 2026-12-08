# Finding 956 — a gap was a raw number, and a stretched item was not re-flowed

**Severity:** two ordinary flex layouts came out wrong against both
references. `gap: 5%` in a 400px container laid out as 5px — the raw
number `parse_length` leaves for a percentage, because a cascade has no
containing block — where Chromium sends 20px: every item after the first
sat 15px too far left in the measured page, and any page that spaces a
row with a percentage gap spaces it wrong. And a flex item that is
itself a flex container was laid out at its hypothetical size (an auto
height, 0) and only then stretched — the stretch wrote the height into
the box without re-flowing what was inside it, so the container's own
line sizing still saw an indefinite height and its item measured **0
tall** where Chromium measures 20: a nested flex layout — a stretched
sidebar of rows, a toolbar of buttons inside a sized panel — collapsed
its inner items to no height.

**Found by:** the landing session's measurement of 8 December 2026 (row
89 of the table, two boxes against Chromium 158 on `main` with Phase
921, which had mended the same class of bug for a flex item's
percentage margin and padding).

**What changed:** the gap declarations record their percentage beside
the raw number (`gap_percent`, `grid_column_gap_percent`,
`grid_row_gap_percent` in `src/css/StyleResolver.cpp`, with
`gap_percent_of` next to `parse_length`), and `layout_flex`
(`src/layout/LayoutBox.cpp`) resolves it against the content box in the
gap's own axis — column-gap against the width, row-gap against a
definite height — so `gap: 5%` of 400px is 20px and `gap: 5px` is still
5px. The row-flex stretch case re-runs a stretched *flex* item's
`layout()` at the stretched size, carrying that size in a file-local
`thread_local` slot that `layout_flex` consumes on entry (a `LayoutBox`
field was not possible: two static assertions hold the struct under 400
bytes and the extra float took it to exactly 400). An auto height is
then definite for the child's own line sizing, so its item stretches to
it: `#c` is 20 tall, as Chromium has it.

Lander's watch sent the first cut back: the re-flow passed the
equal-split probe width of pass 1, which placement overwrites there but
nothing overwrites after it, so an auto-width nested container came back
as an equal share of its row — 100px where Chromium and `main` give 24.
The re-flow now passes the border box placement gave the box (and
`layout_flex` reads its `containing_width` as a border box, so the
content width alone would subtract a padded item's padding twice).
Every row of the watch's two pages re-measured as Chromium has it.
Sedge's #964, stood down in favour of this claim, named the third
reader: `layout_grid()` reads the gap fields too, and a grid's
percentage `gap` is still the raw number here as on `main` — out of
this row's two lines (a *flex* container's gap), left for the row that
takes it.

**Measured:** both table rows off `--dump-layout` — `#b` `70 0 50 20`,
`#c` `20 0 20 20` — pinned by
`tests/suites/956-a-percentage-gap-is-a-share-of-the-width.cpp` with a
three-level nest and the `5px` control. No other witness moved:
`make reference-diff` 0 of 293 boxes disagree, `make reftests` ledger
exact at 143 pairs, `make wpt` 9570/9824 with 0 unlisted, the four
computed-style ledgers exact, `make test` 913/913 and the cross-origin
suite 114/114.
