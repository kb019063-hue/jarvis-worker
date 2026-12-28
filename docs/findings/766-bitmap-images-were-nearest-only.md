# Finding 766 — bitmap images were nearest only

Status: **resolved for the bitmap renderer baseline**: images painted through
`BitmapRenderer::DrawImageCommand` are bilinearly resampled at scale, placed
through the inverse of the current transform, and 1:1 exact. Quality-selected
box/bicubic and mip past 64px remain open. Phase 766,
`docs/phases/766-bitmap-images-are-resampled-bilinearly.md`.

## The finding

The bitmap renderer's image path sampled one source texel per device pixel:

```cpp
int sx = (x - dst_x) * src_w / dst_w;
```

Nearest-neighbour, integer division, no half-pixel, no inverse. A 2×2 image
scaled to 4×4 came out as four 2×2 blocks; a 4×4 scaled to 2×2 aliased. The
transform stack was consulted only to axis-align the destination rectangle,
so rotation produced a stretched bounding box, not a rotated image. Canvas has
filtered since Phase 382 and quality-selected since 626, but every `<img>`,
`background-image: url()` and SVG `<image>` paints through the bitmap
renderer, not Canvas — so no page saw filtering outside a `<canvas>`.

## Why nothing noticed

No reftest asserted a scaled `<img>` pixel value. The 1:1 path is exact under
both nearest and bilinear (the half-pixel centre lands on the texel centre),
so the corpus's 1:1 image pages passed. Thumbnail pages exist only as manual
browsing, not as pixel assertions, and the eye forgives blockiness until the
two renderers are put side by side.

## The rule it breaks

Within the engine's own model: the bitmap renderer claimed to honour the
transform stack (`PushTransform`/`PopTransform` are emitted for `transform:`)
and to paint images, but its sampling contradicted both — the same source
image produced different answers in Canvas (filtered) and in the document
(blocky), and a transformed image contradicted its own bounding box.

## The fix

Phase 766, section 2: a clamped bilinear tent with centre-exact 1:1, sampled
at `src = (inv(p_dev) - rect.origin)/rect.size * srcSize` per device pixel,
over the bbox of `m.map_rect(rect)` and behind the existing rounded-clip.
Singular transforms draw nothing.

## What it still costs

One filter only (bilinear). A downscale still aliases a fine checker into a
few cells where Canvas's `medium`/`high` would grey it to its area mean; an
upscale still creases at pixel boundaries where Canvas's `high` would be
bicubic. Footprints past 64px have no mip. Border radius is the bbox-scaled
scalar, not the rotated ellipse.

