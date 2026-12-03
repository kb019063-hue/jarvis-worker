# Phase 677 — off-canvas shadow sources, bounding-box blur

Finding 677. Row 62's last two engine items: the shadow capture and its blur
buffer were sized to the canvas, and a shape drawn outside the canvas cast no
shadow at all — `set_pixel_safe` dropped every pixel past the bitmap edge at
its bounds check, so a square hung off the corner cast the shadow of its
clipped remainder, and a square wholly off-canvas cast nothing, even with an
offset aiming the shadow straight back at the bitmap.

## The capture keeps its overflow

`CanvasRenderingContext2D` gains `m_captured_off_pixels`, keyed
`(y << 32 | x)`: the pixel's alpha only, because the blur's source is alpha
alone (the shadow's colour is `shadowColor`'s, Phase 557). `set_pixel_safe`'s
bounds-return branch — the one place off-canvas pixels died — now records the
pixel beside the capture instead, folding paint alpha, coverage and global
alpha exactly as the on-canvas branch folds them, and compositing source-over
over any earlier record for the same pixel. A capture's bounding box
(`m_capture_min_x/y`, `m_capture_max_x/y`) tracks taken pixels, overflow
included.

The painters feed it. `fill_rect` walks its rectangle's *own* extent,
unclamped, intersected with the shadow-relevant region — the region always
contains the canvas, so no pixel that paints is lost, and pixels outside the
rectangle are never painted (an early version unioned the loop with the
region and filled the whole canvas blue; the 391 suite caught it the same
hour). The scan-line rasteriser unclamps too: its rows run to the geometry's
own extent clipped to the region, its span accumulator walks per-column
overlaps — the same quantity its clamped arithmetic reconstructed by hand —
and routes the coverage that falls outside the bitmap into a per-call map,
flushed into the capture after the scan; `stroke_paths` rides on
`rasterize_paths`, `blit_text` and both `drawImage` paths extend the same
way. A pixel whose shadow can never reach the bitmap — farther than the
blur's reach, or past where the offset can pull back — is not recorded at
all: it would land on the transparent pads of the blur buffer and contribute
nothing.

## The blur buffer is the box, plus its reach

`paint_shadow` no longer blurs a canvas-sized plane. It blurs the capture's
bounding box expanded by the blur's reach — three standard deviations of the
sigma (`shadowBlur / 2`, capped at the larger canvas dimension exactly as
`make_gaussian_kernel` caps it), so pixels farther out contribute nothing —
padded transparent-outside. A buffer of box-plus-reach blurs identically to
a canvas-sized one, because every read past its edge corresponds to a
genuinely transparent pixel; the region helper answers the same reach the
painters pad with, and clamps the offsets before rounding so an absurd or
infinite `shadowOffsetX/Y` bounds the arithmetic instead of overflowing it.
`shadow_relevant_region` is not gated on the capture depth — `paint_shadow`
runs from the capture's destructor, after the depth has already dropped to
zero. Filters are untouched: they replay from the canvas-sized buffer, read
none of the overflow, and `drop-shadow` needs no synthetic source.

## Verification

- **The suites**, `tests/suites/677-*.cpp` (new, five files, one `TEST`
  each, per the suite-per-file rule): a square wholly off-canvas casting an
  opaque shadow inside, both directions; a square hanging off the corner
  casting the shadow of its off-canvas pixels — `(28,28)` fed by source
  `(32,32)`, one past the edge; the off-canvas shadow equalled, pixel for
  pixel, to its translated on-canvas twin (blur 2, every pixel outside the
  second square compared, no magic constants — a dropped or shifted source
  disagrees somewhere); the Phase 557 impulse values re-pinned with the
  source in two canvas corners, where the padded box is smallest; a stroked
  square whose off-canvas edges cast back inside through the rasteriser's
  flush. Red check: `git stash push -- src/render/Canvas2D.cpp
  include/litebird/render/Canvas2D.hpp` and the first suite fails at
  `alphaAt(0,0) == "255"` — the shadow of the off-canvas square is not there.
- **Floors:** `make test` exits 0 — 701 engine suites and 114 cross-origin
  checks (the five new suites included; red run aborts at 308 without the
  fix); js conformance 1153/1158, DOM 678/678, WPT 9570/9824, test262
  15416/15686 — all at or above their floors, unchanged.

## Remaining (row 62)

The seven text properties (`letterSpacing`, `wordSpacing`, `direction`,
`fontKerning`, `fontStretch`, `fontVariantCaps`, `textRendering`) are still
`undefined`.
