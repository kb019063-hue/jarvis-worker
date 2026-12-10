# Phase 1019: a measured text has the TextMetrics interface

## What was wrong

DOM canvas `measureText()` returned a plain object with twelve writable own
numbers. `TextMetrics` was undefined, `instanceof TextMetrics` threw, getters
could not be borrowed, and a measurement could be overwritten. This is the
TextMetrics portion of task 1009, not the whole canvas-interface migration.

## What changed

The DOM binding wraps the existing renderer's measurement in a numeric-only
`TextMetricsState`. Each call returns a fresh object with its realm's
`TextMetrics.prototype`, twelve enumerable/configurable getter-only
attributes and receiver branding. The exposed interface is nonconstructible.
The same result is returned by HTML and offscreen contexts, including
non-Window interpreters and classic/module workers (bare globals and `self`).
Snapshot values own neither context nor canvas, and survive later context
changes or collection. Own-property shadowing remains possible, as for an
ordinary WebIDL readonly prototype attribute. The implementation changes only
three JS binding files: no renderer, font, shaping or general language edit.
Measurement and text conversion follow the existing renderer binding exactly.
The existing missing-argument behavior of that method is not changed here.

All twelve existing numeric results are retained, including `emHeightAscent`
and `emHeightDescent`. Chromium 158 does not expose those two; removing them
would discard existing measurements. WPT's `interfaces/html.idl`, blob
`fa2daa3b778e321e97e49b1e145a44ab3e13f087`, declares all twelve readonly
attributes in this order and exposes TextMetrics in Window and Worker.
The prototype therefore has thirteen own string names, versus Chromium's
eleven. The independent trial checks that these are *exactly* the two extra
names, not arbitrary ungraded members.

## Verification

The native red is recorded against main `4e7f0229`: `typeof TextMetrics`
fails the first assertion. The candidate focused suite passes on `fd8b7f80`,
covering all twelve values against the same renderer/context,
readonly assignment, getter descriptors/names/lengths, illegal receivers,
snapshots, own-property shadowing, live realms, real classic/module workers,
collection of discarded snapshots and release of the original context while
a snapshot remains reachable.

```sh
make -j2 suite SUITE=tests/suites/1019-a-measured-text-has-the-textmetrics-interface.cpp
# After a push, alone:
make -j2 asan-suite SUITE=tests/suites/1019-a-measured-text-has-the-textmetrics-interface.cpp
python3 -m pip install --target build/1019-python-deps Pillow==12.0.0 lxml==6.0.2
PYTHONPATH=build/1019-python-deps python3 tests/canvas/check_1019.py --main build/1019-main --candidate build/litebird
# Alone, with an identical copied-main control:
python3 tests/canvas/cost_1019.py --main build/1019-main --candidate build/litebird
```

Independent Chromium 158 (`158.0.8127.0`) trial on `fd8b7f80`: 610 script answers, main 182 correct,
candidate 406 correct, 224 mended, zero LOST. All 360 numeric answers remain
identical to main; 202 still differ from Chromium (platform/font/measurement
behavior not changed here). All 248 shared interface/snapshot answers match;
the other two prototype-name answers differ only by the retained em-height
attributes. Real PNG samples improve 36/180 to 180/180, 144 mended, zero LOST;
the entire candidate PNG equals Chromium. The PNGs are decoded by Pillow,
not inferred from `getImageData` or a paint dump. The existing generic browser
screenshot driver of Phase 1001 is reused without edits.

Logs use `build/1019-`: `red.log`, `green.log`, `independent.log`, `trial/`,
`cost.log`. Production source is frozen at `fd8b7f80`; later changes are
only documents.

### Native, sanitizer, broad and regression gates

- Canonical `make -j2 asan-suite SUITE=tests/suites/1019-a-measured-text-has-the-textmetrics-interface.cpp`
  passed after the source push, alone, with no ASan/UBSan report. Its explicit
  GC/weak-context assertions supply lifetime checks; the canonical command
  disables LSan. Log: `build/1019-asan-suite.log`.
- `make -j2 test`: **942 suites and 114 cross-origin checks**, no failures.
- HTML: 1973/1973; JS: 1154/1158, everyday 90/90; DOM: 678/678,
  everyday 68/68; URL: 1188/1188; XML: 1718/1718, 261 canonical forms compared.
- WPT: 9570/9824, 254 listed failures, zero unlisted failures.
- Four tree differential modes: 1500 pages each, zero corrected-reference
  differences; XML differential: 4000 documents, zero differences; 3000 round
  trips all equal.
- Render conformance: 77/78 pages match with one recorded known failure;
  body-origin 41/41; data-URL checks 45016/45016.
- Chromium reference geometry: 34/34 pages, 293 boxes; computed-style ledger
  exact (13 existing disagreements); selectors: 5542 questions, 18992 answers,
  zero disagreements/cascade drift.
- Strict main/candidate PNG comparisons: **78 + 41 = 119 pages, zero differing
  pixels, zero errors, tolerance 0** (`1019-strict{,-body}.log`).
- Surrounding canvas DOM controls through `compare_with_jsdom.py`: 80/80 lines
  identical on both binaries (the existing Phase 1001 control is reused).
  jsdom has no canvas backend and is not used to grade TextMetrics.

Logs: `build/1019-test.log`, `build/1019-broad.log` and its per-target logs,
`build/1019-jsdom-{main,candidate}.log`. No expectations, floors or known-failure
ledgers were relaxed. Exclusive `make fuzz` passed all seven lanes, with no
other heavy check/build/timing alongside it: 400 parser mutations, 400 pipeline
runs, 1927 XML round trips and 600 XML mutations, 2400 media cases, 5009 colour
inputs, Brotli's 53 valid/49 capped/6 invalid/2000 mutation cases, and network's
57 curated + 150 mutation cases (4/4 planted controls caught). Zero findings
or crashes (`build/1019-fuzz.log`).

### Isolated costs

On `fd8b7f80`, nine measured interleaved runs after warmup, with a byte-identical
copied-main control. Short allocating batches call `gc()` between batches.
The log records binary SHA256s and all observations; wall time includes process
startup and collection.

| Workload | Main median | Main-copy median | Candidate median | Candidate vs main |
| --- | ---: | ---: | ---: | ---: |
| 8000 measurements + three metric reads each | 0.134551 s | 0.134600 s | 0.116685 s | −13.28% |
| 480000 reads of one existing snapshot | 0.098200 s | 0.097495 s | 0.135119 s | +37.60% |

Main-copy variation is +0.04%/−0.72%; all peak-RSS medians are 34148 KiB.
The read-heavy slowdown is real, not noise: branded readonly inherited getters
cost more than writable own data properties (about 77 ns extra per getter
read in this small test). Creating snapshots plus ordinary reads is faster
because twelve own property stores are replaced by one numeric state. This
is an explicit interface-correctness tradeoff, not a blanket speedup claim;
no renderer hot path was modified to mask it.

## Still open

The rest of task 1009: context/Path2D/gradient/pattern members and interfaces,
HTML/offscreen canvas gaps, and the unrelated event/worker interfaces. This
does not change existing numeric font-metric discrepancies, add experimental
extended TextMetrics methods, or migrate context `measureText` itself onto a
context prototype. Only the TextMetrics snapshot interface is addressed.
