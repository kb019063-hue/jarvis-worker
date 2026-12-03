# Finding 710 — `flex-grow` was shared equally because nothing ever measured the item first

**Severity:** one layout defect, row-direction flex only; the row it is, of
the four finding 704's diff left open, and the oldest class of the three
years-old ones: a heuristic that was never wrong *enough* to fail a test
until Chromium was asked the same question.

**Evidence:** `make reference-diff` against Chromium 158.0.8127.0 at 800×600,
`tests/reference/corpus/flex-grow-weighted.html` and
`flex-grow-shrink.html`, content boxes; the numbers are finding 704's table,
re-measured after the fix.

| line | what the page asks | reference | engine before | engine after |
| :--- | :--- | :--- | :--- | :--- |
| `#a` | `flex-grow: 2` and `flex-grow: 1`, both `flex-basis: 0`, over 800px | 533.328, 266.672 | 400, 400 | 533.333, 266.667 |
| `#b` | `flex: 0 0 120px` beside `flex-grow: 1; flex-basis: 0` | 120, 680 | 400, 400 | 120, 680 |
| `#r1` | `flex: 1 1 auto` and `flex: 2 1 auto`, `column-gap: 10px` | 263.328, 526.672 | 400, 400 | 263.333, 526.667 |
| `#r2` | `flex: 1 1 300px` beside `flex: 1 1 auto`, `column-gap: 10px` | 545, 245 | 400, 400 | 545, 245 |

## What the code did

`layout_flex`'s row path laid every item out at an equal share of the
container — `dimensions.content.width / in_flow.size()` when the item had no
`width` of its own — and then computed the line's free space from those laid-out
widths. Two consequences, and the second hid the first:

1. **`flex-basis` was never read in the row path at all.** The column path
   already consulted it for the height; the row path sized items by the split
   and by `width` alone, so `flex: 0 0 120px` asked to be 120px and was given
   400.
2. **The free space was already spent before the shares were computed.** The
   equal split fills the container, so `free_space` came out near zero (or
   negative — `400 + 10 + 400` in an 800px line with a 10px gap), and the grow
   loop that followed had nothing to distribute. The weights `flex-grow: 2`
   and `flex-grow: 1` carried were read — `grow / total_grow × free_space`
   was there, correct arithmetic — and multiplied by a number the equal split
   had already consumed. The defect was not in the distribution; it was that
   nothing measured the items first, so the distribution had no space to work
   with.

A negative free space was never resolved at all: there was no shrink path, so
an overflowing line stayed overflowing with every item at its split width
regardless of `flex-shrink`.

## What fixed it

The row path now sizes the way §9.2.3 and §9.7 say: one layout pass per item
(so margins, borders and heights are resolved), the flex base size from
`flex-basis`, then `width`, then the content size (`max_content_width` — the
measure the shrink-to-fit paths already had), clamped by `min`/`max-width`;
lines collected by that hypothetical size; the gaps subtracted before any
share; positive free space shared by the grow factors with `flex-grow: 0`
taking no part; negative free space given up by the shrink factors weighted
by the base size, floored at min-width, the floored item's excess falling to
the rest. The resolved size is set on the item's `content.width` — the grid
path's own mechanism for an item the container sizes — because the old
code's re-layout after the `+=` returned at once and never re-measured
anything.

## What this finding does not claim

- **A grow past `max-width` is not clamped and redistributed** (§9.7's
  post-distribution clamp): the row's bullets scope the clamp to the
  hypothetical size. No corpus page asks; a phase that does must say so in
  the ledger's sight, not here.
- **Percentage widths on flex items** still resolve against the equal-split
  available width, not the container's inner main size.
- **Text inside a resized item does not re-wrap** at the new width: the item
  is set, not re-measured, as a grid item is not. An item whose content is
  text asks for its max-content basis and grows from there; the lines inside
  it keep the wrap the first pass gave.
- **The column path is unchanged** — it read `flex_basis` already and
  `flex-column` agrees box for box.

## What is still open

Defects 2–4 of the same row, each its own pull request: `grid-auto-rows`
never reaching the implicit rows, a grid item that spans tracks given the
first track alone, and the UA sheet's missing `border-spacing` (#709,
Keldrin's). The ledger after this fix: 15 of 129 boxes disagree, and those
15 are exactly those three defects' pages.