# Phase 1127: both context interfaces measure text

## Scope and baseline

ROADMAP Wave 1 Canvas 2D completion's bounded `measureText` producer-operation
slice of the still-open canvas-interface task. Exact baseline is main
`808034d8`, built before source edits and saved as `build/1127/main` (SHA256
`3706b02fc48c45c458936251bb83ea6afc8a5981f91bf50564c230e7eb96a009`).
Engine source is `0ed6014`; later fixture/document commits do not change it.

TextMetrics already had twelve branded readonly getters, independent numeric
snapshot state and intrinsic clone refusal. The producer was still a captured
per-instance closure on both kinds of context. Borrowed calls ignored their
receiver; prototype patching did nothing; construct calls were accepted; result
realm followed the closure rather than the context.

## Change

Both `CanvasRenderingContext2D.prototype` and
`OffscreenCanvasRenderingContext2D.prototype` have writable/enumerable/
configurable length-one `measureText` operations. Each validates the native
context and its own interface-specific owner slot, then required argument count,
then DOMString conversion (string primitive hint, Symbol rejection and authored
exception identity), and only then measures. Extra arguments are ignored.
Conversion can mutate the actual context's text state or reenter measurement.

The renderer's `measure_text` and TextMetricsState/getters are unchanged. The
operation makes an independent snapshot with the receiver's traced intrinsic
TextMetrics prototype, not its mutable public prototype or the operation's
realm. This matches an independently executed Chromium158 cross-realm probe.
Invalid receiver/missing-argument errors still use the operation's realm.
The traced edge survives native realm shutdown without a Realm/Window capture.
The standalone renderer JS bridge keeps its old operation; DOM contexts erase
only its own `measureText` alongside the already-shared gradient operations.
No other context member, text style, restore or renderer file changes.

## Independent proof

```sh
PYTHONPATH=build/python python3 tests/canvas/check_1127.py \
  --main build/1127/main --candidate build/litebird
make -j2 suite SUITE=tests/suites/1127-both-contexts-measure-text.cpp
```

The own suite genuinely fails red on main's own-operation assertion, then passes
on the implementation. It covers descriptor/length/construction, borrowed,
cross-interface, forged and inheriting receivers, prototype replacement and
deletion, conversion order/effects/exceptions, fresh readonly/clone-refusing
snapshots, same-interface cross-realm results after native realm shutdown,
retained snapshots/methods without context retention, bounded garbage collection,
documentless offscreen use and **completed** classic/module workers. A matrix
of two interfaces, two fonts, six baselines and five strings checks all twelve
numbers directly against the renderer, without a browser-number substitution.

| Browser/main/candidate page | Readings | Mended | LOST | Remaining wrong |
| --- | ---: | ---: | ---: | ---: |
| Own receiver/conversion/prototype/realm page | 151 | 38 | 0 | 2 |
| Historical Phase 1019 TextMetrics page, including Phase 1034 additions | 634 | 0 | 0 | 184 |
| Phase 1117 gradient factories | 929 | 0 | 0 | 0 |
| Phase 1108 pattern factories | 110 | 0 | 0 | 0 |

All 360 historical numeric renderer readings and all historical neighbour
answers are unchanged. The own page's two remaining differences are existing
`eval('12n')` SyntaxErrors, one per interface: no BigInt syntax change is hidden
inside the operation repair. Historical numeric differences remain reported,
not converted into new expectations. The own sentinel is reached on all three.

Actual 800x600 own PNG is **480000/480000 exact**, **12800 mended, zero LOST**.
Original instance metric/snapshot cells stay byte-identical; new prototype,
borrowed-owner, receiver-validation and prototype-replacement cells turn green.
The original Phase 1019 metrics, Phase 1117 gradient and Phase 1108 pattern
PNGs are separately **480000/480000 exact**, unchanged from main, zero LOST.
A single visible canvas keeps the operation witness independent of layout.
Raw red/green and independent results: `build/1127/{red-suite,green-suite,
red-oracle,green-oracle,independent}.log`; generated three-way answers and PNGs
are in `build/1127-trial/`, not tracked expectations.

## Isolated costs

```sh
python3 tests/canvas/cost_1127.py --main build/1127/main --candidate build/litebird
```

Nine interleaved measured repetitions plus warmup, one pinned CPU, no other
heavy job. A SHA-identical main-copy control accompanies the candidate. Short
allocating batches call `gc()` between batches; both interfaces are exercised.
Wall times include process startup and collection; checksums agree (800000
measurement, 80000 lookup). Raw results are `build/1127/cost.log`, candidate
binary SHA256 `7c151135d483236486a0270d16f24257d87c708e622af0fec3e36480339df4cd`.

| Workload | Main | Main copy | Candidate |
| --- | ---: | ---: | ---: |
| 8000 measurements + common numeric reads | 0.127820 s | 0.129554 s | 0.130255 s |
| 80000 context operation lookup pairs | 0.082353 s | 0.082495 s | 0.090673 s |

Measurement is nominally **+1.91%**, close to the **+1.36%** copy drift;
lookup is **+10.10%**, versus **+0.17%** drift (about 52 ns per read).
The inherited-lookup cost is real, not called noise. Median peak RSS is
35104 KiB in all six cells. No per-pixel work is added.

## Acceptance

Fresh full normal gates on source `0ed6014` pass **1021 engine suites plus
114 cross-origin checks**. HTML 1973/1973; JS 1154/1158 with no crashes or
timeouts; DOM 678/678; URL 1188/1188; XML 1718/1718; WPT 9570/9824 with
254 listed and zero unlisted failures. All four 1500-page tree lanes,
4000-document XML differential and 3000 round trips pass. The initial XML
differential invocation could not run without lxml in the fresh sandbox;
installing it under ignored build/python and rerunning passes without changes.
Logs: `build/1127/gate-TARGET.log`.

Canonical post-push `make -j2 asan-suite
SUITE=tests/suites/1127-both-contexts-measure-text.cpp` passes alone with no
ASan/UBSan report (`build/1127/asan-suite.log`); LSan is disabled by the target,
while explicit collection/weak-owner checks still run. No sandbox-wide
sanitizer unit/deep run is attempted. Render-conformance and 45016/45016
canvas-data checks pass; strict main/candidate RGBA comparison over 78+41
pages has zero differences/errors at tolerance zero. Surrounding-DOM jsdom
controls are 80/80 on both binaries, using pinned jsdom31 installed in the
fresh sandbox. Logs: `build/1127/{render-conformance,pixel-regression,
body-regression,jsdom-main,jsdom-candidate}.log`.

Exclusive `make fuzz` then passes all seven lanes: 400 parser mutations,
400 pipeline runs, 1927 XML inputs plus 600 mutations, 2400 media cases,
5009 colour inputs, Brotli 53 valid/49 capped/6 invalid plus 2000 mutations,
and network 57 curated plus 150 mutations with 4/4 planted controls caught.
Zero findings/crashes; nothing heavy runs beside fuzzing (`build/1127/fuzz.log`).
The sanitizer engine was built with `make -j2 asan-build` after the focused
suite, before fuzzing. All acceptance is fresh on source `0ed6014`, not
inherited from an earlier phase's successful run.

## Still open

Other context/canvas/Path2D/worker interfaces, state setters and restore,
pattern sources/taint/matrix semantics, gradient interpolation, general
font/shaping/browser numeric metric gaps remain outside this slice. The parent
task is not closed. No unrelated task, published floor or README suite count
is changed. Only the landing session merges.
