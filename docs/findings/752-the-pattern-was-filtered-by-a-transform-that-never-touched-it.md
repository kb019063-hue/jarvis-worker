# Finding 752 — the pattern was filtered by a transform that never touched it

Status: **resolved for the pattern path**: the filter decision reads the
transform that actually magnifies the tile, the quality selects the filter,
the stencil honours the repetition rule, and the scaled-fill streak is gone.
The tile's *placement* still diverges from the browsers (device-space tiling)
— recorded as open in the phase. Phase 752,
`docs/phases/752-the-quality-a-pattern-samples-at.md`.

## The finding

`CanvasPattern::sample_at_device` decided whether to filter from a `scale`
its callers computed, and the callers computed it from the wrong matrix:
`rasterize_paths` took "the longer axis of the CTM's inverse" — the inverse
of a transform the tile is never placed by (a pattern tiles in device space;
its own `setTransform` is the only magnification) — and inverted its meaning
besides, so `scale(4, 4)` produced 0.25 and *every* non-identity CTM filtered
1:1 tiles. The two fast paths hardcoded `scale = 1.0f`, so the transform that
does magnify the tile filtered nothing. A filtered stencil clamped at the
tile edge instead of reading across into the neighbour tile, which is what
made the filter answer a stretched edge column where the repetition rule
names the next tile's pixels. `imageSmoothingQuality` reached `drawImage`
(Phase 626) but not the pattern path at all.

The observable faults, one probe each: a scaled fill streaked the tile's edge
column across half the fill; a `setTransform`-magnified tile drew nearest-
neighbour blocks whatever the quality; a sheared CTM blurred through the
longer axis norm the row named; `low`, `medium` and `high` were
indistinguishable in every pattern fill.

## Why nothing noticed

The streaks sat behind a comment that said the opposite of the code ("the
longer axis ... is the transform the path was already mapped through" — the
path was mapped through the CTM, the tile never was), and the one suite that
watched the area asserted the streak as a feature: Phase 382's part 5 held
that smoothing *changes* a magnified fill, which the streak delivered. It
took a pixel probe — fill a canvas, read it back, and print what the sampler
was actually asked — to see that the scale was fictional and inverted.

## The rule it breaks

None of the language's; and the canvas specification's only through the
placement divergence recorded as still open. Within the engine's model the
faults are engineering ones: the filter decision consulted a matrix that
cannot magnify the tile, inverted, and the stencil contradicted the
repetition rule the unfiltered path honours — the same tile answers two ways
a pixel apart depending on whether filtering is on.

## The fix

Phase 752, section 2: the footprint comes from the inverse of the pattern's
own transform, per axis as the column lengths — exact for scale and rotation,
per-axis exact for axis-aligned scales, bounded for shear; the 1:1 footprint
is exact under every quality; `medium`/`high` box-filter a downscale and
`high` bicubic-filters an upscale; stencils read through `sample_at`, which
carries the repetition rule; the fast paths sample pixel centres as the
rasterizer always did. Phase 382's part 5 now asserts the exactness it used
to assert against.

## What it still costs

Footprints past 64 tile pixels on an axis clamp instead of mipping. And the
filtered values are the filters' own arithmetic — cross-checked against an
independent walk of the same arithmetic, not against a browser's pixels. The
placement divergence this finding recorded as open — the tile not following
the CTM — is closed by Phase 764
(`docs/phases/764-a-patterns-tile-follows-the-ctm.md`).
