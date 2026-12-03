# Phase 700 — canvas filters read off-canvas sources

Finding 700. Row 60's remaining engine item after Phase 677: the `filter`
input was the canvas-sized capture buffer, so a filter saw the primitive the
canvas had clipped, not the primitive the page drew. A square hanging off the
edge blurred like its on-canvas remainder; a square wholly off-canvas was
invisible to `blur()` and cast no `drop-shadow()` at all, no matter where the
offset pointed — the same clipped world Phase 677 found the shadow pipeline
living in, one consumer over.

## The capture's overflow is the filter's input

`m_captured_off_pixels` (Phase 677) held alpha alone, because that is all a
shadow's blur consumes. A filter consumes colour — `blur()` averages
premultiplied RGB, `grayscale()` mixes channels, `drop-shadow()` takes the
source's silhouette — so the store now keeps the whole folded pixel (paint
alpha × coverage × global alpha, exactly as the on-canvas capture branch
folds) and overwrites on re-record, like the on-canvas branch does. The
shadow derives alpha from it; nothing of the shadow pipeline changes.

`set_pixel_safe`'s bounds branch recorded for visible shadows only; it now
records for any live capture, and `record_captured_off_pixel` refuses
anything no band wants. The bands (Phase 677's, plus the filter's) are what
keep the store bounded.

## The bands

`capture_source_bands` answers, per live capture, the product intervals a
consumer can still carry back to the bitmap: the shadow-relevant band
(Phase 677 — true offsets, `canvas + 2 * reach` wide wherever the offset puts
it) when the shadow is visible, plus one band per filter function that reads
neighbours — `blur`, whose band is the canvas expanded by its kernel radius
(`make_gaussian_kernel`'s: three sigma of the CSS length, capped at the
larger dimension), and `drop-shadow`, whose band is the canvas expanded by
its blur radius and moved by its **true, never-clamped** offset, the lesson
Phase 677 learned from Skia. Per-pixel functions (`brightness`, `contrast`,
`grayscale`, `sepia`, `invert`, `opacity`, `hue-rotate`, `saturate`) repaint
only pixels the bitmap already holds and add no band; with no visible shadow
and no neighbour-reading filter the bands are empty and every walk is
canvas-clipped, exactly as it always was.

The painter loops walk their geometry ∩ (canvas ∪ every band) through
`capture_axis_intervals` — sorted, merged per axis, the gap between the
canvas and a distant band never visited, because it is neither paintable nor
a source. `fill_rect`, the scan-line rasteriser (`stroke_paths` rides on it;
its spans walk the canvas columns and each band's off-canvas columns
separately), `blit_text` and both `drawImage` paths share the one helper.

## The filter plane

`replay_captured` builds the filter input over the capture's own extent —
canvas ∪ every band, wherever the offsets put it — fills it with the
captured pixels (canvas buffer, then the off-canvas store), and runs
`ImageFilter::apply_filters` on it as before. Pixels nobody captured are
transparent, which is the "outside the drawing" the filter functions
already treat; a `blur` cannot see past its radius, a `drop-shadow` cannot
see past its offset plus radius, and the bands are cut exactly there. The
plane is bounded — each band is `canvas + 2 * reach` wide — and a defensive
cap at the image-data limit falls back to the canvas-sized plane (the
pre-Phase-700 behaviour) for the pathological case of several functions
whose bands spread wider than the cap. The output loop reads the plane at
each canvas pixel; the pre-existing coverage gates are untouched.

## Verification

- **The suites**, `tests/suites/700-*.cpp` (new, three files, one `TEST`
  each, per the suite-per-file rule): a 2×2 square fully off the left edge,
  blurred by 1px, equalling pixel for pixel its on-canvas translation
  shifted +7 rows 7–8 — a Gaussian with transparent-outside padding cannot
  tell where the bitmap ends, so any dropped, shifted or double-counted
  source disagrees somewhere; a square straddling the edge whose blur
  demonstrably differs from the blur of its clipped remainder (the pre-phase
  answer) and equals its whole-shape twin; `drop-shadow(-99990px 0px red)`
  over `fillRect(100000, 3, 4, 4)` on a 20×16 canvas painting red at
  `(10,3)`..`(13,6)` — sharp, and blurred by 2px inside the kernel's reach
  and nothing beyond it — on `HTMLCanvasElement` and `OffscreenCanvas`, the
  filter twin of the Phase 677 case Skia found. Red check:
  `git stash push -- src/render/Canvas2D.cpp include/litebird/render/Canvas2D.hpp`
  and the first suite fails at `alphaA(0,7) != "0"` — the off-canvas source
  is invisible.
- **Floors:** `make test` exits 0 — 724 engine suites and 114 cross-origin
  checks; js conformance 1153/1158, DOM 678/678, WPT 9570/9824, test262
  15416/15686 — all at or above their floors, unchanged.

## Remaining (row 60)

None — the capture, the shadow and the filter all read the primitive's
pixels wherever they land.
