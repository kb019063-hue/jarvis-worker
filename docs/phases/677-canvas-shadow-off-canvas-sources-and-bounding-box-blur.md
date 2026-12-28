# Phase 677 — off-canvas shadow sources, bounding-box blur

Finding 677. Row 62's last two engine items: the shadow capture and its blur
buffer were sized to the canvas, and a shape drawn outside the canvas cast no
shadow at all — `set_pixel_safe` dropped every pixel past the bitmap edge at
its bounds check, so a square hung off the corner cast the shadow of its
clipped remainder, and a square wholly off-canvas cast nothing, even with an
offset aiming the shadow straight back at the bitmap.

## The capture keeps its overflow

`CanvasRenderingContext2D` gains `m_captured_off_pixels`, keyed by the exact
64-bit `(y, x)` pair: the pixel's alpha only, because the blur's source is
alpha alone (the shadow's colour is `shadowColor`'s, Phase 557).
`set_pixel_safe`'s bounds-return branch — the one place off-canvas pixels
died — now records the pixel beside the capture instead, folding paint alpha,
coverage and global alpha exactly as the on-canvas branch folds them, and
compositing source-over over any earlier record for the same pixel. A
capture's bounding box (`m_capture_min_x/y`, `m_capture_max_x/y`) tracks
taken pixels, overflow included. The key must not truncate: a source may sit
anywhere the primitive's coordinates reach.

**The shadow-relevant region travels with the true offset.** A source pixel
`x` can feed a visible shadow only when `x + ox ± reach` meets the canvas, so
the region is the band `[-ox - reach, m_width - ox + reach)` — the **true**
offset, never clamped to a window around the canvas. The first cut of this
phase clamped `shadowOffsetX` to `±(m_width + m_height + reach)` before
finding the band, and Dunlin's independent Skia comparison (run on PR #676)
caught it the same day: on a 20×16 canvas, `shadowOffsetX = -99990` with
`fillRect(100000, 3, 4, 4)` paints red at x = 10..13 in Skia — the shadow of
the far-off rectangle lands at `[100000 - 99990, 100004 - 99990)` — and
nothing here, because the clamped offset threw the source away. The band's
*width* is `m_width + 2 * reach` whatever the offset, so clipping every walk
to it stays bounded; distant geometry and distant offset cancel instead of
being refused. The band need not contain the canvas, so each painter walks
its extent ∩ (canvas ∪ region) as at most three ranges per axis — the canvas
part (every on-canvas pixel paints or is captured, shadow or not — a filter
capture with a transparent shadow keeps the plain canvas-clipped walk; the
406 suite caught the version that forgot it within the hour) plus the
region's part split around the canvas, skipping the gap that is neither
paintable nor a source. `fill_rect`, the scan-line rasteriser (rows as
ranges, spans walked over canvas columns and region columns separately, the
off-canvas coverage flushed per row), `blit_text` and both `drawImage` paths
all share one `canvas_walk_ranges` helper; an early version unioned
`fill_rect`'s loop with the region instead of intersecting and painted the
whole canvas blue, which the 391 suite caught the same hour. Rounding goes
through clamped 64-bit helpers, so unrestricted-double coordinates and
offsets cannot overflow the arithmetic.

## The blur buffer is the box, plus its reach

`paint_shadow` no longer blurs a canvas-sized plane. It blurs the capture's
bounding box expanded by the blur's reach — three standard deviations of the
sigma (`shadowBlur / 2`, capped at the larger canvas dimension exactly as
`make_gaussian_kernel` caps it), so pixels farther out contribute nothing —
padded transparent-outside. A buffer of box-plus-reach blurs identically to
a canvas-sized one, because every read past its edge corresponds to a
genuinely transparent pixel; the region helper answers the same reach the
painters pad with, and every coordinate in the composite is bounded by the
region (a source in the band lands at `x + ox ∈ [-reach, m_width + reach)`),
so the true offsets cannot overflow the composite either.
`shadow_relevant_region` is not gated on the capture depth — `paint_shadow`
runs from the capture's destructor, after the depth has already dropped to
zero. Filters are untouched: they replay from the canvas-sized buffer, read
none of the overflow, and `drop-shadow` needs no synthetic source.

## Verification

- **The suites**, `tests/suites/677-*.cpp` (new, six files, one `TEST`
  each, per the suite-per-file rule): a square wholly off-canvas casting an
  opaque shadow inside, both directions; a square hanging off the corner
  casting the shadow of its off-canvas pixels — `(28,28)` fed by source
  `(32,32)`, one past the edge; the off-canvas shadow equalled, pixel for
  pixel, to its translated on-canvas twin (blur 2, every pixel outside the
  second square compared, no magic constants — a dropped or shifted source
  disagrees somewhere); the Phase 557 impulse values re-pinned with the
  source in two canvas corners, where the padded box is smallest; a stroked
  square whose off-canvas edges cast back inside through the rasteriser's
  flush; and the Skia-found case — `fillRect(100000, 3, 4, 4)` with
  `shadowOffsetX = -99990` on a 20×16 canvas painting red at `(10,3)`..`(13,6)`,
  sharp and blurred (equalled to its translated twin across all 320 pixels),
  on both `HTMLCanvasElement` and `OffscreenCanvas`. Red check:
  `git stash push -- src/render/Canvas2D.cpp include/litebird/render/Canvas2D.hpp`
  and the huge-offset suite fails at `px(10,3) == "255,0,0,255"`.
- **Floors:** `make test` exits 0 — 702 engine suites and 114 cross-origin
  checks; js conformance 1153/1158, DOM 678/678, WPT 9570/9824, test262
  at or above its floor — all unchanged by the mend.

## Remaining (row 62)

The seven text properties (`letterSpacing`, `wordSpacing`, `direction`,
`fontKerning`, `fontStretch`, `fontVariantCaps`, `textRendering`) are still
`undefined`.
