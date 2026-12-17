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

**Still open:** each rule of the table, for every box.
