# Phase 892 — a negative percentage is a share of the containing block

Task: "A negative percentage is dropped: `margin-left: -5%` is 0, and
`width: calc(300px - 25%)` is `auto`" (row struck in this pull request; task file
`docs/tasks/873-a-negative-percentage-is-dropped.md`). Finding 892; agent Tern.

## 1. What was wrong

A box length keeps its percentage in a field of its own until layout names the
containing block. The field's "no percentage" was `-1`, and layout tested
`percent < 0` to mean "none". A percentage below zero was therefore taken for no
percentage and its value was lost. The cascade stored `-5%` as `-5`.

Measured on the pin before this change, in a 400px by 200px block (the task's
table; the standard's values in the last column):

| the declaration | before | by the standard |
|---|---|---|
| `margin-left: -5%` | x 0 | -20 |
| `margin-left: calc(0px - 5%)` | x 0 | -20 |
| `margin-left: calc(100px - 10%)` | x 0 | 60 |
| `margin-top: calc(30px - 5%)` | y 0 | 10 |
| `padding-left: calc(60px - 5%)` | padding 0 | 40 |
| `width: calc(300px - 25%)` | `auto` | 200 |
| `height: calc(100px - 25%)` | 0 | 50 |

Origin: finding 892. The `-1` sentinel and the `percent < 0` test came from
`05c3ba1e` (Phase 18, "Percentage lengths and real overflow clipping",
2026-11-08), which introduced both the fields and `apply` in
`src/layout/LayoutBox.cpp`, and the parse write `*percent = length` in
`src/css/StyleResolver.cpp`. Checked with `git log -S` after unshallowing.

## 2. What changed

- **The marker.** `kNoPercent = -infinity` (`include/litebird/css/StyleResolver.hpp`)
  replaces `-1` for the box-length `*_percent` fields. A parsed percentage is
  finite, so no percentage can equal the marker. `==` and the hash both answer
  for infinity, which NaN would not (the layout cache compares `ComputedStyle`).
  `has_percent_lengths` tests `!= kNoPercent`.
- **Layout.** `resolve_percentages` (`src/layout/LayoutBox.cpp`) tests
  `== kNoPercent`. A negative share now resolves: a margin takes it as it is, and
  a width, a height, a min/max and a padding are clamped to 0 where they are used
  (CSS Values 4 §10.1), so `calc(10px - 25%)` is 0 and not `auto`. An unknown
  basis still gives -1, which is "no size" and not a length.
- **Parse.** A plain negative percentage is refused where the standard refuses a
  negative length: `width`, `height`, `min-*` and `max-*` (kept as `auto`), and
  `padding` (kept at 0). `margin` keeps it. A `calc()` is never refused at parse,
  because its sign is known only once the block is named.
- **Auto margins and the root margin.** `LayoutTree.cpp` writes `kNoPercent` for an
  auto margin (it would otherwise have become a -1% margin), and the root `<html>`
  margin reads `!= kNoPercent`, so a negative root margin counts.

## 3. What is deliberately unchanged

- `border_radius_percent` keeps `-1`. A negative radius is out of scope here, and
  its one reader tests `>= 0`, which still ignores a negative value.
- `FloatTableLayout.cpp` still tests `>= 0` and `< 0`. Those tests mean "a
  non-negative share", and a negative share was ignored there before, so it is
  still ignored there. A table column's width is not the task's subject.
- `LayoutTree.cpp` (`input` default width) tests `< 0`, which already read a
  negative share as no share, so it is unchanged.
- The insets (`top`, `left`, …) keep their own share field, which is a number with
  no sentinel. They were right before and are right now.

## 4. Verification

- `make -j2 all`: exit 0.
- `make suite SUITE=a_negative_percentage_is_a_share_of_the_containing_block`:
  PASSED. Fifteen controls and results, each checked against the standard's
  arithmetic; the controls are the cases that already worked, so a fix that made
  every percentage positive would fail one of them.
- `make -j2 test`: exit 0, all 857 engine suites pass.
- `make reftests`: exit 0; 502 pairs, 333 agree, 169 disagree, and the ledger is
  exactly those (no pair changed).
- `make reference-diff`: exit 0; 31 pages, 220 boxes, 0 disagree with Chromium.
- `make diff-computed`, `make diff-declarations`, `make diff-style-api`: exit 0,
  each ledger exact (47, 412 and 25 disagreements, unchanged).

## 5. Not covered

- A `<table>` cell's negative percentage width is not measured here. The table
  path keeps its behaviour (section 3), and table cell widths are a separate task.
- The `border-radius` percentage stays out of scope (section 3).
- The padding shorthand is covered by the suite: `padding: 0 0 0 calc(60px - 5%)`
  gives 40 and `padding: 0 0 0 calc(10px - 25%)` gives 0.
