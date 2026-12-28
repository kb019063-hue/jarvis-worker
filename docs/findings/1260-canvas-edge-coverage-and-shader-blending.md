# Finding 1260 — canvas partial pixel coverage needs shader-AA geometry and distinct coverage blending

Status: **closed by Phase 1260**. `fillRect(0.5, 0.5, 4, 4)` left its corner
pixel clear (`0,0,0,0` instead of `199,100,50,128`), standalone circles and
1-segment strokes differed across every edge pixel, and `240 of 450` partial
coverage pixels in Chromium 158's group-D probe (`docs/tasks/999-a-canvas-pixel-that-a-shape-covers-in-part.md`)
disagreed with the browser.

## Why pixel-centre sampling and source-alpha folding failed

`Canvas2D` had two independent gaps that masked each other:

1. **All geometry routed through pixel-centre or non-matching coverage.**
   `fill_rect` tested integer pixel bounds `(px + 0.5)` so `fillRect(0.5, 0.5, 4, 4)`
   skipped row 0 and col 0 completely, while `fill_subpaths` used a uniform 4×4
   grid whose sample layout did not match Direct3D/Skia 4× MSAA (`[(6,2),
   (14,6), (2,10), (10,14)] / 16`), causing even integer triangles (`0,0 8,0
   0,8`) and paths to diverge on every partial pixel.
2. **Partial coverage was folded into alpha or rounded prematurely.**
   Skia shader-AA primitives (`GrFillRectOp`, `GrQuadPerEdgeAA`, analytic
   circle AA) keep coverage distinct from `globalAlpha` and colour alpha until
   coverage blending (`double` `inv_sa = (255 - sa0 * cov) / 255`), whereas
   folding `cov` into `eff_cov` in `uint8_t` before blending shifted channel
   values by 1–3 LSBs (`199,100,52,64` vs `199,100,50,128`). On top of that,
   `m_clip_mask` rasterized every `clip()` call as an A8 MSAA mask instead of
   intersecting consecutive axis-aligned rect clips in continuous coordinates,
   turning `clip rect(0.5, 0.5, 4, 4)` into `0.25` corner coverage instead of
   `0.5`, and gradients sampled `(px, py)` instead of pixel centres `(px + 0.5,
   py + 0.5)`.

## Options measured and ruled out

- **Unnormalized radial circle distance (`0.5 + (r^2 - d^2) / (2 * (|x| + |y|))`):**
  Failed `144 / 216` edge pixels on `H circle r3` against Chromium 158. Replaced
  with the 2×2 finite-difference `fwidth(x^2 + y^2)` L1 coverage (`circle_quad_l1`),
  which cut `H circle r3` mismatches to `4 / 216` (1 LSB).
- **16-level (`q16`) quantization on rotated `quad_cov`:**
  Worsened `F rotated square` (`56` vs Chrome `52`), whereas continuous L1 edge
  coverage gave `53`; `q16` belongs only on axis-aligned `rect_cov` (`GrFillRectOp`)
  and 1-segment non-round strokes.
- **Shader-AA compositing on `fillRect` under a non-rect `m_clip_mask`:**
  Caused `6` `LOST` lines on `H clip triangle then fillRect` vs `main` (`213` vs
  `211`). Routing non-rect `m_clip_mask` back through MSAA `compose_source_over_with_coverage`
  recovered `0 LOST` across every probe.
- **Float32 `inv_sa` in `compose_shader_pixel`:**
  Evaluated `255 * (1 - 230/255 * 0.5)` to `139.99998` instead of `140.0`,
  flipping `197.5 -> 198` to `197` (`2 LOST` on `h`). Computing `inv_sa` in
  `double` fixed both lines immediately.

## Where the remaining 113 / 2,197 probe lines come from

Only 1–5 LSB quantization differences in unpremultiplied hardware 4× MSAA vs A8
mask blending (`36` `H clip triangle then fillRect`, `27` `H clip rect ... then
triangle`, `20` `H quadratic`, `20` `H triangle*`) plus 10 single-LSB
rounding points remain in `docs/probe-975/h.js`, with `0` regressions on any
line `main` passed.
