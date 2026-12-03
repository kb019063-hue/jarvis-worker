# Canvas shadows exist since Phase 391

**Canvas shadows exist since Phase 391** ([`docs/phases/391-canvas-shadows.md`](docs/phases/391-canvas-shadows.md), [finding 391](docs/findings/391-nothing-cast-a-shadow.md)): `shadowBlur`, `shadowColor`, `shadowOffsetX`, `shadowOffsetY` were all **`undefined`**, so nothing this engine drew ever cast one. Four live accessors and a `ShadowCapture` guard now paint a primitive's shadow underneath the shape; `shadowColor` starts transparent black, and the offsets move it to `(x + ox, y + oy)`.

**Phase 557** ([phase](docs/phases/557-canvas-shadow-blur-gaussian.md), [finding](docs/findings/557-shadow-blur-was-a-box.md)) replaces the three box passes and rounded radius with `ImageFilter::blur_alpha`, using the shared normalized Gaussian kernel at **sigma = `shadowBlur / 2`**. Fractional sigma is retained, the kernel is truncated at three standard deviations with transparent pixels outside the canvas, and zero blur remains sharp. The `shadowBlur` state stays a double until the kernel bounds its work to the canvas.

**Oracle:** `tests/suites/557-canvas-shadow-blur-gaussian.cpp` checks a one-pixel shadow impulse: blur 2 (σ=1) gives alpha 41 centre / 25 axial / 15 diagonal / 5 two pixels out; blur 1 (σ=0.5) gives 158 / 21 / 3. `make -j2 test`: 593 engine suites and 114 cross-origin checks passed.

**Phase 614** ([notes](docs/phases/614-canvas-shadow-alpha.md), [finding 614](docs/findings/614-shadows-ignored-paint-alpha.md)) fixes shadow source alpha, double global alpha, filter source alpha, and zero-offset self-shadow; it tests gradient-filled text, `putImageData`, and OffscreenCanvas.

**Phase 620** ([notes](docs/phases/620-clip-shadows-after-drawing.md), [finding 620](docs/findings/620-shadow-source-was-clipped-too-soon.md)) defers the clip until captured shadows, filters, and source pixels are replayed, avoiding double clip coverage and allowing shadows from outside a clip to land inside.

**Phase 676** ([notes](../phases/676-offcanvas-sharp-rectangle-shadows.md), [finding](../findings/676-canvas-clipped-shadow-source-at-boundary.md)) captures the outside contribution of solid integral `fillRect` with identity transform, no filter, zero blur and integral offset when a shadow enters the canvas. Phase 417 already added the seven text properties previously described here as missing.

**Still open:** general capture and blur buffers are canvas-sized, not bounding-box-sized; off-canvas shadow sources remain unsupported for blur, transforms, fractional geometry/offsets, gradients, patterns, filters, paths, images and text, and for coordinates beyond the bounded special case.

## Files

`src/render/Canvas2D.cpp`, `include/litebird/render/Canvas2D.hpp`, `include/litebird/render/ImageFilter.hpp`, `src/render/ImageFilter.cpp`, `tests/suites/391-canvas-shadows.cpp`, `tests/suites/557-canvas-shadow-blur-gaussian.cpp`

## Described in

[`docs/phases/391-canvas-shadows.md`](docs/phases/391-canvas-shadows.md), [`docs/findings/391-nothing-cast-a-shadow.md`](docs/findings/391-nothing-cast-a-shadow.md); Phase 557: [`docs/phases/557-canvas-shadow-blur-gaussian.md`](docs/phases/557-canvas-shadow-blur-gaussian.md), [`docs/findings/557-shadow-blur-was-a-box.md`](docs/findings/557-shadow-blur-was-a-box.md); HTML §4.12.5.1

## Note

The box-kernel defect is held by impulse pixels, not a visual-ramp-only assertion: shadowBlur 2 must use σ=1, while shadowBlur 1 must preserve σ=0.5 rather than round to a one-pixel box. Keep the original-context default-colour assertion; copying `shadowColor` to a fresh context lets an opaque default pass. `reset()` resets drawing state, not the bitmap.
