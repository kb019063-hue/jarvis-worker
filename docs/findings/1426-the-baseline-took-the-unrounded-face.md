# Finding 1426 — the baseline took the unrounded face

## What was asked

Task 1386's note ended with a clause it called "a row of its own": a text
baseline in a `20px/24px` line is 18 in this engine and 19 in Chromium 158.
Phase 1426 takes that clause.

## What the numbers said

The baseline of a line is the face's ascent plus half the leading. The engine
used the ascent and descent of the font file as they are; Chromium uses them
rounded to whole pixels, so the leading is taken from whole numbers.

The engine's own baselines are reproduced exactly by `floor(s·A + (lh − s·(A+D))/2)`
with the `hhea` ascent and descent of DejaVu Sans Mono (A = 1901/2048,
D = 483/2048), on all 142 cases. Rounding `s·A` and `s·D` before the leading is
taken gives Chromium's answer on all 142; the engine's own formula gives it on
100. The rule that agrees with every case is the rounded one, and no variant of
rounding only one of the two (`floor`, `ceil` or `round` of the ascent with the
descent rounded, or the other way) agreed on all of them.

## What it cost

One function, `FontRenderer::css_baseline_offset`, which layout and the painter
both call, so their agreement is kept. No other formula changed. The full suite
(1237 engine suites) passed without a change to any of them.

Phase 1422 landed the same rounding on `main` first (`std::lround` of the two
values, the same formula). When this phase was rebased onto `main`, its own
change to that function was dropped in favour of Phase 1422's, so the finding
stands as the measurement and the suite, not as the code change.

## What it did not fix

The line box's own height for a line shorter than its strut's content area
(`20px/10px`), which is the row #1422 claims. The picture on `middle` and
`text-bottom`, which is #1425's.
