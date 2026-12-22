# The layout sized a ratio box as if the property were not there

**Finding 1335.** Phase 1267 gave `aspect-ratio` its grammar
(`auto || <ratio>`) and the read-back path its answers, and nothing in the
layout named the property — `grep -rn 'aspect-ratio' src/` found the media
feature, the longhand list and the grammar, and no layout code. So every
answer the browser derives from the ratio was missing, on a probe of fifteen
elements beside a 120 by 60 picture (Chromium 158.0.8127.0 against `main`
`1c5fed9`):

| the box | Chromium 158 | here |
| :--- | :--- | :--- |
| `width: 200px; aspect-ratio: 16/9` | 200x112.5 | 200x0 |
| `height: 90px; aspect-ratio: 16/9` | 160x90 | 800x90 |
| `aspect-ratio: 16/9`, both axes auto | 800x450 | 800x0 |
| `width: 200px; aspect-ratio: auto 16/9` | 200x112.5 | 200x0 |
| `width: 200px; aspect-ratio: auto` | 200x0 | 200x0 |
| `width: 200px; aspect-ratio: 1` | 200x200 | 200x0 |
| the 16/9 box with `max-height: 50px` | 200x50 | 200x0 |
| the 16/9 box with `min-height: 150px` | 200x150 | 200x150 |
| `box-sizing: border-box`, `width: 200px`, `padding: 10px`, a 5px border | 200x112.5 | 200x30 |
| the 120 by 60 picture, `aspect-ratio: 4/1` | 120x30 | 120x60 |
| the picture, `aspect-ratio: auto 4/1` | 120x60 | 120x60 |
| the picture, `width: 200px; aspect-ratio: 4/1` | 200x50 | 200x100 |
| `width: 50%` of a flow-root wrapper, `aspect-ratio: 2/1` | 400x200 | 400x200 |
| a percentage width in a shrink-to-fit span | 0x0 | 0x0 |

Phase [1335](../phases/1335-the-layout-reads-aspect-ratio.md) mends the nine
differing lines: the cascade parses `auto || <ratio>` into
`ComputedStyle`'s `aspect_ratio_w`/`aspect_ratio_h` and the `has`/`auto`
flags, an auto block size with a ratio takes its height from the used width
(through `box-sizing`), a definite block size transfers through the ratio to
an auto inline size, a ratio box neither self-collapses nor collapses
through its last child, and a replaced element is sized by the property's
ratio where it names one and not `auto`. The whole table is the browser's
with the phase (suite
`tests/suites/1335-the-layout-reads-aspect-ratio.cpp` holds all twenty
answers, sizes, `y`s and computed read-backs).

What the same probes found beside the row, and did not do:

- **`aspect-ratio: calc(16/9)` lays out as `auto`** — the box is 200x0 where
  Chromium 158 answers 200x112.5, applying the calculation; the read-back
  folds the `calc()` (Phase 1267) and the layout does not resolve it. The
  row's "Still open" keeps it.
- **A `flow-root` box's auto height does not grow to its floats** —
  `display: flow-root` around a 300px float is 0 high where the browser
  answers 300, with a definite-height control both sides keep at 10. That is
  a fault of float containment, not of the ratio, and it is why a ratio's
  flow-root box holding a float cannot be pinned here; it has a row of its
  own, under the row it is akin to.
- A zero-height box followed by a paragraph of margin: the browser collapses
  the paragraph's top margin with the empty box's and places both at the
  wrapper's top; here the empty box stands 16px down. `aspect-ratio: auto`
  has no part in it — the same page without the property answers the same —
  and margin collapse through a self-collapsing box is another row's work.
