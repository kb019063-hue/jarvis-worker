# Finding 700 — The filter input was clipped to the canvas

**Severity:** every canvas filter saw the primitive the canvas had clipped,
not the primitive the page drew. A square hanging off the edge blurred like
its on-canvas remainder; one wholly off-canvas was invisible — `blur()` of
nothing was nothing, `drop-shadow()` cast nothing wherever the offset
pointed. Phase 677 had made the capture believe in off-canvas pixels for the
shadow; the filter was still living in the clipped world, one consumer over,
reading the same canvas-sized buffer the shadow used to.

**Found by reading row 60's remaining item against the replay path.** The
"Still open" line said filters use canvas-sized input buffers and cannot
read off-canvas source pixels; `replay_captured` confirmed it — the filter
plane was `m_width × m_height`, filled from the canvas buffer alone, and
`set_pixel_safe`'s bounds branch recorded for visible shadows only. The
design is Phase 677's, applied twice: record what the primitive drew past
the edge, and run the consumer over the capture's own extent instead of the
bitmap's.

**The store had to widen, and that cleaned it up.** Alpha alone was enough
for a shadow — the blur consumes alpha, the colour is `shadowColor`'s — but
`blur()` averages colours and `grayscale()` mixes them, so the overflow store
now keeps the whole folded pixel. That also retired a small lie of Phase 677:
the off-canvas record composited source-over on re-record, while the
on-canvas capture branch overwrites — two behaviours for one capture. Both
now overwrite, which is the capture's own semantics (the last pixel the
primitive painted at a coordinate is its pixel there; the compositing happens
at replay, through `set_pixel_safe`, for on-canvas and off-canvas sources
alike).

**The bands are the whole bound.** Which off-canvas pixels matter is exactly
the backwards question Phase 677 answered for shadows: a source pixel feeds
the bitmap iff some consumer's neighbourhood meets it — the shadow's band,
`blur`'s radius around the canvas, `drop-shadow`'s radius around the canvas
moved by its true offset. Per-pixel functions add nothing, and with no
visible shadow and no neighbour-reading filter there are no bands at all, so
the walks stay canvas-clipped and the store stays empty for a filter that
cannot read past the edge anyway. Every band is `canvas + 2 * reach` wide
wherever its offset puts it, which is what bounds the store, the walks and
the plane regardless of how absurd the offsets are; only several functions
whose bands spread wider than the image cap fall back to the canvas-sized
plane, and they fall back to the exact pre-phase behaviour rather than to a
lie.

**The suites assert equality, not constants.** The blur of an off-canvas
square equals, pixel for pixel, the blur of the same square drawn on-canvas
and translated — a Gaussian with transparent-outside padding cannot tell
where the bitmap ends, so any dropped, shifted or double-counted source
disagrees somewhere in the strip. The straddling square's suite refuses the
pre-phase answer directly: the blur of the whole square differs visibly from
the blur of its clipped remainder at the edge, and that difference is the
finding. The huge-offset `drop-shadow` suite mirrors Phase 677's Skia case —
source at x = 100000, offset −99990, red at `(10,3)`..`(13,6)`, sharp and
blurred, on both canvas kinds.
