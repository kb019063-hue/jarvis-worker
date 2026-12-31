# Phase 1755: a grid item under a non-stretch alignment is as tall as its content

[Finding 1755](../findings/1755-align-self-baseline-was-stretched-to-the-row.md).
The task is finished:
[1661-justify-items-centres-an-empty-auto-item](../tasks/1661-justify-items-centres-an-empty-auto-item.md)
(Phase 1713 did its inline axis).

## What was wrong

Phase 1713 left the block axis open on symmetry grounds: an item
under `align-items: center` "is as tall as its content for the same
reason, and the engine stretches it to the row". Measured with
Phase 1713's table transposed, that turned out to be wrong for
`center`/`start`/`end`/`align-self` -- an auto-height item takes its
content height in its own layout, and only the placement loop's
`stretch` case ever resized it, correctly gated. The suite below
locks those rows in.

The block-axis alignment that did stretch was `baseline`:
`align-self: baseline` (kept as a flag since Phase 1546) was ignored
by grid placement, so a baseline item fell through to the container's
default `stretch` -- in a 50px row, an empty baseline item came out
50 tall at the row's top, where Chromium puts a 0-height box on the
shared baseline of its row.

## What changed

`src/layout/LayoutBox.cpp`, grid only:

- **Baseline offsets** (`grid_item_baseline_offset`): an item's first
  baseline as an offset from its top margin edge -- its first line's
  baseline, or its bottom margin edge when it has no line (the
  synthesized baseline), found with the same first-line walk the
  inline formatting context uses for an inline-block's baseline.
- **Row baselines**: in the row-sizing pass, single-row items with
  `align-self: baseline` share their row's baseline -- the largest
  above-baseline extent -- and the row grows until the largest
  below-baseline extent fits under it. A baseline item spanning
  several rows does not take part and falls back to the start edge.
- **Placement**: a baseline item keeps its content height and is
  placed on the shared baseline (`y_offset = row baseline - its own
  offset`) instead of entering the stretch case.

`align-items: baseline` on the container is still not represented
(the `AlignItems` enum has no baseline value; `align-self` carries
the flag), and flex items' baseline alignment is likewise still
unimplemented -- both noted in the finding, neither changed here.

## Measured

The new suite, `tests/suites/1755-a-grid-item-under-a-non-stretch-alignment-is-as-tall-as-its-content.cpp`,
Phase 1713's table transposed (a 300px grid, `auto 50px` rows, a 30px
first item): empty under `center` (y=55,h=0), `start` (at the row's start),
`end`, `align-self: end`, a text item under
`center`, a declared 40px height, a 50%-of-area height, the default
`stretch` (still fills the row), an auto row sized by a tall sibling
(centred empty item in it), margins counted in the margin box, a
block child inside the item, a two-row span, and definite-height
`1fr` rows -- all as they already were, now held to the page. Then
the baseline rows: a text item and an empty item sharing a baseline
(the text item keeps its 20px line height unstretched, the empty one
sits on its baseline at h=0), and an auto row that grows to 55px so
a two-line item's below-baseline extent fits beside a 30px empty
item's baseline.

`make test-in-stretches` passes every suite (1,447 with this one
added, plus the 114 cross-origin checks). In one process `make test`
aborts at suite 906's timing budget in this sandbox (211-221ms
against 200 allowed, control ~2ms) -- on `main` without this phase
as well, measured twice; alone suite 906 takes 15-40ms. The
stretches run, each suite in its own process as CI runs them, is
the green measure here. `make js-conformance` 1202/1203,
`make dom-conformance` 678/678, `make wasm-conformance` 1226/1236
(10 listed, 0 unlisted) and `make wpt` 20314/20837 (523 listed, 0
unlisted) are unchanged in kind. check-numbers, check-suites and
check_docs pass.
