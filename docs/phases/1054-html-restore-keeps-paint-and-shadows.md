# Phase 1054: ordinary HTML restore keeps paint and author shadows

## What was wrong

The HTML wrapper synchronized script mirrors by calling the property setters
again, after native restoration. `Color::to_hex()` dropped alpha, and reparsing
that string replaced the actual restored native paint. Even an empty restore
made half-transparent red opaque. For object paints the wrapper deleted an own
property without distinguishing an engine mirror from an explicit author
shadow. Data properties and accessors could disappear or setters could run.
The first native alpha assertion genuinely failed baseline `dfa8f4d` (128
expected, 255 actual), then passed the repaired source.

## What changed, and the rejected wider cut

Ordinary-owner HTML restore now updates only ordinary engine-owned mirror
cells directly. It never calls a setter and does not reparse native paint.
Colours serialize alpha; gradient/pattern mirrors are removed to expose the
existing live native read. A four-bit exotic observer marks explicit own
property definitions; those shadows, accessors and explicitly deleted slots
are not synchronized. The native stack already owns and traces saved paints;
no redundant saved-state stack or opaque owning pointer was added.

The first cut also corrected actual-receiver dispatch. Four older independent
pages showed zero LOST, but a deliberately hostile prototype-getter plus
invalid-receiver page found **two LOST**. Main's wrong bound receiver erased a
mirror, accidentally exposing the browser-correct prototype value. Throwing
correctly without a complete live-property interface lost that answer.

The accepted cut therefore repairs only calls on their original HTML owner
without authored prototype state properties. Foreign receivers or authored
prototype state properties delegate to the original wrapper, with its bugs
unchanged. `save()` is unchanged; offscreen code is unchanged. The committed
four-line `1054-prototype-controls` page preserves the rejected cut's exact
adversary. `1054-html-receivers` is the earlier independent receiver/property
page adapted to HTML contexts without dropping questions. No general
getter/setter or interface work is smuggled into this paint fix.

## Browser, baseline and candidate

Baseline binary: `dfa8f4d92816d1cc9579258b0ee960b052a52f14`; candidate engine
and suite source: `1bf1454`. Reference: HeadlessChrome 158.0.8127.0.
`build/1054-pixels.log` records the independent script and actual PNG trial:

| Trial | Main right | Candidate right | Mended | LOST |
| --- | ---: | ---: | ---: | ---: |
| Own script answers | 537/905 | 701/905 | 164 | 0 |
| Whole 800×600 PNG pixels | 463616/480000 | 480000/480000 | 16384 | 0 |

The PNG is one independently rendered page, not thousands of independent
cases. It includes native translucent fill/stroke, empty restore, own
shadow/accessor readback, native object paint under shadows and opaque
neighbour controls. All pixels are compared with zero tolerance. The last
two rows remain byte-identical to main and Chromium.

Reproduce (build `build/1054-main` from the named baseline before this patch):

```sh
make -j2 all
make -j2 suite SUITE=tests/suites/1054-html-restore-keeps-paint-and-shadows.cpp
# Push before the canonical focused sanitizer invocation.
make -j2 asan-suite SUITE=tests/suites/1054-html-restore-keeps-paint-and-shadows.cpp
python3 -m pip install --target build/1054-python-deps Pillow==12.0.0 lxml
PYTHONPATH=build/1054-python-deps python3 tests/canvas/check_1054.py --main build/1054-main --candidate build/litebird
```

The native suite covers translucent fill and stroke, all three gradient
factories, pattern identity and pixels, explicit own data/accessor descriptors,
setter nonreentrancy, deletions, four mirror properties, nested/empty/capped
stacks, same-size resize/reset, saved-only JS-paint GC retention and the
existing bound-method owner lifetime/release. Ordinary foreign-receiver and
prototype cases are checked against browser/main/candidate, not blessed as
correct native expectations.

## Broader acceptance

Engine/suite source `1bf1454`: canonical focused ASan/UBSan own suite passes
with no sanitizer report (`build/1054-asan.log`). Full ordinary native run
passes **969 suites plus 114 cross-origin checks**. All eight broad targets
pass: HTML 1973/1973; JS 1154/1158 (everyday 90/90); DOM 678/678 (everyday
68/68); URL 1188/1188; XML 1718/1718; WPT 9570/9824, 254 listed failures and
zero unlisted; four 1500-page corrected parse5 tree differentials with zero
differences; XML 4000-document differential and 3000-tree round trip, zero
differences. No floor or expected answer changed.

Strict surrounding PNG comparison: **78+41 pages, zero different, zero
errors, tolerance zero**. Independent surrounding-DOM jsdom controls remain
**80/80 on both binaries**. Existing exact browser/main/candidate controls:

| Committed page | Lines | Mended | LOST |
| --- | ---: | ---: | ---: |
| `1043-restore-controls` | 385 | 8 | 0 |
| `1043-receiver-edges` (offscreen) | 169 | 0 | 0 |
| `1043-restored-paint` | 369 | 7 | 0 |
| `1054-html-receivers` | 169 | 5 | 0 |
| `1054-prototype-controls` | 4 | 0 | 0 |
| `1037-gradient` (interface/clone) | 505 | 0 | 0 |
| `1001-canvas-owner` | 134 | 0 | 0 |

All end markers are reached. The four-line prototype trial deliberately
retains main's one wrong invalid-receiver answer; no new loss is waived.
Logs: `build/1054-{test,conformance,js-conformance,dom-conformance,
url-conformance,xml-conformance,wpt,diff-trees,diff-xml,strict,strict-body,
jsdom-main,jsdom-candidate}.log`, `build/1054-control-*.log` and the aggregate
`build/1054-accept.log`.

Commands after the focused suite (run heavy jobs sequentially):

```sh
export PYTHONPATH="$PWD/build/1054-python-deps"
for target in test conformance js-conformance dom-conformance url-conformance xml-conformance wpt diff-trees diff-xml; do make -j2 "$target" || break; done
make diff-render BEFORE=build/1054-main AFTER=build/litebird
make diff-render BEFORE=build/1054-main AFTER=build/litebird DIFF_RENDER_ARGS='--suite tests/render/body-origin.json'
# jsdom@31.0.0 in build/jsdom, for each of the two binaries:
python3 tools/conformance/compare_with_jsdom.py --binary build/litebird tests/canvas/1054-cost.html tests/canvas/1001-owner-dom-control.js
mkdir -p build/1054-controls-final/pm
ln -sf "$PWD/build/1054-main" build/1054-controls-final/pm/litebird
# Copy each named .html/.js page to build/1054-controls-final/PAGE, then:
WATCH_SANDBOX="$PWD" WATCH_STATE="$PWD/build/1054-controls-final" TRY_LOT="$PWD/build/litebird" bash tools/watch/try.sh build/1054-controls-final/PAGE
```

## Fuzz and isolated costs

Exclusive `PYTHONPATH=build/1054-python-deps make fuzz` passes all seven lanes
on engine source `1bf1454`: 400 parser mutations, 400 pipeline runs, 1927 XML
round-trip documents plus 600 mutations, 2400 media cases, 5009 colour inputs,
Brotli 53 valid/49 capped/6 invalid/2000 mutation inputs, and network 57
curated+150 mutations with 4/4 planted controls caught. Zero findings/crashes
(`build/1054-fuzz.log`). Nothing else ran beside fuzz or the following timing.

Nine interleaved measured rounds after warmup, with an identical main-copy
control (`build/1054-cost.log`; main `dfa8f4d`, candidate engine `1bf1454`):

| Workload | Main | Main copy | Candidate | Candidate vs main |
| --- | ---: | ---: | ---: | ---: |
| 8000 HTML context creations | 0.502949 s | 0.525347 s | 0.536035 s | +6.58% |
| 40000 save/change/restore cycles | 0.137933 s | 0.140469 s | 0.184370 s | +33.67% |

All peak-RSS medians are **34316 KiB**. Copy drift is +4.45%/+1.84%.
Creation includes the additional mirror observer and restore wrapper. Restore
has a real cost in this tiny non-rasterizing fixture: about **1.16 microseconds
per cycle** above main, including prototype checks and mirror synchronization.
This is a correctness change with measured overhead, not a speedup. Tiny
bitmaps and bounded batches with `gc()` avoid unbounded allocation.

```sh
# Run alone, after all other processes have exited:
python3 tests/canvas/cost_1054.py --main build/1054-main --candidate build/litebird
```

The raw timing log records SHA-256 for all three binaries and every sample;
the identical main-copy hash is checked by the driver. Final ready-head CI
is required before landing; only the landing session merges.

## Still open

This is a bounded improvement, **not closure of the task**. Foreign/borrowed
HTML save/restore semantics, authored prototype state properties and the
context interface/live-property shape remain open; the retained legacy paths
can still erase shadows or rewrite alpha. Ordinary colour mirrors, invalid
setter behavior, wide-gamut serialization, reset/resize preservation of own
author shadows, interpolation and broader Canvas 2D completion remain open.
The existing separate offscreen colour task is unchanged. No rendering
algorithm improvement or speedup is claimed.
