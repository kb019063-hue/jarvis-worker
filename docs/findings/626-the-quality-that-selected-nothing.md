# Finding 626 — the quality that selected nothing

**Severity:** a property that did nothing, and the aliasing it left behind.
`imageSmoothingQuality` was stored and reported correctly and changed no
pixel; a downscale filtered bilinearly and aliased where a box filter
would have averaged.

**Found by:** reading the sampler. `drawImage` called
`sample_image_bilinear(*img, ix, iy, image_smoothing_enabled)` — the
boolean, and only the boolean. `image_smoothing_quality` was read by the
property getter and by nothing else, so `low`, `medium` and `high` were
three names for one filter.

**Repro:**

```js
var src = /* an 8x8 checkerboard of 1px cells */;
var cc = document.createElement('canvas'); cc.width = 3; cc.height = 3;
var gg = cc.getContext('2d');
gg.imageSmoothingQuality = 'high';
gg.drawImage(src, 0, 0, 3, 3);   // identical to 'low': bilinear, aliased
```

At a 3× reduction the bilinear centre lands exactly on a source pixel
centre, so the draw returned single cells — 255 or 0 — instead of the
mean of each 3×3 block.

**What changed:** `low` is bilinear; `medium` and `high` box-filter a
downscale (the area average of the footprint, so a fine pattern greys out
instead of aliasing); `high` bicubic-filters an upscale. A 1:1 draw is
exact under all three.

**What this does not fix:**

- The general (transformed) `drawImage` path and the pattern sampler
  still filter bilinearly at every quality. A box over a rotated or
  sheared footprint is a parallelogram, not the axis-aligned rectangle
  the box filter averages, and the pattern's scale is the one row 59
  already flags. Row 59 keeps that clause.
- `medium` and `high` share the box filter on a downscale; they differ
  only on an upscale, where `high` is bicubic and `medium` is bilinear.
