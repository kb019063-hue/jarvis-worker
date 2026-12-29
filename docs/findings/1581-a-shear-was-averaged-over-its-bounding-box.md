# Finding 1581 — a shear was averaged over its bounding box

- **Severity**: Medium — transformed canvas images could have the wrong colour under `medium` and `high` smoothing.
- **Status**: Resolved for sheared footprints in Phase 1581; no browser-equivalence claim is made for filtered values.
- **Affected Files**: `src/render/Canvas2D.cpp`, `include/litebird/render/Canvas2D.hpp`, `tests/suites/1581-parallelogram-aware-box-sampling.cpp`, `tests/suites/779-a-rotated-or-sheared-drawimage-samples-at-the-quality-its-footprint-asks-for.cpp`

## Problem

The inverse placement already described a device pixel's source footprint as
a parallelogram. The box sampler discarded its orientation and used the two
column lengths as an axis-aligned width and height. Under shear that includes
texels outside the footprint and misses the correct area mixture. The same
mistake existed in transformed `drawImage` and in `CanvasPattern`, including
when the footprint had moved to a mip level.

## Root cause and fix

1. Clip the footprint parallelogram to each candidate texel and accumulate
   colour by the exact intersection area, using premultiplied channels as the
   existing box walk does.
2. Apply that walk to non-orthogonal footprint columns in both canvas paths,
   preserving the existing source clamp and pattern repetition rules.
3. Scale the footprint columns into the selected mip level and share the
   existing mip construction. Do not alter nearest, low-quality bilinear,
   bicubic, axis-aligned, or pure-rotation paths.
4. Replace the old shear pins with independently calculated area-weighted
   expectations and add focused pattern, image, mip, and edge controls.

## Verification

- `make -j2 suite SUITE=tests/suites/1581-parallelogram-aware-box-sampling.cpp` — passed.
- Phase 779, 752, 764, 885 and 701 focused suites — passed.
- `make -j1 test` — **1350/1350 engine suites**, **114/114 cross-origin checks**.
- `make render-conformance` — **95/95**, **41/41**, **5/5**, and **45016/45016** checks passed.
- HTML **1973/1973**, DOM **678/678**, URL **1188/1188**, XML **1718/1718**, and four **1500/1500** diff-tree comparisons passed. JS conformance is **1202/1203** with the existing `iteration.dat` failure; WPT is **19685/20800** with **0 unlisted failures**.
- `make diff-xml` with a temporary `lxml` environment — **4000 documents, 0 DIFFER**, and **3000/3000 round trips**.
- The focused `asan-suite` attempt on `0dada73` was killed during the sanitizer engine build (`cc1plus`, sandbox limit), before the suite ran; no sanitizer result is claimed.
- `check_suites.py`, `check_docs.py --base origin/main`, and `check_numbers.py` — zero failures.
- Independent polygon/area calculations matched the new expectations, including the 2.25-source-pixel Phase 779 footprint and the repeating versus clamped large-footprint controls.

## Remaining limits

Pure rotations keep their previous box approximation. This finding does not
assert browser-equivalence for filtered values or for placement beyond the
specification's structure.
