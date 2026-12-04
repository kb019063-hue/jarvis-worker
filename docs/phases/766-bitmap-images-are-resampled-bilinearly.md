# Phase 766 — bitmap images are resampled bilinearly

Task: ROADMAP Wave 1 #2 — Rasterizer upgrade — image resampling
Finding 766; agent Larch.

## 1. What was wrong, in one probe

Painting a 2×2 red/green/blue/yellow checker stretched to 4×4 through the bitmap
renderer (the `<img>` path, not Canvas) came out in nearest-neighbour blocks:
each source pixel copied to a 2×2 block, with a hard edge in the middle.
A 1:1 draw was exact, but every scaled draw was aliased — the page's
thumbnail looked like its pixels, not like an image of them. The same code
also ignored the transform stack except for its axis-aligned bounding box, so
a `rotate(45deg)` on an image's containing block stretched the bounding box
and not the image.

`src/render/BitmapRenderer.cpp:DrawImageCommand` computed

```cpp
int sx = (x - dst_x) * src_w / dst_w;
```

an integer division per pixel, and sampled exactly one texel. No filtering,
no half-pixel centre, no inverse transform. `Canvas2D::drawImage` has filtered
since Phase 382 (bilinear, then `medium`/`high` box/bicubic in 626, footprint
logic in 701, pattern filtering in 752), but the bitmap renderer — the path
every `<img>`, CSS `background-image: url()` and SVG `<image>` paints through —
never learned any of it.

## 2. The change

`src/render/BitmapRenderer.cpp`:

- **Bilinear resampling.** A new `sample_image_bilinear(const ImageData&, float x, float y)`
  (the same four-tap tent Canvas uses, with clamped edge texels so a 1:1 draw
  is exact) is the sole sampler. Its weights sum to 1, so a flat region stays
  flat and a 1:1 draw reproduces the source exactly — the half-pixel placement
  (`x = (p_local.x - rect.x)/rect.width * src_w`) already puts a 1:1 pixel
  centre on its texel centre.
- **Transform-correct placement.** The handler no longer truncates the mapped
  rect to integers. It takes `m = current_transform()`, its `inv`, and the
  axis-aligned bbox `tr = m.map_rect(arg.rect)` as the scan bounds. Each
  device pixel centre `(x+0.5,y+0.5)` is mapped back with `inv` to local space,
  tested against `arg.rect`, and then normalized to source coordinates
  `(p_local.x - rect.x)/rect.width * src_w`. Rotation, shear and scale are all
  correct to the device pixel; a singular matrix draws nothing.
- **Border radius.** The rounded-rect clip still runs in device space, on `tr`
  scaled by the same bbox ratio, as before — now over the correct scan bounds.
- **Open:** `medium`/`high` quality selection (box/bicubic), mipLevels for
  >64px footprints, and a true rotated-ellipse radius for borders remain
  deferred — recorded in the finding.

## 3. Verification

- `tests/suites/766-bitmap-images-are-resampled-bilinearly.cpp`: a 2×2 checker
  image at 1:1 is exact; the same image scaled to 4×4 is bilinear — centre
  pixels are `~128`, not `0` or `255`, edge pixels are blended with the clamped
  neighbour, and a rotated 2×2 still samples its four colours; bite-proved
  against the reverted tree (nearest blocks).
- `make test`:  **engine suites pass**, own suite included, ASan/UBSan clean.
- `make render-conformance`: at recorded values (reftests and body-origin
  unchanged — the pages that do not scale an `<img>` pixel-past; scaled image
  pages, if any, will now show the filtered result and need their expectations
  updated, not widened).
- `make metrics`: no figure moved.

## 4. What is still open

- Quality-selected box/bicubic filtering and mip levels for large footprints
  (Canvas has them since 626/701/752; the bitmap renderer has the bilinear
  baseline).
- True rotated border-radius clipping (the radius is still the bbox-scaled
  scalar, not the ellipse the transform carries).
- The terminal renderer still has no image path.

