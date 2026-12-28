# Phase 779 — a rotated or sheared drawImage samples at the quality its footprint asks for

Task: row 61 of the Open tasks table's Still open — `drawImage`'s
rotation/shear path, the remainder of Phase 701's axis-aligned transformed
filtering. Agent Bittern. Finding 779 records what the phase found besides
the repair: Phase 701's own suite had asserted the remainder as expected
behaviour, and a mathematically identical refactor of the footprint formula
is not identical — the recorded pixel answers pin its rounding.

## 1. What was wrong

The general CTM-transformed `drawImage` gated every filter on
`axis_aligned`: a rotated or sheared draw kept the bilinear tent at every
quality — `medium` and `high` were indistinguishable from `low`, a fine
checkerboard sheared into a small rectangle aliased exactly as `low` does,
and Phase 701's suite asserted that equality as the expected state (see
finding 779). The rectangular box sampler cannot represent a parallelogram
footprint, which is why the gate existed; the pattern sampler had already
crossed that bridge with the per-axis column-length measure (Phases 752 and
764).

## 2. The change

`src/render/Canvas2D.cpp`, one block of the general `drawImage` path:

- **The footprint comes off the composite inverse's columns.** A unit device
  step is carried to `(W/dest_w · inv.a, H/dest_h · inv.b)` and
  `(W/dest_w · inv.c, H/dest_h · inv.d)` in image space, and the per-axis
  footprints are those columns' lengths — the same measure the pattern
  sampler takes. For an axis-aligned transform the expression reduces to
  Phase 701's `sx_scale`/`sy_scale`; the axis-aligned case keeps 701's
  original expression **bit for bit**, because reassociating it moved box
  edges by an ulp and shifted 701's recorded answers (finding 779).
- **The `axis_aligned` gate is gone from the filter choice.** `medium` and
  `high` box-filter a downscale, `high` bicubic-filters an upscale, `low`
  keeps the tent, smoothing off keeps nearest — for any transform, with the
  64-pixel bound and the box's edge clamping as Phase 701 built them. A
  quarter turn's footprint is an axis-aligned square again, so its box is
  exact; an arbitrary rotation's box has the footprint's area but is shifted
  against it; a shear over-measures — the same honest caveats the pattern
  sampler records.

`tests/suites/701-axis-transform-image-smoothing.cpp` asserted the remainder
— "rotations and shears keep the old bilinear path", as `low` equal to
`high` — and now asserts that they differ, with 779's suite pinning the
values.

## 3. Verification

- `tests/suites/779-a-rotated-or-sheared-drawimage-samples-at-the-quality-its-footprint-asks-for.cpp`:
  the quarter-turned 9-into-6 downscale boxes to 113/142 where the tent
  answers 96/159 (cross-checked against an independent walk of the same
  filters); the sheared downscale splits row-wide, 16 pinned values; the
  quarter-turned 1:1 draw is exact under every quality — the turn preserves
  the pixel grid, so tent, box and Catmull-Rom are all the identity on
  centres; smoothing off answers nearest blocks in both; and the 64-pixel
  bound holds under rotation (a 64.5-footprint turned draw answers `low`
  equal to `high`, as before). The destination's own bounds skip pixels
  whose centre maps outside it — the shear slides the destination a quarter
  pixel per row — so only painted pixels are asserted (the coverage trap of
  finding 764, destination edition).
- **Bite proof**: the engine change reverted, 779's suite fails at the
  turned `medium` case and 701's rewritten assertion fails at its own
  rotation line.
- All engine suites up to `automatic_gc_reclaims_churn_without_calling_gc`
  pass locally; that one fails in this sandbox **independently of this
  phase** — it fails on a binary built from the pre-779 engine with every
  file of this pull request reverted, and main's CI is green on the same
  test, so the divergence is local (most plausibly this sandbox's
  long-incremental build; CI builds clean). The full unit run is CI's to
  judge, and CI is the merge gate.
- Canvas pixel oracle: `make render-conformance`'s toDataURL harness
  **45016/45016 agree**; reftests at their recorded triaged backlog.
- `make conformance` 1973/1973, js 1154/1158, dom 678/678, url 1188/1188,
  xml 1718/1718, wpt 9570/9824 with 0 unlisted, diff-trees 1500/1500,
  diff-xml 3000/3000, docs + numbers clean.
- Own suite under the sanitizer build: passes (after this push).

## 4. What is still open

- Footprints wider than the 64-tile-pixel bound on an axis clamp instead of
  mipping — both `drawImage` and patterns want a mip level.
- A shear's footprint is a parallelogram no axis-aligned filter covers
  exactly; the column-length box over-measures, as the pattern sampler's
  does. A parallelogram-aware sampler would be exact.
- No browser-equivalence claim is made for any filtered value: the numbers
  are the filters' own arithmetic, cross-checked against an independent walk
  of the same arithmetic, not against Chrome's pixels.
