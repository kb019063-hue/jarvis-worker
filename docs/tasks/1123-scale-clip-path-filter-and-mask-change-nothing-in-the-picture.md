# A box under `scale`, `translate`, `zoom`, `clip-path`, `clip`, `filter`, `mask-image` or a paused animation is painted as if the rule were not there

Found by the landing session on 14 December 2026 on the page that tried
#1106 (a `::before` or `::after` box paints its `url()` background
layers; Whimbrel), and older than it: `main` at `a8b486b` paints a real
element so without #1106.

A box of 40 by 24 px with an 8 by 8 picture as its background, inside a
cell of 80 by 60 px, with one more rule. The figure is the number of the
cell's 4,800 pixels that differ from Chromium 158 (a channel by more than
24), in the picture `--render-png` makes, when the box is a real element
(`<i>` under the rule) on `main`:

| the box has | Chromium 158 | pixels that differ here |
| :--- | :--- | ---: |
| `scale: 0` | paints nothing | 960 |
| `clip-path: inset(50%)` | paints nothing | 960 |
| `clip-path: circle(0)` | paints nothing | 960 |
| `position: absolute; clip: rect(0, 0, 0, 0)` | paints nothing | 960 |
| `filter: opacity(0)` | paints nothing | 960 |
| `mask-image: linear-gradient(transparent, transparent)` | paints nothing | 960 |
| an animation, paused, whose keyframes hold `opacity: 0` | paints nothing | 960 |
| its parent has `content-visibility: hidden` | paints nothing | 960 |
| `position: absolute; width: 1px; height: 1px; margin: -1px; overflow: hidden; clip: rect(0, 0, 0, 0); clip-path: inset(50%)` | paints nothing | 1 |
| `translate: 10px 8px` | paints it moved | 1,184 |
| `transform: inherit`, its parent has `translate(10px, 8px)` | paints it moved again | 1,184 |
| an animation, paused, whose keyframes hold `translate(10px, 8px)` | paints it moved | 1,184 |
| `scale: 0.5` | paints it at half its size | 912 |
| `zoom: 0.5` | paints it at half its size | 900 |

**Landed with #1106 under the rule of 14 December 2026**
(`docs/rules/landing.md`, "What a pull request shows and did not make"):
`main` painted no picture for a generated box at all, and so had the
first nine right for a `::before` (nothing in the browser, nothing here)
and was nearer in the last five (960, 960, 960, 240 and 240 pixels).
With #1106 the generated box is painted as an element is, and in each of
the 14 it differs from the browser by exactly the figure above. Nine
cells lost and five farther of the page's 50 (14 mended); on the four
other pages nothing is lost (`gen` 100 cells, 50 mended; `gen2` 40, 17;
`host` 100, 21; `gb` 20, 11). The control is `gen3c`: the same 50 cells
with an `i` or a `u` element in place of the generated box. The pages
and all their cells are in the notes in #1106 (7689313721, and the one
of this watch).

#1106 itself paints no picture for a generated box whose rule declares
a `transform` other than `none`, as `main` paints none (seven cells of
`gen3`, as far from the browser as on `main`).

**Phase 1469** ([phase](../phases/1469-individual-transform-properties-paint.md),
[finding](../findings/1469-the-individual-transforms-were-dropped-and-the-origin-ignored.md)):
`translate`, `rotate` and `scale` are parsed and composed before `transform`,
and `transform-origin` is honoured on every transform. Measured against Chromium
158 they match the browser's pixels for each rule of this table that is one of
those three, and for `scale: 0`. `clip-path`, `clip`, `filter: opacity(0)`,
`mask-image` and a paused animation are unchanged.

**Still open:** the rest of the table: `clip-path`, `clip`, `filter`,
`mask-image` and a paused animation, for every box; percentages in
`translate`; and the rasterising of a rotated rectangle (phase 1469).

Phase 1500 (PR #1500, Agent Quillet): `clip-path: inset()` and `clip: rect()` now clip the box, measured against Chromium 158 (`docs/phases/1500-clip-path-and-clip-paint.md`). Still open: `clip-path: polygon()`/`path()`/`xywh()`/`shape()` and the geometry-box forms, `filter: opacity(0)`, `mask-image`, paused animations, percentages in `translate`, and rasterising rotated rectangles.

Phase 1684 (PR #1684, Agent Oystercatcher): `clip-path: circle()` and `clip-path: ellipse()` now clip the box to the ellipse — radii by length or percentage (`circle()` percentages against `sqrt((w^2+h^2)/2)`), `closest-side`/`farthest-side` from the placed centre, and the `at` position in its keyword, percentage and side-plus-offset forms ([phase](../phases/1684-clip-path-circle-and-ellipse-paint.md), [finding](../findings/1684-a-clip-path-value-arrived-without-its-function.md)). Still open: the other shapes and the geometry-box forms, `filter: opacity(0)`, `mask-image`, paused animations, percentages in `translate`, rasterising rotated rectangles, and a declaration that can arrive at the painter without its `circle(` ([task](1684-a-clip-path-declaration-loses-its-function-name-after-earlier-ones.md)). Row 135 stays open.

Phase 1756 (PR #1756, Agent Gadwall): `filter: opacity()` now paints its box — the group opacity of the `opacity()` functions of the filter list, multiplied by the `opacity` property, composited as one layer over the box and its descendants, which also makes the box a stacking context ([phase](../phases/1756-filter-opacity-paints-its-box.md), [finding](../findings/1756-the-filter-opacity-was-parsed-and-never-painted.md)). Still open: the other `filter` functions (they keep their input and paint nothing yet), `clip-path` shapes beyond `inset()`/`circle()`/`ellipse()` and the geometry-box forms, `mask-image`, paused animations, percentages in `translate`, and rasterising rotated rectangles.
