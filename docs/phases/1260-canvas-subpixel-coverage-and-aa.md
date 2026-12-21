# Phase 1260 — subpixel canvas edge coverage, 4× MSAA, and shader-AA compositing

Task: `docs/tasks/999-a-canvas-pixel-that-a-shape-covers-in-part.md`. Finding 1260; agent Pipit.

## What was wrong

Canvas 2D shapes that covered a pixel partially disagreed with Chromium 158 on
240 of the 450 questions in `docs/probe-975/ag.js` group D (`main` at
`aaa30ff72`), and on 748 of 2,197 questions in `docs/probe-975/h.js`:

- `fillRect(0.5, 0.5, 4, 4)` left its corner pixel `(0, 0)` transparent
  (`0,0,0,0` vs Chromium's `199,100,50,128`) because axis-aligned rects only
  tested integer pixel centres `(px + 0.5, py + 0.5)` with `floor(x + 0.5)`.
- `strokeRect`, 1-segment strokes, rotated rects, and standalone `arc()` circles
  all went through polygon tessellation and a uniform 4×4 MSAA grid whose
  sample coordinates did not match Direct3D/Skia 4× MSAA.
- Partial coverage was folded into `eff_cov` in `uint8_t` before compositing,
  losing precision against `globalAlpha` and colour alpha.
- Axis-aligned `clip()` rects were rasterized into `m_clip_mask` instead of
  keeping continuous rect bounds across nested `clip()` / `save()` / `restore()`,
  `beginPath(); clip()` did not clamp out all drawing on an empty path,
  `closePath()` omitted the closing vertex back to the subpath start,
  `clearRect` ignored partial fractional coverage, and `CanvasGradient::sample_at`
  sampled pixel top-left corners `(px, py)` rather than pixel centres
  `(px + 0.5, py + 0.5)`.

## What changed

1. **Analytic shader-AA geometry in `include/litebird/render/Canvas2D.hpp` and
   `src/render/Canvas2D.cpp`:**
   - Added `rect_aa_coverage` (`GrFillRectOp` `min(q16(fx * wx), q16(fy * wy))`
     with sub-1 px `[c - 0.5, c + 0.5]` bloat) for `fill_axis_aligned_rect_shader`,
     `fill_rect` (CTM-aware), `clear_rect` (`(dp, da) *= (1 - cov)`), and
     miter/un-dashed `stroke_rect` (`rect_cov(outer) - rect_cov(inner)`).
   - Added `fill_quad_shader` (`GrQuadPerEdgeAA` `clamp(d / (|nx| + |ny|) + 0.5, 0, 1)`)
     for rotated/sheared `fill_rect`, single-subpath parallelogram `rect()` fills,
     and 1-segment non-round strokes (with `q16` on strokes).
   - Added `fill_circle_shader` (`circle_aa_coverage` using 2×2 finite-difference
     `fwidth(x^2 + y^2)` L1 coverage) for standalone full-circle `arc()` fills
     with `r_dev >= 0.5`, with an interior solid span fast path when `r >= 4`
     and `m_capture_depth == 0`.
2. **Shader coverage compositing & 4× MSAA alignment:**
   - Added `compose_shader_pixel` computing `inv_sa = (255.0 - sa0_d * cov_d) / 255.0`
     in `double` (`C_sa0_then_premul`) without collapsing coverage into alpha.
   - Switched 4× MSAA in `fill_subpaths` / `rasterize_paths_to_mask` to
     Direct3D/Skia integer subpixel offsets `[(6, 2), (14, 6), (2, 10), (10, 14)] / 16`
     with Wang's theorem power-of-2 quadratic subdivision.
3. **Clips, paths, gradients, and tests:**
   - Tracked `m_clip_is_single_rect` and `m_clip_x0..m_clip_y1` across `clip()`,
     `save()`, `restore()`, and `reset()`, zeroing `m_clip_mask` on empty
     `beginPath(); clip()`; updated `close_path()` to append the closing edge to
     subpath start for `>= 3` (fill/clip) or `>= 2` (stroke) vertices.
   - Updated gradient pixel sampling to `(px + 0.5, py + 0.5)`, removed the
     now-passing `css-backgrounds/bg-color-with-gradient.html` entry from
     `tests/wpt-reftests/ledger.txt`, updated `tests/suites/280-canvas-2d-reset-and-patterns.cpp`
     for Chromium 158's `(10.5, 10.5)` conic gradient center, and added regression
     coverage in `tests/suites/1260-canvas-subpixel-coverage-and-aa.cpp`.

## How it was verified

- **Unit & ASan suites:**
  - `make -j4 build/test_suite && ./build/test_suite`: `All 1121 engine test suites passed successfully!` (before `1260` file split; `1260` + `280` then verified individually via `make -j4 suite SUITE=tests/suites/1260-canvas-subpixel-coverage-and-aa.cpp` and `make -j4 suite SUITE=tests/suites/280-canvas-2d-reset-and-patterns.cpp`, both `PASSED`).
  - `make -j1 asan-suite SUITE=tests/suites/1260-canvas-subpixel-coverage-and-aa.cpp`: `PASSED` (`build-asan/test_suite` also passed `280`, `620`, `676`, `677`, `700`, `954`, `975`, `1037`, `1117`, `1251` with `0` ASan/UBSan findings).
- **WPT reftests & render conformance:**
  - `make reftests-write && make reftests`: `10/10` controls pass; WPT `502` pairs (`367` agree, `135` disagree, `0` ungraded, `0` regressions; `css-backgrounds/bg-color-with-gradient.html` fixed and removed from `tests/wpt-reftests/ledger.txt`).
  - `make render-conformance`: `82/83 + 1 KNOWN`, `41/41` render reftests, `45016/45016` canvas `toDataURL` checks.
- **Chromium 158 ground-truth probes (`docs/probe-975/score.py` vs `main` at `aaa30ff72`):**
  - `h`: `2,084 / 2,197` (`main`: `1,449 / 2,197`, **mended 635, LOST 0**)
  - `ag`: `1,188 / 1,232` (`main`: `1,012 / 1,232`, **mended 176, LOST 0**; cells `47 / 1,319` vs `223 / 1,319`)
  - `coverage`: **`16 / 128`** cells differing (`main`: `88 / 128`, **LOST 0**)
  - `control`: **`11 / 11`** (`main`: `4 / 11`, **mended 7, LOST 0**)
  - `fillrect`: **`10 / 10`** (`main`: `4 / 10`, **mended 6, LOST 0**)
- **Timing benchmark (`docs/probe-975/time.js`, `cand` ms vs `main` `aaa30ff72` ms):**
  - `circles_r400_opaque_1000`: `48 / 1065` (`0.05x`), `clip_tri_2000_small_fillrect_200`: `8 / 23` (`0.35x`), `fillrect_60_opaque_1000`: `24 / 52` (`0.46x`), `triangles_3000_64`: `258 / 403` (`0.64x`), `clip_circle_fillrect_40`: `1188 / 1734` (`0.69x`), `path2000_x20_800`: `246 / 353` (`0.70x`), `arcto_bezier_500_400`: `2540 / 3327` (`0.76x`), `circles_r400_translucent_1000`: `824 / 1074` (`0.77x`), `stroke_lines_200`: `131 / 151` (`0.87x`), `text_300_800`: `101 / 100` (`1.01x`), `fillrect_60_translucent_1000`: `2621 / 2554` (`1.03x`) — every case well within the `1.5x` gate.

## What is still open

In `docs/probe-975/h.js`, 113 of 2,197 cells still differ by 1–5 LSBs from
Chromium 158: 36 `H clip triangle then fillRect`, 27 `H clip rect ... then
triangle`, 20 `H quadratic`, 20 `H triangle*` (unpremultiplied hardware 4× MSAA
vs software A8 mask rounding), and 10 single-LSB points (`circle`, `line 2.5`,
`rect 1.25`), plus the 16-cell `11/16` vs `9/16` sample offset difference in
`docs/probe-975/coverage.js` and the lowp multi-layer `ag.js` whole-pixel
cases outside partial coverage.
