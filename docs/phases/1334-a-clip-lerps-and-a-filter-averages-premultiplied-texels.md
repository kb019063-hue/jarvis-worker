# A clip lerps, and a filter averages premultiplied texels

**Phase 1334** takes the remainder Phase 1092 named — its composite
operations were measured at full coverage, at two `globalAlpha` values, over
solid fills and 1:1 images; "other composite operations with antialiased
coverage, other `globalAlpha` values, gradients and patterns remain less
exhaustively tested" — and measures them against Chromium 158: 848 probe
cells over shape coverage at exactly half a pixel (rect and diagonal),
clip coverage at a quarter, a half and three quarters (rect and mask),
`globalAlpha` 0.1/0.25/0.9, gradients, patterns plain and magnified, and
`drawImage` scaled, nearest and bilinear. Before this phase 371 of the
probe's 1,215 pixels differed, several by the full range. Afterwards the
differences are a premultiplied unit or two, with three named exceptions
below. [`tests/suites/1334-canvas-coverage-clips-and-filtered-samples.cpp`](../../tests/suites/1334-canvas-coverage-clips-and-filtered-samples.cpp)
pins the 463 cells that agree byte for byte; suite 1092's 393 cells are
untouched and still pass.

Coverage has two forms in the browser, and the engine had one. **Shape
coverage scales the source** — premultiplied colour and alpha — before the
blend, for every operation. **Clip coverage lerps the destination toward
the blended result** afterwards, in premultiplied space. For `source-over`
and the blend modes the two forms are the same formula, which is why the
old fold-the-clip-into-the-source agreed there; for the Porter-Duff
operations they differ, and `copy`, `source-in`, `source-out`,
`destination-in`, `destination-out` and `destination-atop` under a
half-pixel clip were wrong by tens of channels. The clip share now travels
separately (`CanvasCompositePixelMetadata.clip_coverage`, a result Phase 975
already applied for `source-over` alone) and the compositor lerps by it.
Two operations are exceptions, both measured cell by cell:

- `clear` is the one operation shape coverage does not scale into the
  source: its result is the destination scaled by (1 − shape), then lerped
  by the clip — at a half-covered pixel the destination halves instead of
  erasing. The zeroing branch got every partial edge wrong.
- `copy` does not lerp at all. Under a rect clip it is the
  coverage-scaled source composited over the uncovered destination, the
  destination keeping (1−clip)(1−clip/2) under a translucent source and
  (1−clip)² under an opaque one (the browser's opaque-shader pipeline
  answers differently); under a rasterised mask clip it is
  s·clip + d·(1−clip)². All three forms were fitted over an
  alpha/coverage grid and hold to a unit or two.

The axis-aligned rect fill converted clip into shape wholesale — it
clamped the rect to a single-rect clip geometrically, so a clip edge became
a shape edge. For the six clip-sensitive operations it now leaves the
bounds alone and lets the per-pixel paths apply the clip share; `clear`
stays on the clamped path, where its coverage is the geometric
intersection, which is what the browser answers there.

**Filtering was straight.** Bilinear, box, bicubic and the mip levels — for
`drawImage` and for patterns — averaged the straight channels, so a
translucent red beside an opaque blue blended to their midpoint; the
browser averages premultiplied texels and divides back out. Every sampler
now accumulates premultiplied and returns through one
`filtered_color` helper; a 1:1 sample is still exact, and suites
382/626/701/752/764/779/885 pass unchanged (their texels are opaque or
unfiltered, where the two spaces coincide — which is also how the straight
average survived those phases: their own walks pinned it, and the
45016-cell toDataURL oracle is opaque throughout). Gradient stop
interpolation, by contrast, *is* straight in Chromium 158 — measured, and
left alone.

A fractional `drawImage` under an identity transform was snapped to whole
pixels (`round(dx)`, `round(dw)`), painting at x=3 and never at x=2 for a
2.5 offset. It now takes a fractional branch: edge pixels at the area the
destination rect covers, sampled at their centres; the integral scan is
unchanged bit for bit.

## Measurement

`tests/suites/1334-canvas-coverage-clips-and-filtered-samples.cpp` holds
the 463 byte-exact cells of the probe (fresh canvas per cell, Chromium
158's own answers). Worst straight-channel delta per probe section,
before → after: clip 255 → 2; clip-fit grid 200 → 8 (a premultiplied unit
at alpha 32); shape/diagonal coverage 255 → 4; scaled `drawImage` 80 → 5;
magnified pattern 53 → 6; fractional-offset `drawImage` (unpainted edge)
→ 2; filtering probes exact. `make suite` passes for 1092 (393 cells),
382, 626, 701, 752, 764, 779, 885, 280, 391, 954 and 975 unchanged.

Still open: the cells that remain are rounding in the browser's several
pipeline paths — a premultiplied unit at tiny alphas (the `globalAlpha`
sweep's 13 of 162 lines, gradient `source-out`/`copy` at alpha under 30),
the ±1 full-pixel answers of an antialiased fill (its float pipeline
against the integer one), and `clear`'s half-coverage alpha (127 here,
128 there: coverage as a byte against coverage as a float). Two sampling
positions are not modelled: a pattern at a clip edge, where Chromium
blends the neighbouring texel into the edge pixel and this engine samples
the pixel centre (its `source-over` and `multiply` cells there are exact);
and `drawImage` under a clip with `copy`, off by up to ~0.05 of a texel
where the same sampling under `source-over` is exact. Broader SVG filter
primitives remain unsupported, as the task row has always said. Phase
1092's own 245-in-1031 corpus is a different probe and still stands as
its measurement; this phase's 848 cells are the coverage/clip/filter
axes it did not reach.

Finding: `docs/findings/1334-coverage-was-folded-into-the-source-and-filtering-was-straight.md`.
Task: `docs/tasks/canvas-filter-exists-since-phase-406.md` (row 85).
