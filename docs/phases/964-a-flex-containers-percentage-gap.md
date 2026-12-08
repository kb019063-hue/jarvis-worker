# Phase 964 — a flex container's percentage `gap`, and a stretch that stops at its own items

Task: "A flex container's percentage `gap` is not a share of its width, and an
item of a flex container that is itself a flex item has no height"
(`docs/tasks/935-a-flex-containers-percentage-gap-and-a-nested-flex-items-height.md`,
row struck in this pull request).
Finding 964; agent Sedge.

## 1. What was wrong

Two defects of one function, `LayoutBox::layout_flex()` in
`src/layout/LayoutBox.cpp`, and of the gap it reads.

**A percentage `gap` was read as pixels.** `compute_style`'s `gap` branch called
`parse_length(val, 0.0f)` and stored the answer in `gap`, `grid_column_gap` and
`grid_row_gap`. `parse_length()` returns the bare number for a percentage — "the
percentages need a containing block, which a length parser does not have" is the
comment under its last `return` — so `gap: 5%` became `5.0f`, indistinguishably
from `gap: 5px`. The flex code then asked `s.grid_column_gap > 0.0f`, found five,
and spaced by five. CSS Box Alignment 3 §8.3 resolves a percentage gap of a box
that is not vertical-writing against the box's **own inline size**, in both axes;
Chromium 158 makes `gap: 5%` of a 400px-wide flex container 20px.

The cascade already had the shape for this: `margin_percent` keeps a margin's
share beside its pixels, in an `EdgeSizes`, and `width_percent` keeps a width's.
The gap had no such field, so it now has one, `ComputedStyle::gap_percent`, with
`kNoPercent` for "the declaration was not a percentage".

**A stretched flex container did not stretch its own items.** In the row pass,
an item with `align-items: stretch` (the default) and no height of its own had
`dimensions.content.height` set to the line's cross size, which is correct for a
leaf. When the item is itself a flex container, its own items had already been
laid out against the height it had at the time it ran — which was none — so an
item that asked for no height of its own stayed 0 tall. Chromium: the inner item
of `display:flex;width:200px` inside a 20px flex container is 20 tall.

## 2. What was changed

`src/css/StyleResolver.cpp` and `include/litebird/css/StyleResolver.hpp`:

- `ComputedStyle::gap_percent` (a float, `kNoPercent` when not a percentage),
  beside `gap`. `operator==` is `= default` and picks it up; the hash includes
  it, so a percentage gap and a zero gap cannot share a bucket.
- The `gap`, `column-gap` and `row-gap` branches keep the share with
  `is_percentage_value()` (the helper the margin branches use) and `non_negative_share()`.
  When the value is a percentage the pixel fields are left at `0.0f`, so every
  existing `> 0.0f` read sees "nothing here" rather than a bare number.

`src/layout/LayoutBox.cpp`:

- `layout_flex()` resolves the share against `dimensions.content.width` once,
  before either axis reads it, and uses it in the place of `s.gap` for both
  `col_gap` and `row_gap`. A gap in `grid_column_gap`/`grid_row_gap` still wins,
  as before.
- At the stretch site, a `FlexNode` child whose height is auto is given the
  stretched content size in `width_basis_override` — the box has one basis slot,
  not two (`LayoutBox` has a 400-byte budget that suite 423 holds, and 392 were
  in use) — as `-(size + 1)`, so that `-1`, which already means "none", is not a
  stretch to zero. `layout_flex()` reads it as `container_inner_h` and the inner
  run is repeated against it.

## 3. What was measured

The task's own two lines, `main` at `5ada25f`, engine against Chromium 158
through `tools/reference/`:

| the page | before | after | Chromium |
| :--- | :--- | :--- | :--- |
| `display:flex;height:20px;gap:5%` in 400px, the second 50px item | `55 0 50 20` | `70 0 50 20` | `70 0 50 20` |
| `display:flex;width:200px` inside a flex container, its item `margin-left:10%;width:20px` | `20 20 20 0` | `20 20 20 20` | `20 20 20 20` |

`tests/suites/964-a-flex-containers-percentage-gap.cpp`: 16 assertions. On the
unmodified engine 8 of them fail (the two lines above, a two-gap sequence, a
10% share of a 200px container, a share of a padded border-box container, a
`column-gap` share, a `row-gap` share, and a grid container's share); all 16
pass with the change. The controls that must not move — a fixed `gap: 5px`, an
item with a height of its own inside a stretched container, `align-items:
flex-start`, a fixed grid gap — pass both ways.

- `make -j2 test` **917/917** and cross-origin **114/114**, measured on the
  merged tree (`main` at `0870c98d` plus this pull request; 914/914 on this
  branch's own base, `5ada25f`, before the merge added three suites of
  `main`'s).
- `make reftests` **359 agree, 143 disagree of 502**, the ledger exactly those,
  measured on the merged tree — the same figures `main` reports, so no vendored
  pair moved.
- `sizeof(LayoutBox)` **392**, under suite 423's 400-byte guard.

## 4. What is left

The task file's §5 said the writing-mode axis matters ("both lines"); it does
not, and this phase follows Chromium's answer, which is the box's own width for
both a row and a column container. `layout_grid()` reads the same three fields, so it is resolved with
them (its own page moved 55 → 70, Chromium's answer). A percentage gap in a
**column** container of a vertical writing mode is still read as the box's
inline size, which is what Chromium does for this row's pages; a vertical
writing mode where the block axis is the width was not measured.
