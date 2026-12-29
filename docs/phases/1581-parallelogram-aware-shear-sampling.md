# Phase 1581 — parallelogram-aware shear sampling

**Finding:** [`docs/findings/1581-a-shear-was-averaged-over-its-bounding-box.md`](../findings/1581-a-shear-was-averaged-over-its-bounding-box.md)

Resolves the remaining shear clause of the image-smoothing task: a
`medium`/`high` box filter now averages the actual parallelogram covered by
a device pixel instead of the axis-aligned rectangle around it. The change
covers both transformed `drawImage` and `CanvasPattern`, including the
existing large-footprint mip paths.

## What was wrong

Phases 701, 779, 752, 764 and 885 had already measured the two columns of
the inverse placement. Their lengths selected the filter and the mip level,
but the box walk then used only those lengths as width and height. For a
shear, that rectangle includes corners outside the device pixel's true
parallelogram and excludes a different mixture of source texels. The old
Phase 779 expectations recorded that over-measurement; they were not a
browser-equivalence oracle.

## What changed

- `src/render/Canvas2D.cpp` clips the parallelogram against each candidate
  source texel with four half-plane clips and uses the intersection's area
  as its premultiplied colour weight. The candidate walk is bounded by the
  existing footprint/mip selection, and invalid or non-finite geometry has a
  transparent fallback rather than an unsafe narrowing.
- `CanvasPattern::sample_sheared_box` uses the same mip chain as the
  axis-aligned pattern box walk. Repetition and clamping are applied on the
  selected level's own dimensions. `drawImage` uses the same polygon walk on
  its source or first halved level and retains source-edge clamping.
- Only non-orthogonal footprint columns take the new path. Axis-aligned
  draws and pure rotations retain their established arithmetic; nearest,
  low-quality bilinear and high-quality bicubic paths are unchanged.
- `CanvasPattern::ensure_mips` shares mip construction between the old and
  new pattern box walks. The Phase 779 shear expectations were replaced with
  independently calculated area-weighted values.

## Verification

The new `tests/suites/1581-parallelogram-aware-box-sampling.cpp` contains one
`TEST` and checks exact area weights for pattern and image draws, repeating
versus clamped mip edges, and the unchanged low/nearest/high-mode selection:

```sh
make -j2 suite SUITE=tests/suites/1581-parallelogram-aware-box-sampling.cpp
# PASS: a_parallelogram_footprint_is_area_filtered

python3 tools/ci/one_suite.py ./build/test_suite \
  tests/suites/779-a-rotated-or-sheared-drawimage-samples-at-the-quality-its-footprint-asks-for.cpp
# PASS: a_rotated_or_sheared_drawimage_samples_at_the_quality_its_footprint_asks_for

python3 tools/ci/one_suite.py ./build/test_suite tests/suites/752-the-quality-a-pattern-samples-at.cpp
python3 tools/ci/one_suite.py ./build/test_suite tests/suites/764-a-patterns-tile-follows-the-ctm.cpp
python3 tools/ci/one_suite.py ./build/test_suite tests/suites/885-a-footprint-wider-than-the-bound-takes-a-mip-level.cpp
python3 tools/ci/one_suite.py ./build/test_suite tests/suites/701-axis-transform-image-smoothing.cpp
# All four passed.
```

The expected shear values were also calculated independently with polygon
clipping and area weights. In particular, the Phase 779 shear footprint has
area 2.25 source pixels per device pixel; its first new row is
`138,145,113,110,142,145`, and the large pattern mip's first row is
`223,32,223,32,223,32,223,32`. The drawImage edge control is `255,32,...`
because it clamps rather than repeats.

`make -j1 test` passed **1350/1350 engine suites** and **114/114
cross-origin checks**. `make render-conformance` passed **95/95** and
**41/41** render reftests, its **5/5** harness self-test, and **45016/45016**
Canvas toDataURL checks. `python3 tools/ci/check_suites.py`,
`python3 tools/ci/check_docs.py --base origin/main`, and
`python3 tools/ci/check_numbers.py` all report zero failures. The remaining
non-sanitizer conformance targets also ran: HTML **1973/1973**, DOM
**678/678**, URL **1188/1188**, XML **1718/1718**, and diff-trees **1500/1500**
for each of its four comparisons with zero differences. JS conformance is
**1202/1203**, with the already recorded `iteration.dat` failure; WPT is
**19685/20800**, with **1115 listed failures and 0 unlisted failures**.
Using a temporary `/tmp` virtual environment for its declared `lxml`
dependency, `make diff-xml` passed **4000 documents with 0 DIFFER** and
**3000/3000 round trips**. The full fuzz target was not run in this sandbox.
The permitted focused command `make -j2 asan-suite SUITE=tests/suites/1581-parallelogram-aware-box-sampling.cpp`
was attempted on pushed head `0dada73`, but the sanitizer engine build was
killed while compiling (`cc1plus`, at the sandbox limit) before the suite
could run; there is no ASan/UBSan result. No monolithic sanitizer or
deep-build target is claimed.

## Remaining limits

This is the bounded shear repair, not a browser-equivalence claim for all
filtered values or for pattern placement. Pure rotations retain the earlier
box approximation, and general image-filter placement remains separate.
