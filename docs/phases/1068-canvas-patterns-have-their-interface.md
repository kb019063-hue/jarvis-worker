# Phase 1068 (WIP): CanvasPattern objects have their interface

## What was wrong

Roadmap Wave 1's Canvas 2D completion exposed pattern factory results as plain
objects, with a captured own `setTransform` closure. `CanvasPattern` was
undefined. There was no shared prototype method or actual-receiver checking,
and the old nonstandard six-number method did not accept DOMMatrix2DInit.
Baseline is `f5b9dbd3c415947c50e886871badd756f3a47916`.

## What changed

Engine/suite source `ad034414` installs the nonconstructible realm-local
interface, prototype/tag/method descriptors, intrinsic nonserializable host
state, and a shared receiver-checked method using the existing native pattern
payload. Window, documentless globals and classic/module-worker `self` expose
it. Matrix dictionaries read/convert members in WebIDL order, validate aliases,
and commit only after conversion. Unrestricted doubles saturate at the float
renderer boundary. Source/repetition factory behavior is unchanged.

A bounded pattern-nearest-sampling repair is necessary: wrap floating tile
coordinates before narrowing to integer texels, avoiding out-of-range casts.
A repeated axis that overflows through finite inverse coefficients stays on
its seam without discarding the other finite axis. NaN inverse matrices
produce transparent samples. Filtering, mip selection, compositing, general
matrix inversion and non-repeating edge behavior are unchanged.

The initial native regression genuinely failed on the missing constructor,
then passed. Expanded coverage includes shape/brands, all repetitions,
read/conversion ordering, exceptions/atomicity, aliases, scalar limits,
negative-infinite/overflow/NaN samples, native pixels, HTML/offscreen saved-paint
identity, clone/transfer refusal, GC ownership/release and real classic/module
worker exposure. Five historical native sampling suites now pass the same
six components through DOMMatrix2DInit rather than the nonstandard overload;
every geometry/pixel assertion is unchanged.

## The rejected cuts and the remaining tie judgment

The first 188-line probe joined pixel rows into strings. Its initial
**107 mended, zero LOST** result was insufficient: a finer committed
1531-line page found **36 LOST** individual pixels despite wrong joined rows
on main. Twenty-four were actual repeat-seam/overflow errors, now repaired.
The native suite now guards those edge samples.

The remaining **12 Chromium disagreements** are exactly equidistant
nearest-neighbour choices under shear `{c:1}`:
`matrix/{0,1,2}/10/pixel/{11,12,13,14}` in `1068-matrix-pixels.js`.
The repaired page has 582 mended, 12 LOST under strict browser grading.
**No waiver is assumed. Lander judgment is pending before readiness.**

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

On source `ad034414`, the own script scores **73/188 main, 183/188 candidate;
110 mended, zero LOST**. The smoothing cross-product asks each pixel
independently for low/medium/high: **4591 lines, 2094 mended, zero LOST**.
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

## Broader acceptance

Engine/suite source `ad034414`: canonical pushed focused ASan/UBSan own suite
passes with no report (`build/1068-asan.log`). The final full native run passes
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
`build/1068-accept.log`. Reproduce sequentially after the focused suite:

```sh
make -j2 asan-suite SUITE=tests/suites/1068-canvas-patterns-have-their-interface.cpp
export PYTHONPATH="$PWD/build/1068-python-deps"
for target in test conformance js-conformance dom-conformance url-conformance xml-conformance wpt diff-trees diff-xml; do make -j2 "$target" || break; done
make diff-render BEFORE=build/1068-main AFTER=build/litebird
make diff-render BEFORE=build/1068-main AFTER=build/litebird DIFF_RENDER_ARGS='--suite tests/render/body-origin.json'
# jsdom@31.0.0 in build/jsdom; repeat with each binary:
python3 tools/conformance/compare_with_jsdom.py --binary build/litebird tests/canvas/1068-cost.html tests/canvas/1001-owner-dom-control.js
```

## Exclusive fuzz and isolated costs

Exclusive `PYTHONPATH=build/1068-python-deps make fuzz` passes all seven lanes
on source `ad034414`: 400 parser mutations, 400 pipeline runs, 1927 XML
round-trip documents plus 600 mutations, 2400 media cases, 5009 colour inputs,
Brotli 53 valid/49 capped/6 invalid/2000 mutation inputs, and network 57
curated+150 mutations with 4/4 planted controls caught. Zero findings/crashes
(`build/1068-fuzz.log`). Nothing else ran beside fuzz or the following timings.

Nine interleaved measured rounds after warmup, identical main-copy control
(`build/1068-cost.log`; baseline `f5b9dbd`, candidate engine `ad034414`):

| Workload | Main | Main copy | Candidate | Candidate vs main |
| --- | ---: | ---: | ---: | ---: |
| 8000 pattern creations | 0.058351 s | 0.058364 s | 0.049394 s | -15.35% |
| 40000 matrix-dictionary/reset pairs | 0.061279 s | 0.059762 s | 0.081022 s | +32.22% |
| 200 nearest-pattern 64x64 fills | 0.054705 s | 0.055139 s | 0.079131 s | +44.65% |

All peak-RSS medians are **34416 KiB**. Copy drift is +0.02%/-2.47%/+0.79%.
Removing per-pattern captured functions reduces creation cost in this fixture.
The dictionary workload now performs real conversion/update rather than main's
no-op; it costs about **0.494 microseconds per pair** more, not like-for-like
work. The safe floating wrap has a real raster cost: about **29.8 ns/pixel**
above main over 819200 pixels. This is a correctness improvement with measured
overhead, not a general renderer speedup. Tiny bitmaps and bounded batches
with `gc()` keep allocation bounded. The driver verifies identical main-copy
hashes, records all three SHA-256 hashes and prints every raw measurement.

```sh
# Run alone after all other processes have exited:
python3 tests/canvas/cost_1068.py --main build/1068-main --candidate build/litebird
```

Final green CI and the tie judgment are still pending; none of the successful
gates silently accepts the 12 remaining differences. The exact independent
nearest verifier also rejects a deliberately substituted green texel.

## Still open

Other interface-task members, source/repetition factory conversions, missing
offscreen `createPattern`, singular/noninvertible sampling, non-repeating edge
sampling and general context matrix/mirror/setter semantics remain open. This
is not a general rasterization or matrix-inversion repair. The task is not
closed. Only a landing session merges; after handoff the agent waits through
active-watch feedback and handles returns without ending the turn.
