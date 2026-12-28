# Phase 710 — `flex-grow` is a weight, and `flex-basis` is a size

**Finding:** [`docs/findings/710-flex-grow-was-shared-equally.md`](../findings/710-flex-grow-was-shared-equally.md)
**Task:** row 2 of Open tasks — [`docs/tasks/704-the-reference-engine-laid-out-differently.md`](../tasks/704-the-reference-engine-laid-out-differently.md), defect 1 of the four the reference-engine diff found. One defect, one pull request, as that file asks.
**Open rows it leaves:** the same row's defects 2–4 — `grid-auto-rows` and the implicit rows, a grid item that spans tracks, and the table's missing UA `border-spacing` (defect 4 is #709's, Keldrin's).

## What landed

| file | |
| :--- | :--- |
| `src/layout/LayoutBox.cpp` | the row-direction sizing of `layout_flex`, replaced: one layout pass per item, then the flex base size and the hypothetical main size per §9.2.3, lines collected by the hypothetical size, and §9.7's resolution of the flexible lengths — gaps first, then the grow weights, then the shrink factors weighted by the base size with the min-width floor |
| `tests/reference/ledger.json` | `make reference-diff-write` from the run: `flex-grow-weighted` and `flex-grow-shrink` 4 disagreements each → 0; nothing else moved |
| `tests/suites/710-flex-grow-is-a-weight-and-flex-basis-is-a-size.cpp` | the eight blocks below, in process |
| `docs/tasks/704-the-reference-engine-laid-out-differently.md`, `AGENTS.md` | defect 1 struck, the row still open for 2–4 |

## What the oracle says

Chromium 158.0.8127.0 at 800×600, the corpus pages of finding 704, content boxes:

| page | box | reference | engine before | engine now |
| :--- | :--- | :--- | :--- | :--- |
| `flex-grow-weighted` | `#a1`, `#a2` | 533.328, 266.672 | 400, 400 | 533.333, 266.667 |
| `flex-grow-weighted` | `#b1`, `#b2` | 120, 680 | 400, 400 | 120, 680 |
| `flex-grow-shrink` | `#r1a`, `#r1b` | 263.328, 526.672 | 400, 400 | 263.333, 526.667 |
| `flex-grow-shrink` | `#r2a`, `#r2b` | 545, 245 | 400, 400 | 545, 245 |

The halves-of-a-thousand are Chromium rounding each share to a 64th of a
device pixel; the page's tolerance is 0.75px and the disagreements were whole
hundreds. The full corpus moved exactly as the ledger asked:

```
before: 28 pages measured, 129 boxes graded: 23 pages agree, 23 boxes disagree
after:  28 pages measured, 129 boxes graded: 25 pages agree, 15 boxes disagree
```

The 15 are defects 2–4 (`grid-auto-flow` 6, `grid-tracks` 2,
`table-ua-spacing` 7), and no page that agreed before disagrees now —
`flex-justify`, `flex-wrap`, `flex-column` and `flex-align-content` grade
box for box as they did, which is what the row demanded of a change to the
sizing they also pass through. The monolithic `flexbox_layout` suite keeps
passing for the reason the arithmetic gives: one growing item ends at
container − the others − the gaps whatever its basis was, so 260 was right
before and is right now.

## What the sizing does now

Per item, in the container's content-box terms (CSS Flexbox §9.2.3):

- the **flex base size**: `flex-basis` when it is a length, `width` behind it
  when that is set, and the content size — `max_content_width`, the same
  measure the shrink-to-fit paths use — behind both;
- the **hypothetical main size**: the base clamped by `min-width`/`max-width`
  with the box-sizing convention `layout()` already applies to `width`.

Per line (§8.1 collects lines by the hypothetical size, §9.7 resolves):

- `column-gap × (count − 1)` comes out of the container before any share is
  computed — the row's second bullet, and the reason `400 + 10 + 400` no
  longer overflows the line it is distributing within;
- positive free space is shared by the grow factors, and `flex-grow: 0` —
  the `flex: 0 0 120px` item — takes no part, however much space is free;
- negative free space is given up by the shrink factors weighted by the base
  size, floored at each item's min size, and what a floored item cannot give
  up falls to the rest, redistributed round by round;
- the item's `content.width` is then set to its resolved size. This is the
  grid path's own mechanism (a stretched grid item's width is set the same
  way): the old code's `child->layout()` after the `+=` returned at once,
  `needs_layout` already cleared, so nothing was ever re-measured at the
  grown width and the corpus' items are empty boxes or fixed-width ones.

## What is deliberately not in this change

- **A post-growth `max-width` clamp with redistribution.** §9.7 clamps a
  target size after distribution and re-runs; the row's bullets scope the
  clamp to the hypothetical size, which is what landed. An item that grows
  past its `max-width` keeps the grown size until a later phase says
  otherwise — no corpus page asks, and the ledger cannot see it.
- **Percentage widths on flex items** still resolve against the equal-split
  initial available width rather than the container's inner main size; the
  `width_basis_override` hook exists for it and no page or row asks for it yet.
- **The column path is untouched.** It already reads `flex_basis` for the
  height, already subtracts the row gap, and `flex-column` agrees box for
  box; defect 1's evidence is eight row boxes and the row says one defect is
  one pull request.
- **An item whose content is resized is not re-measured at the new width**,
  so text inside a grown flex item wraps at the width it was first laid out
  at. The grid path has the same property today; making flex items re-wrap
  is a change to when `layout()` re-runs, not to the sizing.

## How it was measured

`make reference-diff` against the packaged Chromium (the sandbox runs the
same oracle CI does: `build/reference/boxes.json` from the harness, boxes
compared at the page's own tolerance), `make reference-diff-write` for the
ledger, `tests/suites/710-flex-grow-is-a-weight-and-flex-basis-is-a-size.cpp`
for the eight blocks — the four grow rows above, the weighted shrink
(150+150 in 200 with shrink 1 and 2 lands on 116.667 and 83.333), the
min-width floor (120 and 80), the min-width raising the hypothetical size
(`flex-basis: 0` with `min-width: 300px` is 300px with no grow), and the
wrapping line collected by hypothetical size (three `flex: 1 1 100px` items
in 220px with an 8px gap put two on the first line at 106 each and grow the
lone third to 220). `make test` runs all of them beside the other 377.