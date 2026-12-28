# Coverage was folded into the source, and filtering was straight

**Finding 1334:** under every coverage form Phase 1092 did not measure, the
compositor had the wrong shape — not wrong constants, the wrong formula —
and the image filters averaged straight channels where the browser
averages premultiplied ones.

The engine carried one coverage quantity. `set_pixel_safe` multiplied
shape and clip together into `eff_cov`, and `composite_pixel_at` scaled
the source alpha by it (rounding to a byte at `globalAlpha` 1). That is
Chromium's *shape* coverage. Its *clip* coverage lerps the destination
toward the blend result afterwards — for `source-over` Phase 975 already
implemented exactly that (`compose_source_over_with_coverage`), and for
the blend modes the two forms coincide algebraically, so the fold was
invisible there. For the Porter-Duff operations it is simply a different
answer: `destination-in` under a half-pixel clip is the destination at
three-quarter alpha in Chromium (the lerp), was at quarter alpha here
(the fold: 32 where the browser prints 96). `clear` was worst: the blend
ignores its source, so folding erased the destination at every partial
edge, where Chromium scales it by the uncovered share.

`copy` fitted neither form. Over a rect clip the result is the scaled
source over the uncovered destination — with the destination keeping
(1−clip)(1−clip/2) for a translucent source and (1−clip)² for an opaque
one, a step between the two that only an opacity-specialised pipeline
explains; over a mask clip it is s·clip + d·(1−clip)². Each form was
pinned by an (alpha × destination-alpha × coverage) grid against
Chromium 158 before it was believed: the rect-clip alpha curve at
destination alpha 255 runs 112, 128, 144, 160, 176, 192, 208 for source
alphas 32…224 and then *drops* to 192 at 255, which no single formula
produces and the two-form rule reproduces to a unit.

The rect fill hid the clip a second way: `fill_axis_aligned_rect_shader`
intersected the rect with a single-rect clip before rasterising, turning
clip coverage into shape coverage at the edges. That is correct area and
wrong form, and it is also why `clear` is the one operation left on the
clamped path: its coverage is the geometric intersection (a pixel the
shape and clip halves do not overlap is untouched), which the clamp
computes exactly and a shape×clip product does not.

The filters told the same story in the other direction. A 2×1 image
(translucent red, opaque blue) upscaled 3× answered (86,0,169) in Chromium
and (169,0,86) here — the two channels swapped, because premultiplied
averaging divides out by the filtered alpha and straight averaging does
not. Alpha matched everywhere (same weights); colour was the straight
midpoint. Suites 382–885 had pinned the straight answers with independent
walks of their own filters, and the toDataURL oracle is opaque, so nothing
had contradicted it until a translucent texel was filtered beside an
opaque one. `drawImage` at a fractional offset was snapped instead:
`round(2.5)` painted x=3 and skipped x=2 entirely.

Suite: `tests/suites/1334-canvas-coverage-clips-and-filtered-samples.cpp`
(463 byte-exact cells of the 848-cell probe). Phase:
`docs/phases/1334-a-clip-lerps-and-a-filter-averages-premultiplied-texels.md`.
