# Canvas shadows exist since Phase 391

**Canvas shadows exist since Phase 391** ([`docs/phases/391-canvas-shadows.md`](docs/phases/391-canvas-shadows.md), [finding 391](docs/findings/391-nothing-cast-a-shadow.md)): `shadowBlur`, `shadowColor`, `shadowOffsetX`, `shadowOffsetY` were all **`undefined`**, so nothing this engine drew ever cast one. Four live accessors and a `ShadowCapture` guard now paint a primitive's shadow underneath the shape; `shadowColor` starts transparent black, and the offsets move it to `(x + ox, y + oy)`.

**Phase 557** ([phase](docs/phases/557-canvas-shadow-blur-gaussian.md), [finding](docs/findings/557-shadow-blur-was-a-box.md)) replaces the three box passes and rounded radius with `ImageFilter::blur_alpha`, using the shared normalized Gaussian kernel at **sigma = `shadowBlur / 2`**. Fractional sigma is retained, the kernel is truncated at three standard deviations with transparent pixels outside the canvas, and zero blur remains sharp. The `shadowBlur` state stays a double until the kernel bounds its work to the canvas.

**Oracle:** `tests/suites/557-canvas-shadow-blur-gaussian.cpp` checks a one-pixel shadow impulse: blur 2 (σ=1) gives alpha 41 centre / 25 axial / 15 diagonal / 5 two pixels out; blur 1 (σ=0.5) gives 158 / 21 / 3. `make -j2 test`: 593 engine suites and 114 cross-origin checks passed.

**Phase 614** ([notes](docs/phases/614-canvas-shadow-alpha.md), [finding 614](docs/findings/614-shadows-ignored-paint-alpha.md)) fixes shadow source alpha, double global alpha, filter source alpha, and zero-offset self-shadow; it tests gradient-filled text, `putImageData`, and OffscreenCanvas.

**Phase 620** ([notes](docs/phases/620-clip-shadows-after-drawing.md), [finding 620](docs/findings/620-shadow-source-was-clipped-too-soon.md)) defers the clip until captured shadows, filters, and source pixels are replayed, avoiding double clip coverage and allowing shadows from outside a clip to land inside.

**Phase 677** ([notes](docs/phases/677-canvas-shadow-off-canvas-sources-and-bounding-box-blur.md), [finding 677](docs/findings/677-the-shadow-source-was-clipped-to-the-canvas.md)) closes the last two engine items: `set_pixel_safe`'s bounds-return branch now records off-canvas pixels beside the capture (`m_captured_off_pixels`, keyed `(y << 32 | x)`, alpha only, source-over on re-record), the painter loops walk each primitive's own extent clipped to the shadow-relevant region (`min(0, −ox) − reach … max(w, w − ox) + reach`, reach = three sigma, offsets clamped before rounding), and `paint_shadow` blurs the capture's bounding box expanded by that reach on a transparent-padded plane instead of a canvas-sized one. A shape hanging off the corner casts the shadow of its off-canvas pixels; a wholly off-canvas shape casts its offset shadow inside; the blur is bit-identical to the canvas-sized one (the equality suite compares the off-canvas shadow to its translated on-canvas twin across all 576 pixels). Filters are untouched — they replay canvas-sized and read none of the overflow.

**Oracle:** `tests/suites/677-*.cpp` (five files): fully off-canvas square casts opaque shadow inside (both directions); partially off-canvas square's `(28,28)` shadow pixel fed by source `(32,32)` one past the edge; off-canvas == translated on-canvas (blur 2, zero mismatches outside the source square); Phase 557 impulse values (41/25/15/5) re-pinned with the source in two canvas corners; a stroked square's off-canvas edges casting back inside through the rasteriser's span flush. Red check: stashing `Canvas2D.cpp`/`Canvas2D.hpp` aborts the first suite at `alphaAt(0,0) == "255"`. `make test`: 701 engine suites and 114 cross-origin checks pass; js 1153/1158, DOM 678/678, WPT 9570/9824, test262 15416/15686.

**Still open:** the seven text properties (`letterSpacing`, `wordSpacing`, `direction`, `fontKerning`, `fontStretch`, `fontVariantCaps`, `textRendering`) are still `undefined`.

## Files

`src/render/Canvas2D.cpp`, `include/litebird/render/Canvas2D.hpp`, `include/litebird/render/ImageFilter.hpp`, `src/render/ImageFilter.cpp`, `tests/suites/391-canvas-shadows.cpp`, `tests/suites/557-canvas-shadow-blur-gaussian.cpp`, `tests/suites/677-canvas-shadow-casts-from-outside-the-canvas.cpp`, `tests/suites/677-canvas-shadow-partially-offcanvas-shape.cpp`, `tests/suites/677-canvas-shadow-offcanvas-matches-translated.cpp`, `tests/suites/677-canvas-shadow-blur-reach-at-canvas-edge.cpp`, `tests/suites/677-canvas-shadow-stroke-outside-casts-inside.cpp`

## Described in

[`docs/phases/391-canvas-shadows.md`](docs/phases/391-canvas-shadows.md), [`docs/findings/391-nothing-cast-a-shadow.md`](docs/findings/391-nothing-cast-a-shadow.md); Phase 557: [`docs/phases/557-canvas-shadow-blur-gaussian.md`](docs/phases/557-canvas-shadow-blur-gaussian.md), [`docs/findings/557-shadow-blur-was-a-box.md`](docs/findings/557-shadow-blur-was-a-box.md); Phase 677: [`docs/phases/677-canvas-shadow-off-canvas-sources-and-bounding-box-blur.md`](docs/phases/677-canvas-shadow-off-canvas-sources-and-bounding-box-blur.md), [`docs/findings/677-the-shadow-source-was-clipped-to-the-canvas.md`](docs/findings/677-the-shadow-source-was-clipped-to-the-canvas.md); HTML §4.12.5.1

## Note

The box-kernel defect is held by impulse pixels, not a visual-ramp-only assertion: shadowBlur 2 must use σ=1, while shadowBlur 1 must preserve σ=0.5 rather than round to a one-pixel box. Keep the original-context default-colour assertion; copying `shadowColor` to a fresh context lets an opaque default pass. `reset()` resets drawing state, not the bitmap.
