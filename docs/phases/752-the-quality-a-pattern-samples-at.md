# Phase 752 — the quality a pattern samples at, and its sheared scale

Task: row 58 of the Open tasks table, "Images are sampled bilinearly since
Phase 382, and the two properties that choose it exist" — the pattern-sampler
piece; the axis-aligned transformed `drawImage` half is #701's (Dunlin), and
rotation/shear there and the 64-pixel footprint bound here stay open.
Finding 752; agent Bittern.

## 1. What was wrong, in one probe

Filling an 8×8 canvas with a 2×2 white/black tile under `scale(4, 4)` drew
streaks: with smoothing on, device x = 2..16 answered the tile's black edge
column all the way across, where the repetition rule says tile pixel (0, 0)
— white — sits. With the pattern's own `setTransform(4, 0, 0, 4, 0, 0)` under
an identity CTM, the tile came out in nearest-neighbour blocks whatever the
quality, because nothing filtered it at all. The instrumented probe
(`fprintf` at `sample_at_device`, since removed) settled what the code's
comments disagreed about:

- a pattern is placed in **device space** — the rasterizer samples raw device
  points through the pattern's own transform, and the CTM shapes where a fill
  lands, never how big the tiles are (`rasterize_paths`'s own comment says
  `grad_inv_ctm` "must not be applied to it");
- yet the filter decision read a scale out of the **CTM's inverse** — a
  transform the tile is never placed by — and read it **inverted** besides:
  `scale(4, 4)` produced `pattern_scale = 0.25`, so *every* non-identity CTM
  switched filtering on for 1:1 tiles;
- the filtered stencil then **clamped** at the tile edge instead of reading
  the neighbour tile the repetition rule names, which is what turned
  "filtering" into the streak;
- the two fast paths hardcoded `scale = 1.0f`, so a tile magnified by its own
  `setTransform` — the only transform that actually magnifies it — was never
  filtered, and `imageSmoothingQuality` selected nothing anywhere in the
  pattern path. A sheared CTM additionally blurred through the longer axis
  norm the row complained of (1.41 for an area-1 shear).

## 2. The change

`src/render/Canvas2D.cpp`, declared in
`include/litebird/render/Canvas2D.hpp`:

- **The footprint comes from the transform that places the tile.**
  `sample_at_device` maps the point through `pattern->transform.inverse()` as
  before, and takes the footprint from the same inverse: one device pixel
  covers, in tile space, the parallelogram the inverse carries the unit axes
  to, and each axis's measure is that column's length — `hypot(inv.a, inv.b)`
  and `hypot(inv.c, inv.d)`. Exact per axis for an axis-aligned scale, exact
  for a rotation (unit columns, so a rotated tile is its own pixels and is
  not blurred), a bounded over-measure for a shear, whose footprint is a
  parallelogram no axis-aligned filter covers exactly. The CTM-derived
  `pattern_scale` block is deleted.
- **The quality chooses the filter, as it does for `drawImage`**: a 1:1
  footprint (both axes within 1e-3 of 1) is exact under every setting;
  `low` is bilinear; `medium` and `high` box-filter a downscale
  (`sample_box`, the area mean of the footprint, bounded at 64 tile pixels
  an axis the way #701 bounds `drawImage`'s walk); `high` bicubic-filters an
  upscale (`sample_bicubic`, Catmull-Rom over the 4×4 neighbourhood).
- **The stencil reads through `sample_at`**, which carries the repetition
  rule: a repeating axis takes the neighbour tile's pixel across an edge, a
  non-repeating one takes the edge. The old clamp is what streaked.
- **The fast paths sample pixel centres** (`px + 0.5`, `py + 0.5`), as the
  rasterizer always did — §4.12.5.1's half-pixel placement, which is what
  makes a 1:1 draw exact under a filtered path too. They could never filter
  before (the hardcoded scale), so the half-pixel difference between their
  sample points and the filtered samplers' assumption never showed; with
  filtering live it would have. The unfiltered branch is unchanged:
  `floor` of a centre is the pixel.

`tests/suites/382-image-smoothing.cpp` part 5 asserted the streak as
"magnified, the two settings differ: smoothing interpolates the tile edge" —
the interpolation it saw was the clamp stretching the edge column. The tile
under a scaled CTM is 1:1 and exact under both settings now; the part
asserts that equality, and names this phase's suite for the case where the
settings genuinely differ (a tile magnified by its own `setTransform`).

## 3. Verification

- `tests/suites/752-the-quality-a-pattern-samples-at.cpp`: the identity and
  scaled-CTM and sheared-CTM fills tile exactly and identically (the streak
  is gone); `setTransform(4)` at `low` blends, row for row
  `135,151,151,135,120,104,104,120` — the arithmetic is in the suite, and
  the row was cross-checked against an independent Python walk of the same
  bilinear-plus-wrap filter before it was pinned; nothing aliases (no 255, no
  0); the one-white-pixel tile at a third size answers its area share
  `255/9 → 28` at `medium` where `low` answers 0; a balanced 4×4 checkerboard
  at half size greys to 128 everywhere at `medium`; and a quarter-turned tile
  is exact (unit columns, no blur), its half-cell phase asserted.
- **Bite proof**: the fix stashed, the suite fails on the reverted tree at
  `scaled == expected_tile` — the streak — and passes restored.
- **Bite proof for the old suite**: `make -j2 test` failed on unmodified
  `main`'s part 5 assertion (`patRow(true, true) != patRow(false, true)`)
  before it was updated; the update is in this pull request.
- `make -j2 test`: **767 engine test suites passed**, cross-origin suite 114
  checks. Own suite under the sanitizer build: passes.
- Canvas pixel oracle: **`make render-conformance`'s toDataURL harness
  45016/45016 agree**; reftests and render-conformance stay at their recorded
  results (108/109, the one known failure; the reftest pairs are the triaged
  backlog of task row 2).
- `make conformance` 1973/1973, js-conformance 1154/1158, dom-conformance
  678/678, url-conformance 1188/1188, xml-conformance 1718/1718, wpt
  9570/9824 with 0 unlisted, diff-trees 1500/1500, diff-xml 3000/3000 —
  nothing outside the pattern path moved.
- No marked figure moved, so `make metrics` changed nothing; the suite count
  is the landing session's.

## 4. What is still open

- **A pattern's placement itself diverges from the browsers**: per HTML
  §4.12.5.1 a pattern fill is subject to the CTM — Chrome magnifies the tile
  with the fill's transform — while this engine tiles in device space and
  this phase only stopped the CTM from corrupting the sampling *within* that
  model. Making the tile follow the CTM is a separate task (it changes
  `fill_rect`'s fast paths, `rasterize_paths`'s sample mapping, and every
  pattern assertion that encodes device-space tiling).
- Footprints wider than the 64-tile-pixel bound on an axis clamp; the honest
  answer past the bound is a mip level, which the engine has not.
- `drawImage`'s rotation/shear path and its over-64 footprints are #701's
  remainders, recorded there.
- No browser-equivalence claim is made for any filtered value: the numbers
  are the filters' own arithmetic, cross-checked against an independent walk
  of the same arithmetic, not against Chrome's pixels.
