# Phase 1139: both context interfaces return line dashes

## Scope and baseline

ROADMAP Wave 1 Canvas 2D completion's bounded `getLineDash` snapshot-operation
slice of the still-open canvas-interface task. Exact baseline is main
`cec85c9361b6697a2039650cc831e7740c2fc0f2`, built before source edits and saved
as `build/1139/main`, SHA256
`0df4ca059aa2a6e17e3f399dd560160eabf22c153fd84e167c1677265af8c114`.
Engine source is `3fe1c8e`; later fixture/document commits do not change it.

Each context owned a `getLineDash` closure capturing its native owner. Neither
prototype had the operation. Calls with a different/forged receiver read the
captured state, prototype patching did nothing, construction was accepted and
the function lacked its name. Cross-realm borrowing could produce a snapshot
in the caller's realm instead of the receiver's relevant realm.

## Change

Shared writable/enumerable/configurable length-zero `getLineDash` operations
live on the two context prototypes. Each validates native context and its own
interface-specific owner slot before reading state, ignores extra arguments
without authored conversion, and makes a fresh ordinary array by copying the
existing native floats without rounding, normalization or setter reentry.

An independent Chromium158 probe established that these arrays belong to the
**receiver context's relevant realm**, not the operation's realm, in both
borrowing directions. A hidden traced intrinsic Array prototype edge on each
context supplies that identity after public prototype mutation or native realm
shutdown. TypeErrors still use the called operation's realm. No owning native
Realm/Window/context capture is added by the operation or result. DOM association
erases only the bridge's old own dash reader, alongside already-shared members;
renderer-only consumers keep their old bridge. No renderer file, setter,
sequence conversion, dash offset, stroke algorithm or other context operation
changes. Save/restore/resize native state remains the authority.

## Independent proof

```sh
PYTHONPATH=build/python python3 tests/canvas/check_1139.py \
  --main build/1139/main --candidate build/litebird
make -j2 suite SUITE=tests/suites/1139-both-contexts-return-line-dashes.cpp
```

The own native suite genuinely fails on unchanged main's own-operation
assertion (`build/1139/red-suite.log`), then passes. It covers method shape,
construction, borrowed/forged/inheriting/cross-interface receivers, ignored
arguments, prototype replacement/deletion and own shadows, independent ordinary
array descriptors/mutability/freezing/cloneability, copy retention across state
changes and resize, direct numeric equality/sign bits against native state,
save/restore/offsets, two-way cross-realm returns, native realm shutdown,
retained method/array without context retention, bounded GC, documentless
use and **completed classic/module workers**.

The first green attempt exposed a test assumption about offscreen `reset`,
which is absent on this main. The native snapshot assertion uses the existing
resize-reset door on both interfaces instead; the independent browser probe's
offscreen-reset reading is kept and remains a reported difference. No reset
implementation or new exception was added to make this task pass.

| Browser/main/candidate page | Readings | Mended | LOST | Remaining wrong |
| --- | ---: | ---: | ---: | ---: |
| Own operation/receiver/array/realm/state page | 143 | 46 | 0 | 3 |
| Historical Phase 1127 measurement operation | 151 | 0 | 0 | 2 |
| Historical Phase 1019 metrics with Phase 1034 additions | 634 | 0 | 0 | 184 |
| Historical Phase 1117 gradient factories | 929 | 0 | 0 | 0 |
| Historical Phase 1108 pattern factories | 110 | 0 | 0 | 0 |

All **30 native dash state readings**, all **360 historical metric numbers**
and every answer on the four historical pages are unchanged. Own remaining
failures: the setter ignores `[1e40,2]` after float narrowing overflows, while
Chromium stores `[FLT_MAX,2]` (both contexts), and offscreen `reset` is absent.
Ordinary fractional/subnormal/large finite/signed-zero values, odd-list
duplication, zero segments and invalid negative/NaN/infinite rejection remain
as before. The own sentinel is reached in all three engines. Historical
numeric/browser differences are counted, not rewritten into expectations.

Actual 800x600 own PNG is **480000/480000 exact**, **12800 mended, zero LOST**.
The 320x20 native dashed-stroke control band (including both context kinds and
a nonzero offset) is unchanged, as are the original instance-copy cells. The
new prototype, actual-owner borrowing, receiver-validation and patching cells
turn green. Historical Phase 1127 measurement, Phase 1019 metrics, Phase 1117
gradient and Phase 1108 pattern PNGs are separately **480000/480000 exact**,
byte-identical to main, zero LOST. One visible canvas avoids unrelated layout.
Raw results: `build/1139/{red-oracle,green-oracle,green-suite,independent}.log`;
generated answers/PNGs live under ignored `build/1139-trial/`.

## Isolated costs

```sh
python3 tests/canvas/cost_1139.py --main build/1139/main \
  --candidate build/litebird --repeats 17
```

Seventeen interleaved measured repetitions plus warmup, one pinned CPU, no
other heavy job, SHA-identical main-copy control. Allocating loops are batched
with `gc()` between batches. Both interfaces are exercised. Wall times include
startup and collection; checksums agree (1600000 snapshot, 800000 lookup).
Candidate binary SHA256
`9e9e29bb9f28ca09d7299182cd35d24f32bb23334eefe2cf429a7021edce9112`.
Raw results: `build/1139/cost-final.log`.

| Workload | Main | Main copy | Candidate |
| --- | ---: | ---: | ---: |
| 160000 snapshots + length/first/last reads | 0.525121 s | 0.523374 s | 0.536617 s |
| 800000 context operation lookup pairs | 0.760075 s | 0.748970 s | 0.811839 s |

Snapshot cost is nominally **+2.19%**, versus **-0.33%** copy drift (about
72 ns/call). Lookup is **+6.81%**, versus **-1.46%** drift, about **32 ns/read**.
The inherited-lookup cost is real, not called a speedup or hidden by snapshot
work. Median peak RSS is 35148 KiB for all six cells. No per-pixel work is added.

The initial short nine-repeat run had -12.04% copy drift in lookup; increasing
work by ten still had +8.92% drift there. Those are not treated as evidence of
a speedup or of a resolved cost. The unchanged longer workloads were repeated
seventeen times, giving the lower-copy-drift table above. Preliminary logs are
retained as `build/1139/{cost,cost-long}.log`; no source optimization was made
between measurements.

## Acceptance

Fresh full normal gates on pushed source `3fe1c8e` pass **1025 engine suites
plus 114 cross-origin checks**. HTML 1973/1973, JS 1154/1158 with no crashes or
timeouts, DOM 678/678, URL 1188/1188, XML 1718/1718 and WPT 9570/9824 (254
listed failures, zero unlisted) retain their floors. Four 1500-page tree
lanes, 4000-document XML differential and 3000 XML round trips pass.
Render-conformance and 45016/45016 canvas-data checks pass. Surrounding-DOM
jsdom controls are 80/80 on both binaries using pinned jsdom31; jsdom is not
claimed as a canvas backend. Fresh-sandbox dependencies are installed under
ignored build directories. Logs: `build/1139/gate-TARGET.log` and
`build/1139/jsdom-{main,candidate}.log`.

Canonical post-push `make -j2 asan-suite
SUITE=tests/suites/1139-both-contexts-return-line-dashes.cpp` passes alone,
with no ASan/UBSan report (`build/1139/asan-suite.log`). LSan is disabled by
the target; explicit collection/weak-owner assertions still pass. No
sandbox-wide sanitizer unit/deep run is attempted. Strict main/candidate RGBA
comparison over **78+41 pages** has zero differences/errors at tolerance zero
(`build/1139/{pixel-regression,body-regression}.log`).

After the focused suite, `make -j2 asan-build` supplies the sanitizer engine
for the exclusive `make fuzz` run. All seven lanes pass: 400 parser mutations,
400 pipeline runs, 1927 XML inputs plus 600 mutations, 2400 media cases,
5009 colour inputs, Brotli 53 valid/49 capped/6 invalid plus 2000 mutations,
and network 57 curated plus 150 mutations with 4/4 planted controls caught.
Zero findings/crashes; nothing heavy runs beside fuzzing (`build/1139/fuzz.log`).
All acceptance is fresh on source `3fe1c8e`, not inherited from an earlier phase.

## Still open

`setLineDash` and sequence conversion, overflow admission/native precision,
other context/canvas/Path2D/worker/broadcast/shared-worker members, general
setter/restore/matrix/taint semantics and stroke rasterization remain open.
The parent task is not closed. No floor, README suite count or unrelated
expectation changes. Only the landing session merges.
