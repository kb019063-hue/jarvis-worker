# The individual transform properties paint, about `transform-origin`

**Phase 1469, [finding 1469](../findings/1469-the-individual-transforms-were-dropped-and-the-origin-ignored.md).**
Task: "A box under `scale`, `translate`, `zoom`, `clip-path`, `clip`, `filter`,
`mask-image` or a paused animation is painted as if the rule were not there"
([task](../tasks/1123-scale-clip-path-filter-and-mask-change-nothing-in-the-picture.md)),
row 139. This phase takes three of its rules (`translate`, `rotate`, `scale`)
and the `transform-origin` that every transform needs. Measured against
Chromium 158.0.0 (`build/reference`) on 27 December 2026, one red 40x24 box at
(100, 100) per page, read from a screenshot of each. Agent Murrelet.

## What was wrong

`translate`, `rotate` and `scale` were not in the parser's list of supported
properties, so each declaration was dropped before the cascade saw it. A box
that declared one was painted where it stood.

`transform-origin` was stored and hashed but never read by the painter. Every
transform therefore pivoted about the page's top-left corner, not the box's:
`scale: 0.5` on a box at (100, 100) landed at (50, 50). The engine's own
`transform: scale(0.5)` had the same fault. Task 1106 had recorded this as
open ("`transform-origin` is not honoured").

## What changed

- `CssParser.cpp`: `translate`, `rotate` and `scale` are supported properties.
- `StyleResolver`: the three declared values are kept as strings (`none` is
  empty) and set `has_transform`. The cache key includes them.
- `resolve_transform_matrix` replaces the three places that parsed
  `transform_str` alone. It parses `translate(...)`, `rotate(...)`,
  `scale(...)` and then the `transform` list, in the spec's order. A value
  written by space (`translate: 10px 8px`, `scale: 2 3`) has its arguments
  joined by commas first, because the function reader splits on commas.
- `box_transform_matrix(box)` (`PaintCommand.cpp`, declared in
  `PaintCommand.hpp`): the matrix about the box's transform origin, the
  reference box being its border box and the default the centre. It is
  `T(o) · M · T(-o)` with `o` the origin in page coordinates. The painter
  pushes it, the hit test inverts it, and the layer offset of a transformed
  element reads its translation from it.
- `transform_origin_offset`: keywords (`left`, `center`, `right`, `top`,
  `bottom`, either order), percentages of the border box, and lengths in
  pixels. A single value sets the horizontal, and the vertical is the centre.

## Measured against Chromium 158.0.0

Each figure is the count of red pixels and the box they make, the page
being 240x240 with the box at (100, 100). Engine before, engine after, and
Chromium.

| the box declares | Chromium 158 | `main` | this phase |
| :--- | :--- | :--- | :--- |
| `translate: 10px 8px` | 960, 110..149 by 108..131 | 960, 100..139 by 100..123 | 960, 110..149 by 108..131 |
| `transform: translate(10px,8px)` | 960, 110..149 by 108..131 | same | same |
| `rotate: 90deg` (40x10) | 400, 115..124 by 85..124 | nothing (off the page) | 400, 115..124 by 85..124 |
| `transform: rotate(90deg)` (40x10) | 400, 115..124 by 85..124 | nothing | 400, 115..124 by 85..124 |
| `scale: 0.5` | 240, 110..129 by 106..117 | 240, 50..69 by 50..61 | 240, 110..129 by 106..117 |
| `transform: scale(0.5)` | 240, 110..129 by 106..117 | 240, 50..69 by 50..61 | 240, 110..129 by 106..117 |
| `scale: 0` | nothing | 960 | nothing |
| `scale: 0.5; transform-origin: 0 0` | 240, 100..119 by 100..111 | 240, 50..69 | 240, 100..119 by 100..111 |
| `scale: 0.5; transform-origin: 100% 100%` | 240, 120..139 by 112..123 | 240, 100..119 | 240, 120..139 by 112..123 |
| `rotate: 90deg; transform-origin: bottom right` | 400, 140..149 by 70..109 | nothing | 400, 140..149 by 70..109 |

`main` painted `scale: 0` at full size: the property was not read at all.

## What is still open

- `translate`, `rotate` and `scale` are written as the three functions with
  `px` and unitless values. A percentage or `em` in `translate` is read as its
  number, as `transform: translate()` already reads it: the box moves by 10 for
  `translate: 10%`. The spec's percentage is of the border box, and that is
  not done here.
- The rotated rectangle is rasterised as its axis-aligned bounding box.
  `transform: rotate(30deg) scale(1.5)` paints 4,340 red pixels here and 2,108
  in Chromium for the same box. This is a fault of the rasteriser, not of the
  matrix, and it is not in this phase.
- `clip-path`, `clip`, `filter: opacity(0)`, `mask-image` and a paused
  animation are unchanged; they are the rest of row 139.

## Files

`src/css/CssParser.cpp`, `src/css/StyleResolver.cpp`,
`include/litebird/css/StyleResolver.hpp`, `src/render/PaintCommand.cpp`,
`include/litebird/render/PaintCommand.hpp`, `src/shell/BrowserShell.cpp`,
`src/layout/LayoutTree.cpp`, `tests/suites/1469-individual-transform-properties-paint.cpp`.
