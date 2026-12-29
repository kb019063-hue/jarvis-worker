# A destination-reading canvas operation stops at its shape

**An operation that reads the destination changes the pixels the shape does not
reach as well, and the browser applies it to the whole clip region of the draw**
(found by Phase 1380,
[phase](../phases/1380-a-destination-reading-operation-covers-the-clip.md),
[finding](../findings/1380-the-empty-source-stopped-at-the-shape.md)).

`copy`, `source-in`, `source-out`, `destination-in` and `destination-atop` are
the five operations whose result with an empty source is not the destination:
`copy` replaces it, the other four scale or drop it. Where a shape has no
coverage, an empty source is what the compositing step sees, and Chromium 158
applies the operation there too — over the whole clip region of the draw, not
only over the shape.

Measured 23 December 2026 through `tools/watch/chrome.sh`, on an 8 by 8 canvas
filled opaque red and then drawn with an opaque blue `fillRect(4, 4, 1, 1)`:

| asked | Chromium 158 | the engine before Phase 1380 |
| :--- | :--- | :--- |
| `copy` | 1 opaque pixel, the other 63 transparent | 64 opaque: the shape painted, the rest red |
| `copy` under `rect(2, 2, 2, 2)` | exactly those 4 pixels cleared, 60 red | 64 red, the shape was outside the clip |
| `source-in`, `destination-in`, `destination-atop`, `source-out` | everywhere outside the shape: transparent | red |
| `destination-out`, `source-over`, `multiply`, `screen`, `xor`, `lighter`, `overlay`, `darken`, `lighten` | outside the shape: unchanged | unchanged |

The region is the **clip**, not the canvas and not the shape's bounding box: the
clipped `copy` above clears four pixels and leaves sixty, and a shape entirely
outside the clip clears the clip and nothing else.

**Resolved in Phase 1380:** `DestinationReadGuard` keeps the bitmap's pre-draw
pixels while a primitive under one of these five operations runs, paints the
empty-source result over the whole region first (through `set_pixel_safe`, so the
clip decides which pixels a draw may touch at all), and lets the shape's own
pixels compose against the pre-draw snapshot. Fills, strokes, rectangles, text
and images all carry it; the sixteen operations' answers at a half-covered edge
were measured at the same time and already agreed with Chromium, so the
antialiased-edge question the old row had left open is closed as well.

**Still open:**

- **Phase 1550** applies the shadow and source as separate whole-clip passes
  for the destination-reading operations, and Chromium's `copy` path omits the
  shadow. Its Chromium 158 trial mends 57 of 79 differing answers with zero
  LOST, and a second primitive trial mends 72 of 74, zero LOST
  ([phase](../phases/1550-shadow-composites-cover-the-clip.md),
  [finding](../findings/1550-shadow-composites-skipped-the-clip.md)). Filter
  captures, blur rounding and partially covered clip edges still differ.
- **Phase 1583** applies a single `opacity()` filter to the shadow source before
  the two clip-wide passes, including off-canvas sources. A 616-reading Chromium
  158 trial mends 145, with zero LOST and 296 left
  ([phase](../phases/1583-opacity-filtered-shadows-cover-the-clip.md),
  [finding](../findings/1583-opacity-was-not-applied-to-shadow.md)). Other
  filter kinds/chains, opacity rounding and fractional-clip precision remain.
- **Phase 1629** covers a single alpha-preserving pointwise color filter and
  shadow: brightness, contrast, grayscale, sepia, invert, hue-rotate and
  saturate. A 1,001-reading Chromium 158 trial mends 351 with zero LOST and
  242 left ([phase](../phases/1629-color-filtered-shadows-cover-the-clip.md),
  [finding](../findings/1629-color-filtered-shadow-stopped-at-the-shape.md)).
- **Phase 1654** extends that path to chains made exclusively of the same
  alpha-preserving pointwise color filters: 345 of 713 different answers
  mended, zero LOST, 368 left over 1,078 readings
  ([phase](../phases/1654-chained-color-filtered-shadows-cover-the-clip.md),
  [finding](../findings/1654-a-color-filter-chain-kept-the-destination-outside-the-shape.md)).
- **Phase 1676** extends that path to a single opacity mixed with those
  color filters: 317 of 691 differing answers mended, zero LOST, 374 left
  over 924 readings
  ([phase](../phases/1676-opacity-and-color-filtered-shadows-cover-the-clip.md),
  [finding](../findings/1676-opacity-in-a-color-filter-chain-kept-the-destination.md)).
  Multiple-opacity or spatial-filter chains, SVG primitives and precision
  remain open.
- `putImageData` is not a compositing draw (it replaces pixels whatever
  `globalCompositeOperation` says) and is deliberately outside this; a
  destination-reading operation with a filter remains open.
- The engine's own `drawImage` with a `copy` op over a large canvas now
  allocates one snapshot of the bitmap per draw, as the browser's layer does;
  the cost of that on a 4-Mpixel canvas is not measured.

## Files

`src/render/Canvas2D.cpp` (`DestinationReadGuard`, `composite_pixel_at`),
`include/litebird/render/Canvas2D.hpp`, `tests/suites/`

## Described in

[Phase 1380](../phases/1380-a-destination-reading-operation-covers-the-clip.md),
[finding 1380](../findings/1380-the-empty-source-stopped-at-the-shape.md); the
composite operations themselves: [Phase 1092](../phases/1092-compose-in-premultiplied-space.md),
`docs/tasks/980-twelve-of-the-sixteen-composite-operations-of-a-canvas.md`; the
Canvas 2D compositing model: HTML §4.12.5.1.3.

## Note

The oracle is a page: fill the canvas opaque, ask the operation, draw a one-pixel
shape, and read `getImageData`. Chromium's answer for each of the five is the
whole row of the table above; for `copy` the count of opaque pixels is the
cheapest line to assert, and the clip case is what tells the region from the
canvas.
