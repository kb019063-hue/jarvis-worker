# Compose in premultiplied space

**Phase 1092** fixes the row-89 task: twelve of the sixteen composite
operations of a canvas did not paint what the browser paints, eight of them
painting as `source-over`, three painting straight-colour arithmetic of their
own, and `destination-over` one off in one channel. The ten blend modes the
task did not ask were wrong the same way, and `source-over` itself was one
off in one channel over an opaque destination (`136,81,58` where Chromium 158
prints `136,81,57`), because the old path composed in floats over a
straight-colour store and rounded once at the end, while the browser
quantizes its source to bytes first.

`set_pixel_safe` had a ladder of if-statements, one per operation it knew,
each writing `stored_pixel(...)` — a straight colour canonicalised through a
premultiplied round trip. The store is straight, but the browser's canvas is
a premultiplied Skia surface: the blend runs on premultiplied bytes and
`getImageData` divides back out. The ladder has been replaced by one
compositor, `compose_pixel`, that follows that pipeline where the formulas
live. The source premultiplies the way Skia's color pipeline premultiplies —
color4f times color4f alpha, with the fill's alpha first quantized to the
8-bit `SkColor` the paint holds — and is quantized to bytes for the stages
that take bytes; the destination comes back out of the straight store into
premultiplied bytes (the round trip is lossless for every premultiplied pair,
which was checked for all 65,025 of them); the blend is Skia's stages, and
the result returns to the store through the same division `getImageData`
does.

Two pipeline namespaces, as in `SkRasterPipeline_opts.h`: integer stages
with `div255` — the fast `(v+255)>>8` form where the x86 lowp stage uses it,
the accurate form where the Porter-Duff stages do — for `clear`, `copy`,
`source-over`, the four `source-*`/`destination-*` pairs, `xor`, `lighter`,
`multiply`, `screen`, `overlay`, `darken`, `lighten`, `difference`,
`exclusion` and `hard-light`; and float stages for `color-dodge`,
`color-burn`, `soft-light`, `hue`, `saturation`, `color` and `luminosity`,
which have no lowp stage, so one of those seven runs the whole blit in
floats. The nonseparable four keep Skia's skeleton — `set_sat` then
`set_lum` then `clip_color` then the premultiplied compose — and the store
rounds half to even, the way `_mm_cvtps_epi32` does.

The four operations that were right (`copy`, `source-in`,
`destination-out`, and `destination-over` in the empty scenario) are right
in the new path too: the compositor reproduces their cells exactly, which is
part of the 81.

## Measurement

`tests/suites/1092-twelve-of-the-sixteen-composite-operations.cpp` holds the
engine to all 81 cells — 27 operations times the task's three scenarios —
with the expected bytes taken from Chromium 158 itself:

```
make suite SUITE=twelve_of_the_sixteen_composite_operations
...
one_suite: 1 suite(s) passed, each alone: twelve_of_the_sixteen_composite_operations
```

The 81 expected values are that browser's answers, probed on this machine
with the pinned reference environment (`@sparticuz/chromium` 158.0.0, run
headless twice with identical output, and again with a fresh canvas per
cell): a 4 by 4 canvas, the scenario's base fill, the operation, the
scenario's second fill, `getImageData(1, 1, 1, 1)`. Before this phase the
engine differed on 65 of the 81; the probe re-run against the new build
prints byte for byte what Chromium prints, and the suite prints the same 81
cells back.

The PR return exposed eleven additional `globalAlpha = 0.5` pixels, including
`drawImage` sources, which that fill/fill recipe did not cover. Those eleven,
plus the separate source-over magenta `drawImage` cell that regressed in the
first repair (`248,17,143,176`), remain explicit cases in the suite. The
suite now also pins 312 Chromium 158 pixels: all 26 composite operations,
`globalAlpha` 0.3 and 0.7, three destination/source pairs, and both fill and
`drawImage` sources. An earlier exploratory 15,601-cell return matrix counted
1,091 differences at the PR head and 1,049 after the first repair (42 fixed,
none of the earlier matches lost); the integrated-candidate probe results
below are the refreshed measurements for this repair.

An earlier combined-tree validation passed all 1,001 engine suites and the
114 cross-origin checks; HTML conformance 1,973/1,973, JS 1,154/1,158, DOM
678/678, URL 1,188/1,188, XML 1,718/1,718, and WPT 9,570/9,824 with the 254
remaining failures listed; the four 1,500-case tree differentials with zero
differences; `make diff-xml` with zero differences and 3,000/3,000 round
trips; `make asan-fuzz` clean (2,400 media cases among them). `make -j2
asan-suite SUITE=twelve_of_the_sixteen_composite_operations` passed, as did
`tools/ci/check_suites.py` and
`python3 tools/ci/check_docs.py --base origin/main`.

## Integrated PR candidate recheck

The refreshed CO probe against Chromium 158 has 245 differences in 1,031
rows; baseline `284f44a39cac88296fa0a630b9c54cddb4c52b18` had 696, so 451
rows were mended and none of its matches were lost. The fractional-alpha GA
probe has zero differences in 312 rows; baseline had 233. Its 312 cases cover
each of the 26 operations at `globalAlpha` 0.3 and 0.7, for three
source/destination pairs, with both `fillRect` and `drawImage` sources.

The updated integrated candidate passed all 1,075 engine test suites and
114 cross-origin checks. The five compositor-adjacent regressions also pass:
`975-two-translucent-layers-composite-in-premultiplied-space`,
`1092-twelve-of-the-sixteen-composite-operations`,
`954-a-canvas-pixel-is-stored-premultiplied`,
`280-canvas-2d-reset-and-patterns`, and `391-canvas-shadows`.

Timing uses the median of three runs of each binary, pinned to one CPU; values
are milliseconds, with candidate/main ratios:

| Workload | Main | Candidate | Ratio |
| :--- | ---: | ---: | ---: |
| Opaque fill | 12 | 7 | 0.583x |
| Half-alpha source-over fill | 259 | 147 | 0.568x |
| Destination-over fill | 161 | 166 | 1.031x |
| Multiply fill | 203 | 157 | 0.773x |
| Lighter fill | 156 | 151 | 0.968x |
| Copy fill | 121 | 141 | 1.165x |
| Hue fill | 259 | 245 | 0.946x |
| Small source-in composition | 9 | 4 | 0.444x |
| `drawImage` source-over | 410 | 319 | 0.778x |
| `drawImage` XOR | 420 | 316 | 0.752x |
| Circles | 225 | 152 | 0.676x |
| `fillText` | 261 | 234 | 0.897x |
| `clearRect` + small fill (2,000 repetitions) | 118 | 121 | 1.025x |

Every reported timing row is below 1.5x main. The longer `clearRect` row uses
2,000 repetitions to keep millisecond-resolution noise from dominating it.

Still open: the 312-cell fractional-alpha matrix uses two `globalAlpha`
values and full-coverage solid-colour fills or images; it does not exhaust
alpha values, coverage or source types. The coverage-aware `source-over` path
now carries shape and clip coverage separately through the blend, and the
975 regression pins translucent antialiased edges. The broader CO comparison
still has 245 differences in 1,031 rows, however, so this is not a claim of
complete agreement for every operation and drawing path. Other composite
operations with antialiased coverage, other `globalAlpha` values, gradients
and patterns remain less exhaustively tested and can still differ from
Chromium. The store keeps straight bytes through `putImageData` and
`clearRect` as they were; this phase changed only how a drawn pixel is
composed.

Finding: `docs/findings/1092-composite-operations-were-not-premultiplied.md`.
Task: `docs/tasks/980-twelve-of-the-sixteen-composite-operations-of-a-canvas.md`.
