# Phase 1068: CanvasPattern objects have their interface

## What was wrong

Roadmap Wave 1's Canvas 2D completion exposed pattern factory results as plain
objects, with a captured own `setTransform` closure. `CanvasPattern` was
undefined. There was no shared prototype method or actual-receiver checking,
and the old nonstandard six-number method did not accept DOMMatrix2DInit.
Baseline is `f5b9dbd3c415947c50e886871badd756f3a47916`.

## What changed

Engine/suite source `ef8920bf` installs the nonconstructible realm-local
interface, prototype/tag/method descriptors, intrinsic nonserializable host
state, and a shared receiver-checked method using the existing native pattern
payload. Window, documentless globals and classic/module-worker `self` expose
it. Matrix dictionaries read/convert members in WebIDL order, validate aliases,
and commit only after conversion. Unrestricted doubles saturate at the float
renderer boundary; NaN narrows to zero after unrestricted alias validation. Source/repetition factory behavior is unchanged.

A bounded pattern-nearest-sampling repair is necessary: wrap floating tile
coordinates before narrowing to integer texels, avoiding out-of-range casts.
A repeated axis that overflows through finite inverse coefficients stays on
its seam without discarding the other finite axis. NaN inverse matrices
produce transparent samples. A zero-determinant pattern is transparent instead
of falling through the general inverse identity fallback. Filtering, mip
selection, compositing, general matrix inversion and non-repeating edge
behavior are otherwise unchanged.

The initial native regression genuinely failed on the missing constructor,
then passed. Expanded coverage includes shape/brands, all repetitions,
read/conversion ordering, exceptions/atomicity, aliases, scalar limits,
negative-infinite/overflow/NaN samples, native pixels, HTML/offscreen saved-paint
identity, clone/transfer refusal, GC ownership/release and real classic/module
worker exposure. Five historical native sampling suites now pass the same
six components through DOMMatrix2DInit rather than the nonstandard overload;
every geometry/pixel assertion is unchanged.

## The rejected cuts and the accepted tie judgment

The first 188-line probe joined pixel rows into strings. Its initial
**107 mended, zero LOST** result was insufficient: a finer committed
1531-line page found **36 LOST** individual pixels despite wrong joined rows
on main. Twenty-four were actual repeat-seam/overflow errors, now repaired.
The native suite now guards those edge samples.

The remaining **12 Chromium disagreements** are exactly equidistant
nearest-neighbour choices under shear `{c:1}`:
`matrix/{0,1,2}/10/pixel/{11,12,13,14}` in `1068-matrix-pixels.js`.
The repaired page retains 12 LOST under strict browser grading.

A further **2296-line four-colour** page (committed as
`1068-four-color-pixels.{html,js}`) found another **192 real regressions**
hidden by the first tile's vertically constant colours. NaN off-diagonal and
translation scalars must narrow to zero; a NaN diagonal then makes a zero-area
pattern, not the identity fallback. Those are repaired in `ef8920bf` and
native-guarded. The stronger page has **1098 mended, 12 LOST**; its 48 exact
ties all pass `check_1068_nearest.py --primary-quad build/TRIAL/probe.lot`.

Lander accepted the standards case in comment 7663581200, after his own
Fraction-generated 62-transform page (see the return section below). The
approved pattern is **`^matrix/[012]/10/pixel/`**, all 48 exact ties in either
direction (not only the 12 current disagreements), on `1068-matrix-pixels`;
its other **1483 lines remain strict**. The four-colour page retains the same
tie IDs; its other **2248 lines remain strict**. Neither page counts ties as
improvements or losses. This is Lander's decision, not an agent self-waiver.

Independent proof: `1068-nearest-twins.{html,js}` and
`check_1068_nearest.py`. For shear `[1 1 0; 0 1 0]`, exact rational inverse
coordinates at device centres are `(x-y,y+1/2)`. The first coordinate is
exactly halfway between adjacent texel centres. The Python verifier uses
Fractions, not Litebird's renderer: a tie allows only those two nearest
texels; any off-boundary lookup allows exactly one. Chromium twins displaced
by +/-1/8 texel and the candidate each pass **128 unique samples +64 exact
ties**; every unique off-boundary sample agrees exactly. This is not an error
tolerance or a waiver for arbitrary colours. Reproduce:

```sh
WATCH_SANDBOX="$PWD" WATCH_STATE="$PWD/build/1068-watch" bash tools/watch/chrome.sh tests/canvas/1068-nearest-twins.html tests/canvas/1068-nearest-twins.js > build/1068-twins.chrome
build/litebird --run-script tests/canvas/1068-nearest-twins.js tests/canvas/1068-nearest-twins.html > build/1068-twins.candidate
python3 tests/canvas/check_1068_nearest.py build/1068-twins.chrome build/1068-twins.candidate
```

## Independent scripts and real PNG

On source `ef8920bf`, the own script scores **73/188 main, 185/188 candidate;
112 mended, zero LOST**. The smoothing cross-product asks each pixel
independently for low/medium/high: **4591 lines, 2382 mended, zero LOST**.
The actual whole 800x600 PNG is **464640/480000 main, 480000/480000 candidate**:
15360 mended pixels, zero LOST, tolerance zero. These are pixels of one page,
not 15360 independent tests. The last two opaque control rows remain
byte-identical to main and Chromium. Reproduce:

```sh
make -j2 all
make -j2 suite SUITE=tests/suites/1068-canvas-patterns-have-their-interface.cpp
python3 -m pip install --target build/1068-python-deps Pillow==12.0.0 lxml
PYTHONPATH=build/1068-python-deps python3 tests/canvas/check_1068.py --main build/1068-main --candidate build/litebird
# Copy each .html/.js fixture to an ignored trial directory, then:
mkdir -p build/1068-watch/pm
ln -sf "$PWD/build/1068-main" build/1068-watch/pm/litebird
WATCH_SANDBOX="$PWD" WATCH_STATE="$PWD/build/1068-watch" TRY_LOT="$PWD/build/litebird" bash tools/watch/try.sh build/TRIAL/STEM
```

## Prior-cut broader acceptance (historical)

Engine/suite source `ef8920bf`: canonical pushed focused ASan/UBSan own suite
passes with no report (`build/1068-final-asan.log`). The final full native run passes
**979 suites +114 cross-origin checks**. Eight broad targets pass without
floor/expectation changes: HTML 1973/1973; JS 1154/1158 (everyday 90/90); DOM
678/678 (everyday 68/68); URL 1188/1188; XML 1718/1718; WPT 9570/9824 with
254 listed failures and zero unlisted; four 1500-page corrected parse5 tree
differentials with zero differences; XML 4000-document differential and
3000-tree round trips with zero differences.

Strict surrounding pixels: **78+41 pages, zero different, zero errors,
tolerance zero**. Independent surrounding-DOM jsdom controls remain **80/80
on both binaries**. Exact old browser/main/candidate controls all hold:

| Page | Lines | Mended | LOST |
| --- | ---: | ---: | ---: |
| `1043-restore-controls` | 385 | 4 | 0 |
| `1043-receiver-edges` | 169 | 0 | 0 |
| `1043-restored-paint` | 369 | 0 | 0 |
| `1054-html-receivers` | 169 | 0 | 0 |
| `1054-prototype-controls` | 4 | 0 | 0 |
| `1037-gradient` (interface/clone) | 505 | 0 | 0 |
| `1001-canvas-owner` | 134 | 0 | 0 |

Logs: `build/1068-{test,conformance,js-conformance,dom-conformance,
url-conformance,xml-conformance,wpt,diff-trees,diff-xml,strict,strict-body,
jsdom-main,jsdom-candidate}.log`, `build/1068-control-*.log`, aggregate
`build/1068-final-accept.log`. Reproduce sequentially after the focused suite:

```sh
make -j2 asan-suite SUITE=tests/suites/1068-canvas-patterns-have-their-interface.cpp
export PYTHONPATH="$PWD/build/1068-python-deps"
for target in test conformance js-conformance dom-conformance url-conformance xml-conformance wpt diff-trees diff-xml; do make -j2 "$target" || break; done
make diff-render BEFORE=build/1068-main AFTER=build/litebird
make diff-render BEFORE=build/1068-main AFTER=build/litebird DIFF_RENDER_ARGS='--suite tests/render/body-origin.json'
# jsdom@31.0.0 in build/jsdom; repeat with each binary:
python3 tools/conformance/compare_with_jsdom.py --binary build/litebird tests/canvas/1068-cost.html tests/canvas/1001-owner-dom-control.js
```

## Prior-cut fuzz and costs (historical, returned for raster time)

Exclusive `PYTHONPATH=build/1068-python-deps make fuzz` passes all seven lanes
on source `ef8920bf`: 400 parser mutations, 400 pipeline runs, 1927 XML
round-trip documents plus 600 mutations, 2400 media cases, 5009 colour inputs,
Brotli 53 valid/49 capped/6 invalid/2000 mutation inputs, and network 57
curated+150 mutations with 4/4 planted controls caught. Zero findings/crashes
(`build/1068-final-fuzz.log`). Nothing else ran beside fuzz or the following timings.

Nine interleaved measured rounds after warmup, identical main-copy control
(`build/1068-final-cost.log`; candidate engine `ef8920bf`). The archived
main binary was rebuilt from then-current `origin/main`, not necessarily the
original branch-base tree `f5b9dbd`; its exact source commit was not retained.
Do not treat these as same-source microbenchmarks. Binary SHA-256 identifies
the reproducible local comparison: main/copy
`d0df4029414af3363c29568b15047be51b7df6c2ee1bb81a99debde354dcaf4f`,
candidate `0119e96ad91acd0bc3663866d4acfe52c8676525e85c1041f0dfc109d437830b`.
The comparisons are:

| Workload | Main | Main copy | Candidate | Candidate vs main |
| --- | ---: | ---: | ---: | ---: |
| 8000 pattern creations | 0.058006 s | 0.057837 s | 0.048663 s | -16.11% |
| 40000 matrix-dictionary/reset pairs | 0.059625 s | 0.059705 s | 0.081963 s | +37.46% |
| 200 nearest-pattern 64x64 fills | 0.055153 s | 0.054660 s | 0.081291 s | +47.39% |

All peak-RSS medians are **34460 KiB**. Copy drift is -0.29%/+0.13%/-0.89%.
Removing per-pattern captured functions reduces creation cost in this fixture.
The dictionary workload now performs real conversion/update rather than main's
no-op; it costs about **0.558 microseconds per pair** more, not like-for-like
work. The safe floating wrap has a real raster cost: about **31.9 ns/pixel**
above main over 819200 pixels. This is a correctness improvement with measured
overhead, not a general renderer speedup. Tiny bitmaps and bounded batches
with `gc()` keep allocation bounded. The driver verifies identical main-copy
hashes, records all three SHA-256 hashes and prints every raw measurement.

```sh
# Run alone after all other processes have exited:
python3 tests/canvas/cost_1068.py --main build/1068-main --candidate build/litebird
```

These costs belonged to the returned cut and are not current acceptance:
Lander accepted the ties but rejected ordinary nearest-fill overhead. The
exact independent nearest verifier rejects a deliberately substituted green
texel. See the new measurements in the landing-return section.

## Still open

Other interface-task members, source/repetition factory conversions, missing
offscreen `createPattern`, other singular/noninvertible sampling, non-repeating edge
sampling and general context matrix/mirror/setter semantics remain open. This
is not a general rasterization or matrix-inversion repair. The task is not
closed. Only a landing session merges; after handoff the agent waits through
active-watch feedback and handles returns without ending the turn.

## Landing return: exact ties accepted, nearest-fill cost repaired

Lander's independent trial (comment 7663581200; pattern correction 7663611177)
accepts `^matrix/[012]/10/pixel/` and `^ties tie\b`: legal equidistant texels
count neither way. His Fraction-generated 62-transform, sixteen-colour page
has 4864 unique-nearest pixels and 3072 exact ties over pattern/context roads.
The old head `67740386` passed those pixels but was returned by Junco
(7663618173) for **time**, not for the standards decision. Ten ordinary
unsmoothed 800x800 fills cost 737–738 ms versus main's 448–457 ms; the earlier
+47% local raster figure was not acceptable overhead. This supersedes the
older pending-judgment/readiness language above.

The cost repair adds a draw-local nearest sampler: bounded, nonnegative
coordinates can narrow before integer wrap; negative repeated coordinates
also qualify when a binary matrix grid proves extent addition exact. Bounds,
NaNs, singularity and grid admission are decided once per draw. Captures,
tiny negative seams, unproven negative wraps in large tiles and extreme
transforms retain the guarded scalar route. That route also avoids floating remainder for ordinary integers
without double-rounding tiny negative fractions. Smoothing footprints are
not computed for nearest sampling. No filter, mip, coverage or compositing
algorithm changes, and no cache is retained on a shared mutable pattern.

Native additions compare the guarded scalar rule on 28903 scalar inputs and
55296 painted pixels across all repetitions, admission limits, adjacent floats,
pattern/context matrices and capture/non-capture roads. A separate 39-million
random scalar experiment also found no change to the continuous wrap result.
Fresh acceptance on pushed engine/suite **`7dd38fa46`** passes canonical
focused ASan/UBSan (no report), **979 suites +114 cross-origin checks**, all
eight broad targets with the same scores listed above, strict **78+41 PNG
pages /0 different /0 errors /tolerance0**, jsdom **80/80 both binaries**,
all seven old canvas/interface/restore/clone control pages, and exclusive
seven-lane `make fuzz` (the same lane counts above, zero findings/crashes).
These are fresh runs, not the old head's passes. Aggregate:
`build/1068-repair-accept.log`; individual `build/1068-repair-*.log`.

Independent final pixels, against exact main `89bd0c6` and Chromium158:

| Page | Strict lines | Mended | LOST | Set apart, independently legal |
| --- | ---: | ---: | ---: | ---: |
| Original pattern | 188 | 112 | 0 | 0 |
| Nearest matrix | 1483 | 666 | 0 | 48 |
| Four-colour matrix | 2248 | 1086 | 0 | 48 |
| Smoothing cross-product | 4591 | 2382 | 0 | 0 |
| Lander's rational `ties` | 4865 | 1854 | 0 | 3072 |

The broad `ties` checker validates all **4864 unique samples +3072 exact
ties** for browser and candidate; deliberately wrong texel99 is rejected.
The original twin again validates **128 unique +64 ties** for each binary.
Actual whole PNG: **464640→480000/480000**, **15360 mended /0LOST**, opaque
neighbour rows byte-identical. Pixels and related answers are correlated,
not thousands of independent tests.

Reproducible independent return fixtures are committed:
`tests/canvas/1068-generate-ties.py`, `check_1068_ties.py`, Lander's exact
`1068-fill-cost.js` and pinned/interleaved `cost_1068_fill.py` (identical
main-copy hash control, all raw rows printed). The exact `89bd0c6` main
source used by Lander was archived and built separately for this repair, not
silently substituted for the earlier baseline of uncertain provenance.


### Final isolated costs on the returned page

`1068-fill-cost.js` is Lander's exact nineteen-row time script, unchanged.
Nine measured rounds after warmup, rotating main/copy/candidate order,
`taskset -c 0`, no other workload alongside it. Exact baseline source
`89bd0c6` was archived/built separately; no branch switching or source swap.
Main/copy SHA256:
`1cdc7b8d5d694431091d448b073298110aa07b74ee76718180aed28f9fde2cd7`.
Candidate (`7dd38fa46`) SHA256:
`0504de359ff7b8d00e1af2d41f1d289420239827e76de0903b50fccbe0b60557`.
`build/1068-repair-fill-cost.log` prints every raw row and these medians (ms):

| Size/work, 10 fills unless creation | Main median (range) | Identical copy median | Candidate median |
| --- | ---: | ---: | ---: |
| 200 nearest, identity | 19 (17–23) | 20 | 18 |
| 200 nearest, scale3 | 22 (21–27) | 24 | 22 |
| 200 nearest, shear | 23 (21–26) | 23 | 21 |
| 200 nearest, tile64 | 18 (17–22) | 19 | 18 |
| 200 smoothed, scale3 | 37 (34–42) | 36 | 40 |
| 200 plain colour | 0 (0–0) | 0 | 1 |
| 400 nearest, identity | 73 (69–89) | 73 | 74 |
| 400 nearest, scale3 | 88 (83–98) | 92 | 100 |
| 400 nearest, shear | 92 (84–110) | 89 | 99 |
| 400 nearest, tile64 | 79 (68–104) | 72 | 76 |
| 400 smoothed, scale3 | 148 (136–160) | 146 | 161 |
| 400 plain colour | 1 (1–3) | 1 | 1 |
| 800 nearest, identity | 293 (285–346) | 292 | 286 |
| 800 nearest, scale3 | 354 (333–441) | 392 | 344 |
| 800 nearest, shear | 350 (334–430) | 364 | 339 |
| 800 nearest, tile64 | 317 (276–386) | 318 | 262 |
| 800 smoothed, scale3 | 607 (552–731) | 609 | 600 |
| 800 plain colour | 4 (3–5) | 4 | 4 |
| 20000 patterns made | 45 (40–50) | 43 | 24 |

Timing dispersion is substantial here, including the **identical copy**.
Every positive nearest-median difference is within the baseline/control
variation; the 400-scale row's +12ms is below main's 15ms measured spread.
The earlier preflight-cut CPU1 nine-round check has 800-nearest medians
304/316/302ms (identity),360/380/371 (scale),379/416/372 (shear),301/344/295
(tile64). It is a sensitivity check, not a chosen replacement for CPU0.
No general speedup or noise-free equality is claimed. Millisecond rounding
makes the 200-colour 0/0/1 medians too small to interpret.

A second, five-round **same-other-objects control** relinks only the returned
`67740386` Canvas2D.cpp against the repaired binary's other objects (not a
separate main or whole-old-head build). Old/old-copy/repaired 800px medians:
identity **587/577/279ms**; scale **583/595/358**; shear **628/653/346**;
tile64 **451/467/295**; smoothed **671/675/651**; plain **4/4/4**.
This isolates recovery of the returned sampling cost rather than attributing
unrelated main changes to it (`build/1068-returned-cost-control.log`).

Nine-round bounded allocation/matrix/raster controls, run alone afterward
(`build/1068-repair-cost.log`), main/copy/candidate seconds:
creation **0.065726/0.067076/0.056189** (-14.51%);
dictionary/reset **0.072617/0.073200/0.097220** (+33.88%, real conversion versus
main's no-op, about0.615microseconds additional per pair);
200 nearest64x64 fills **0.057601/0.065116/0.052251** (-9.29%, copy drift+13.05%).
All peak-RSS medians **34744KiB**. Raster overhead from the rejected cut is
not carried forward as an accepted regression.

```sh
# Generate once in an ignored trial directory:
(cd build/1068-lander && python3 ../../tests/canvas/1068-generate-ties.py)
printf '%s\n' '^ties tie\b' > build/1068-lander/ties.standard
# Run try.sh there with the approved pattern, then independently check:
python3 tests/canvas/check_1068_ties.py build/1068-lander/ties.js build/1068-lander/ties.chrome build/1068-lander/ties.lot
# Run alone, with the exact archived baseline binary:
python3 tests/canvas/cost_1068_fill.py --main build/1068-baseline-src/build/litebird --candidate build/litebird --rounds 9 --cpu 0
python3 tests/canvas/cost_1068.py --main build/1068-baseline-src/build/litebird --candidate build/litebird
```

Final head CI/landing-session independent retest follow the docs push. Only a
landing session merges; I stay through its feedback and any repeated return.
