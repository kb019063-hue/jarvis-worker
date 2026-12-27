# Finding 1380 — the empty source stopped at the shape

## What was asked

`docs/tasks/980-twelve-of-the-sixteen-composite-operations-of-a-canvas.md` left
one question open after Phase 1092 landed the compositor: *the operation is
applied to the pixel's coverage before the blend, where the browser blends a
partly covered pixel after* — so a half-covered edge under a blend mode might
differ.

## What the oracle said

It does not. Chromium 158.0.0 and the engine answer the same four bytes for
every one of the sixteen operations at a half-covered edge: 8 by 8 canvas,
opaque red, then `rgba(0, 0, 255, 0.5)` `fillRect(1.5, 0, 2, 8)`, row 4,
columns 1 to 3, `copy` giving `0,0,255,64 | 0,0,255,128 | 0,0,255,64` and
`destination-atop` `255,0,0,64 | 255,0,0,128 | 255,0,0,64` in both. The premise
was wrong; folding coverage into alpha before a compositing step that then
multiplies and adds is the same arithmetic as blending and then scaling, for
every operation that is linear in the source alpha — and all sixteen are.

## What the oracle found instead

The pixels the shape does **not** reach. Same red canvas, an opaque blue
`fillRect(4, 4, 1, 1)`, and `copy` asked for:

    Chromium 158:  one opaque pixel, sixty-three transparent
    the engine:    sixty-four opaque — the shape painted, the rest left red

`source-in`, `source-out`, `destination-in` and `destination-atop` are wrong the
same way, and they are exactly the five operations whose result with an empty
source is not the destination. Every other operation — `destination-out`,
`source-over`, the blend modes, `lighter`, `xor` — leaves an untouched pixel as
it found it, and there the engine was right.

The region is the clip, not the canvas and not the shape: a `copy` shape entirely
inside a `rect(2, 2, 2, 2)` clip clears those four pixels and leaves the other
sixty red, and a shape entirely outside the clip clears the clip anyway.

## Why it happened

The rasterizer visits the pixels a shape covers. That is the Canvas 2D reading,
and for fourteen of the sixteen operations it is indistinguishable from the
browser's, because the operation applied with an empty source is the identity.
For the other five it is not, and the browser's compositor — a Skia layer under
`kClear`-family blends — runs the operation over the whole drawing region with
whatever coverage the shape has there, zero included.

## What it cost

A guard around every primitive that composites: keep the pre-draw pixels, paint
the empty-source result across the region, and compose the shape's own pixels
against the kept pixels. The one case deliberately left out is a draw with a
visible shadow, where the shadow's replay would have to compose against a
snapshot that includes the shadow; that is the still-open point of
`docs/tasks/1380-a-destination-reading-operation-stops-at-its-shape.md`.
