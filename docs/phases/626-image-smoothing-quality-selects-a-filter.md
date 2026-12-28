# Phase 626 — imageSmoothingQuality selects a filter

**Finding:** [`docs/findings/626-the-quality-that-selected-nothing.md`](../findings/626-the-quality-that-selected-nothing.md)

Phase 382 put `imageSmoothingEnabled` and `imageSmoothingQuality` on the
context as live accessors, and made the enabled flag choose between the
nearest pixel and a bilinear sample. The quality was stored, reported,
carried by `save()`/`restore()` and reset by `reset()` — and selected
nothing. `low`, `medium` and `high` all filtered bilinearly, because the
sampler took only the boolean. Row 59 of "Open tasks" has recorded that,
and the aliasing it left behind, ever since.

## What was wrong

```cpp
sample_image_bilinear(*img, ix, iy, image_smoothing_enabled)  // quality unread
```

`image_smoothing_quality` was read by the property getter and by nothing
else. And bilinear is the wrong filter for a downscale however it is
chosen: it samples the two-by-two neighbourhood of the destination
pixel's centre and ignores the rest of the footprint, so a fine
checkerboard shrunk far enough aliases into a few of its cells instead of
averaging to grey.

## What changed

`src/render/Canvas2D.cpp`, beside `sample_image_bilinear`:

- **`sample_image_box`** — the area average. Every source pixel under the
  rectangle the destination pixel covers contributes, weighted by the
  area of it that falls inside, so a downscale is the true mean of its
  footprint. At a scale of one the rectangle is one pixel, so a 1:1 draw
  is exact.
- **`sample_image_bicubic`** — the Catmull-Rom kernel over the four-by-four
  neighbourhood. Smoother than bilinear on an upscale, where the bilinear
  tent creases at pixel boundaries, and exact at a pixel centre.

The identity-transform `drawImage` now chooses by quality and scale:
`low` is bilinear, as it always was; `medium` and `high` box-filter a
downscale; `high` bicubic-filters an upscale. A 1:1 draw is exact under
all three, and with smoothing off the quality changes nothing, as before.

The general (transformed) `drawImage` path and the pattern sampler still
filter bilinearly: a box over a rotated or sheared footprint is a
parallelogram, and the pattern's scale is the one row 59 already flags.
`low` is unchanged, so every existing pixel expectation still holds.

## The suite

`tests/suites/626-image-smoothing-quality-selects-a-filter.cpp`:

- a 9×9 checkerboard downscaled to 3×3: `low` returns single cells
  (255/0, aliased, because at a 3× reduction the bilinear centre lands on
  a pixel centre), while `medium` and `high` return the box mean of each
  3×3 block (142 or 113);
- the same draw at `low` and at `medium` differ, which is the quality
  selecting something;
- a 1:1 draw is the source exactly at all three qualities;
- a 2×2 upscaled to 8×8 differs between `low` and `high`, the bicubic not
  creasing where the bilinear does;
- with smoothing off, `low` and `high` agree.

## Checks

```
make test                647/647 suites
make conformance         1973/1973 DOM trees
make js-conformance      1153/1158
make dom-conformance     678/678
make render-conformance  71/72 pages with the one recorded AVIF known failure
                         (72 of 72 accounted for); 41/41 body-origin pages;
                         45016/45016 canvas checks
make check-docs / check-numbers / check_rows   ok
```
