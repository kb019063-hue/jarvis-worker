# Phase 1380 — a destination-reading operation covers the clip

The Still open clause of
`docs/tasks/980-twelve-of-the-sixteen-composite-operations-of-a-canvas.md`
wondered whether the antialiased edge of a blended shape differs, because the
engine folds a pixel's coverage into the source's alpha before the blend where
Skia blends after. Measured against Chromium 158.0.0 on 23 December 2026, it does
not: every one of the sixteen operations answers a half-covered edge identically
in both — a `rgba(0, 0, 255, 0.5)` `fillRect(1.5, 0, 2, 8)` over opaque red
prints 64/128/64 alpha, `copy` included.

What differs is the pixels the shape does not touch at all. `copy`,
`source-in`, `source-out`, `destination-in` and `destination-atop` are the five
operations whose result with an empty source is not the destination, and the
browser applies them over the whole clip region of the draw: an opaque blue one
pixel `copy` on an 8 by 8 red canvas leaves one opaque pixel and clears the
other sixty-three, and under a `rect(2, 2, 2, 2)` clip exactly those four pixels
go. The engine painted the pixels the shape covered and stopped, so `copy` left
sixty-three red pixels where the browser leaves one.

## What changed

`DestinationReadGuard` (`src/render/Canvas2D.cpp`) is constructed by every
primitive that composites — `fill`, `stroke`, `fillRect`, `strokeRect`, text and
`drawImage`. Under one of those five operations, and only then, it:

1. keeps the bitmap's pre-draw pixels in `m_dst_snapshot`;
2. paints the empty-source result over the whole region through
   `set_pixel_safe`, so the clip — and a clip mask's per-pixel coverage — decides
   which pixels a draw may touch at all;
3. lets `composite_pixel_at` read the destination from the snapshot rather than
   from the bitmap, so the shape's own pixels compose against what was there and
   not against the erased result painted first.

The five operations are named in one place, `composite_op_reads_the_destination`;
every other operation, the blend modes included, leaves an untouched pixel as it
found it and pays nothing.

## What is measured, and by what

`tests/suites/1380-a-destination-reading-operation-covers-the-clip.cpp` holds the
whole region for each of the five, the clip that bounds it, the controls that
must not move (`destination-out`, `source-over`, `multiply`, `screen`, `xor`,
`lighter`, `overlay`, `darken`, `lighten`), and the half-covered edge under
`copy` and under `destination-out`. Every expected string in it is Chromium
158.0.0's answer, read through `tools/watch/chrome.sh`, not the engine's.

Before this phase the suite fails at its first assertion (the `copy` leaves 64
opaque pixels where the browser leaves 1); after it, all 1202 engine suites
pass.

## Still open

A draw with a visible shadow keeps the covered-pixels-only behaviour: the guard
stands aside when `shadowColor` is not transparent, because the shadow's replay
composes against the snapshot the shadow itself belongs under. That, and the
cost of a full-bitmap snapshot per draw on a large canvas, are in
`docs/tasks/1380-a-destination-reading-operation-stops-at-its-shape.md`.
