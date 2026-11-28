# Finding 557 — Canvas shadow blur was a box

`CanvasRenderingContext2D.shadowBlur` used three box passes, with an integer
radius obtained by rounding `shadowBlur / 2`. The resulting kernel was not a
Gaussian, and small positive values jumped to a full one-pixel box. This
contradicted §4.12.5.1's mapping of half the `shadowBlur` value to the Gaussian
standard deviation. Canvas `filter: blur()` already used a normalized Gaussian,
but `shadowBlur` followed a separate implementation.

**Phase 557** replaces the shadow's box passes with the shared normalized,
separable Gaussian kernel. `ImageFilter::blur_alpha` applies it directly to the
captured coverage plane, with fractional sigma, support truncated at three
standard deviations, and transparent samples outside the canvas. The call uses
`sigma = shadowBlur / 2`; the shadow remains under the shape, keeps its colour
and offset, and retains its existing alpha treatment. `shadowBlur` is stored as
a `double`, and the kernel is bounded to the bitmap dimensions.

`tests/suites/557-canvas-shadow-blur-gaussian.cpp` checks a one-pixel impulse at
σ=1 (shadowBlur 2): alpha 41 at the centre, 25 axially, 15 diagonally and 5 two
pixels away. It also checks σ=0.5 (shadowBlur 1): 158 at the centre, 21
axially and 3 diagonally. The suite passed as part of `make -j2 test` (**585
engine suites**, plus **114/114** cross-origin checks).

**Still open:** the shadow's capture and blur buffers are canvas-sized rather
than bounded to the primitive; `putImageData` does not cast shadows, and
`OffscreenCanvas` plus gradient-filled text shadows are not measured. The
remaining text properties are listed under Phase 391.
