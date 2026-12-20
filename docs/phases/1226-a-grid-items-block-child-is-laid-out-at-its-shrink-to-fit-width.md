# Phase 1226 — a grid item's block child is laid out at its shrink-to-fit width

**Phase 1226, finding 1226.** Claimed 19 December 2026 as row 118 of the
table (`docs/tasks/990-a-grid-items-block-child-is-laid-out-at-its-shrink-to-fit-width.md`),
branch `arena/a376d5b5-jarvis-worker`, base `b04dd268`. The row is struck
through in this pull request: `main` held 78,022 bytes of `AGENTS.md`'s
80,000 when the strike was written, and the struck row with its phase and
finding links grows the file to about 78,250.

## What was measured

Three ways are not available for layout: jsdom 31.0.0 has no layout, so the
oracle is Chromium 158.0.8127.0 alone, through `tools/watch/chrome.sh`,
with this engine beside it. The row's case, in a block 160px wide with
`font: 16px/20px monospace`, a `display:grid` host whose child declares
`display:inline-block; padding:2px; border:1px solid` and holds a block
child of `width:40%`:

| box | engine on `b04dd26` | this head | Chromium |
| --- | --- | --- | --- |
| the grid host | 160 × 125 | 160 × 85 | 160 × 85 |
| the 40% child | 27.67 × 66 | 67.6 × 26 | 67.59 × 26 |
| the same box in a plain block (control) | 60.16 × 125, child 27.67 × 66 | the same | 60.17 × 125, child 27.66 × 66 |

Virel's trial page `p1226_grid_flex` (the comment of 19 December 08:49 UTC)
held the cases the first head of this pull request lost — non-stretched
items — and all eight of its lines are answered here as Chromium answers
them:

| id | engine, first head | this head | Chromium |
| --- | --- | --- | --- |
| `g_start` | 0 240×44 | 0 52×84 | 0 52×84 |
| `g_start_c` | 2 118×20 | 2 24×60 | 2 24×60 |
| `g_center` | 0 240×44 | 94 52×84 | 94 52×84 |
| `g_center_c` | 2 118×20 | 96 24×60 | 96 24×60 |
| `fr_auto` | 0 52×44 | 0 52×84 | 0 52×84 |
| `fr_auto_c` | 2 118×20 | 2 24×60 | 2 24×60 |
| `fc_start` | 0 240×44 | 0 52×84 | 0 52×84 |
| `fc_start_c` | 2 118×20 | 2 24×60 | 2 24×60 |

The first head skipped §10.3.9's shrink-to-fit for every flex or grid
item, which mended the row's seven stretched lines and lost these eight:
a grid item that is not stretched is sized fit-content against its area
(CSS Grid 1 §6.6), and so is a column flex item that is not stretched on
the cross axis (CSS Flexbox 1 §9.4). The guard now asks which of those the
container's algorithm resolves to, and `layout_flex` places a row item's
children again at the main size the algorithm gave it, which the first head
set on the box without placing them — the same half of the defect the row
names, on the flex side.

## The cause

The item's raw `display` still says `inline-block` — only the computed
display is blockified (CSS Display 3 §2.7) — so `layout_block` ran the
§10.3.9 shrink-to-fit for it and its children were placed in the
shrunken width. The grid's stretch then set the box to its area
(`layout_grid`, the `AlignItems::Stretch` branch) without placing them
again, so the `width: 40%` child answered against the shrink-to-fit width
and the host's height followed it. In a row flex container the first pass
laid the item at a heuristic width and `layout_flex` assigned the main size
afterwards the same way, without placing the children at it.

## The fix

`item_lays_out_at_its_area` (in `LayoutBox.cpp`) says whether the
container's algorithm gives the item the width it lays out at: a grid item
whose inline axis resolves to stretch, and a row flex item, whose main size
the algorithm assigns. Where it does, `layout_block` and
`layout_inline_formatting_context` skip the §10.3.9 shrink and the item
fills the width it was given; where it does not — `justify-self: start` or
`center`, `align-self: flex-start` in a column — the shrink answers
fit-content against the area, which is what Chromium gives those.
Out-of-flow and floated boxes keep their shrink-to-fit (§10.3.7,
§10.3.5), and `width: fit-content` keeps its formula. After the flex
algorithm assigns a row item's main size, `layout_flex` marks the item's
subtree and lays it out again at that size, with the item's percentages
still resolving against the container's inner size
(`width_basis_override`), and leaves the algorithm's size on the box.

## What holds it

`tests/suites/1226-a-grid-items-block-child-is-laid-out-at-its-shrink-to-fit-width.cpp`
pins the row's grid case, the non-grid control, the inline path and the
flex item: it fails on `b04dd26` at the row's host height (125 against 85)
and passes here. The first head of this phase laid every row item at a
heuristic width and re-laid the item's whole subtree whenever the
algorithm moved it, which on a nest of `display:flex` divs compounded
per level: the deep pages `flex containers` and `laid out: chain of flex
containers` timed out where `main` passes in 11–12 s. The sizing now runs
before the pass, which lays each item at its hypothetical margin-box
width, so an item the algorithm does not move is laid once and only a
grow or a shrink re-lays — those two pages are 0 failed, slowest 11.5 s.
`make test` is 1093/1093, `make reftests` agrees with its ledger (365
pairs, 137 recorded disagreements), `check_docs --base origin/main` and
`check_suites` are clean, and the suite alone passes under `make -j2
asan-suite`.
