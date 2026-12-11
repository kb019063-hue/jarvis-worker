# Phase 1043: an offscreen context reads its restored paint

## Landing return: a borrowed method restored the captured context

Junco returned `4d31ee1`: a second independent receiver/property page found
**five LOST answers out of 169**, despite the earlier 385-line page's zero
LOST. After x and y save different paints, `x.restore.call(y)` must restore y.
The old bound native closure restored x, but main's stale x mirror happened
to keep the browser-correct read. Synchronizing that bound x mirror lost it.
Invalid undefined/null/plain/number receivers exposed four more such losses.

Repair `f540cbd8e` resolves and validates the actual receiver for both save
and restore, using that offscreen context's own native and mirror stacks.
Neither function captures its construction context. Invalid, HTML-context and
prototype-only receivers throw before touching either stack. A detached
method therefore does not retain its construction context; explicit weak
lifetime tests cover that change. The new native borrowed-restore assertion
genuinely fails returned source (`build/1043-receiver-native-red.log`) and
passes the repair (`build/1043-receiver-native-green.log`). Chromium separately
confirms the HTML receiver refusals.

The exact two independent Junco pages are preserved in
`tests/canvas/1043-{restore-controls,receiver-edges}.{html,js}`. Repaired reruns:
**385 lines /24 mended /zero LOST**, and **169 lines /17 mended /zero LOST**.
The own fixture remains **369 lines /16 mended /zero LOST**, and its one
whole 800×600 screenshot still matches Chromium exactly (8192 changed/mended
pixels are pixels, not independent cases). The independent pages reach their
end markers. Remaining 76/15 lines are pre-existing descriptor/property-shape,
colour, pattern-tag and interpolation gaps, not silently accepted new losses.
Logs: `build/1043-repaired-{restore-controls,receiver-edges,independent}.log`.

Fresh source-`f540cbd8e` acceptance is complete. Canonical own-suite sanitizer
passes with no ASan/UBSan report; full normal passes 960 suites +114
cross-origin checks. All eight broad conformance/differential targets pass
with the same scores below. Strict 78+41 page PNG comparison is unchanged,
zero errors/tolerance; old 752/505 gradient controls each mend three answers
with zero LOST, and the surrounding jsdom control is still 80/80. Exclusive
seven-lane fuzz passes again with zero findings. Logs:
`build/1043-repaired-{asan,test,conformance,js-conformance,dom-conformance,
url-conformance,xml-conformance,wpt,diff-trees,diff-xml,strict,strict-body,
grad,old-interface,jsdom,fuzz}.log`. Nothing else ran beside final fuzz/costs.

Fresh nine-round interleaved costs, after warmup (`build/1043-repaired-cost.log`):

| Workload | Main | Main copy | Receiver repair | Repair vs main |
| --- | ---: | ---: | ---: | ---: |
| 8000 offscreen context creations | 0.500488 s | 0.497635 s | 0.515878 s | +3.08% |
| 40000 save/change/restore cycles | 0.105403 s | 0.103476 s | 0.115425 s | +9.51% |

All peak-RSS medians are 34352 KiB. Copy drift is −0.57%/−1.83%; this run
shows creation and receiver/synchronization overhead, not a speedup. The
restore-cycle cost is about 251 ns/cycle above main in this fixture. These
costs supersede the historical pre-return table below.

To reproduce the exact independent pages after the main/candidate build:

```sh
mkdir -p build/1043-junco/pm
ln -sf "$PWD/build/1043-main" build/1043-junco/pm/litebird
for stem in restore-controls receiver-edges; do
  cp tests/canvas/1043-$stem.html build/1043-junco/$stem.html
  cp tests/canvas/1043-$stem.js build/1043-junco/$stem.js
  WATCH_SANDBOX="$PWD" WATCH_STATE="$PWD/build/1043-junco" \
    TRY_LOT="$PWD/build/litebird" bash tools/watch/try.sh build/1043-junco/$stem
done
```

The older acceptance below is historical, not a substitute for these reruns.

## What was wrong

Wave 1's Canvas 2D completion includes the values scripts read back, not
only native pixels. Offscreen contexts exposed the renderer's bare
`save()`/`restore()` closures, while their own JS `fillStyle`/`strokeStyle`
properties shadowed native live reads. Restoring a saved gradient or pattern
painted correctly but returned the intervening colour. All three gradient
factories reproduced it. The native regression suite genuinely failed on
unchanged source at the first restored-object identity assertion
(`build/1043-red.log`, baseline binary from `d71ee55d`).

## What changed

Only the offscreen binding path changes. `OffscreenPaintMirrors` keeps two
object-paint mirrors beside the native state stack. Native stack depth governs
successful pushes, the 256-frame cap and empty pops. Object paints retain
exact identity; ordinary colour/width/composite mirrors stay unchanged. Restore writes existing ordinary engine mirror slots
directly, never reparses a colour or mutates restored native paint. Deleted
slots stay deleted. Explicit author property definitions are tracked and
left alone, including accessors and nonconfigurable data properties.

The saved mirror frames are traced through the context's host state. The
methods resolve their actual offscreen receiver; neither carries an opaque
JS/native ownership edge to its construction context. Resizing clears the
native and mirror stacks together. No rasterizer, gradient/pattern interface,
factory conversion, compositor, general JS property operation or HTML
context synchronization implementation changes.

A first one-line reuse of the HTML synchronization helper was **rejected**:
the first 66-answer independent trial mended 16 but lost seven answers. It
made translucent paints opaque and erased author-defined own shadows. The
robust offscreen binding replaced that cut; the HTML defects are deliberately
left visible in the reference fixture and recorded as a separate
[task](../tasks/1043-html-restore-rewrites-colours-and-own-shadows.md).

## Verification

The earlier wider synchronizer (`2ff331f`) passed the native/sanitizer suite
and mended 202 of 366 independent script answers, but an expanded 369-answer
trial **rejected it**: invalid saved colour, nonpositive width and unknown
composite operation each lost a main answer that matched Chromium by
coincidence. Restoring native fields did not mean their mirrors could safely
be rewritten. The final strategy is therefore bounded to the task's restored
object paints. A new [ordinary mirror task](../tasks/1043-offscreen-colour-mirrors-remain-stale.md)
records that separate work and keeps all three controls in the fixture.

Pre-return source `e94afe9` passed its focused normal and canonical sanitizer
suite (`build/1043-bounded-{native,asan}.log`, ASan/UBSan clean; canonical
LSan disabled). The genuine unchanged-source native red remains recorded in
`build/1043-red.log`. Against unchanged main `d71ee55d` and Chromium
`158.0.8127.0`, the final independent fixture reports:

| Exact comparison | Main correct | Candidate correct | Mended | LOST |
| --- | ---: | ---: | ---: | ---: |
| Script answers | 160/369 | 176/369 | 16 | **0** |
| Actual PNG pixels | 471808/480000 | 480000/480000 | 8192 | **0** |

Log: `build/1043-bounded-independent.log`. The remaining 193 script
differences are 186 ordinary colour reads and the seven HTML alpha/shadow
controls, all unchanged from main. The complete PNG copies raw native paint
with `getImageData`/`putImageData`, rather than choosing a success colour.
Its native paint/alpha rows are byte-identical on all three implementations.
It avoids the older unsupported OffscreenCanvas-as-drawImage-source path
explicitly excluded by Phase 1001. There is no pixel tolerance.

The unchanged Phase 1037 own interface fixture gives **505 answers, three
mended, zero LOST**, with all 48 interpolated-pixel answers unchanged. The
independent Lander generator gives **752 answers, three mended, zero LOST**;
only the offscreen restored identities change. Logs:
`build/1043-bounded-{old-interface,grad}.log`. Real classic/module worker
coverage is in the native suite; no asynchronous tail is counted as a
browser worker result.

Pre-return broad checks passed **960 native suites plus 114 cross-origin
checks**, HTML 1973/1973, JS 1154/1158 (fixed everyday 90/90), DOM 678/678
(fixed everyday 68/68), URL 1188/1188, XML 1718/1718, WPT 9570/9824 with
254 listed failures and zero unlisted, four 1500-page tree differentials,
and XML 4000-document differential + 3000 round trips. Strict rendering:
**119 pages, zero different, zero errors, tolerance zero**. Surrounding-DOM
jsdom controls are **80/80 on both binaries**. Logs are
`build/1043-bounded-*.log` and `build/1043-jsdom-{main,candidate}.log`.
Missing local Pillow, lxml and jsdom dependencies were installed in ignored
build directories; no expected result or floor was changed.

Exclusive `make fuzz` passes all seven lanes on final source: 400 parser
mutations, 400 pipeline runs, XML round trips/mutations, 2400 media cases,
5009 colour inputs, Brotli 53 valid/49 capped/6 invalid/2000 mutation inputs,
and network 57 curated +150 mutations with 4/4 planted controls caught.
Zero findings/crashes (`build/1043-bounded-fuzz.log`). Nothing else ran beside
that fuzz run, or beside the following historical costs.

Isolated costs on source `e94afe9`, nine interleaved measured rounds after
warmup, with an identical main-copy control (`build/1043-cost.log`):

| Workload | Main | Main copy | Candidate | Candidate vs main |
| --- | ---: | ---: | ---: | ---: |
| 8000 offscreen context creations | 0.500853 s | 0.486119 s | 0.511863 s | +2.20% |
| 40000 save/change/restore cycles | 0.096428 s | 0.096956 s | 0.106269 s | +10.21% |

All peak-RSS medians are 34312 KiB. Copy drift is −2.94%/+0.55%; creation
cost is within that control's variation, while the restore synchronization
has a measurable cost (about 246 ns per cycle in this fixture). No speedup
is claimed. Batches are bounded, use tiny bitmaps and collect between them.

Reproducible commands (build the named main binary before applying this patch):

```sh
make -j2 all
make -j2 suite SUITE=tests/suites/1043-offscreen-restores-its-paint.cpp
make -j2 asan-suite SUITE=tests/suites/1043-offscreen-restores-its-paint.cpp
python3 -m pip install --target build/1043-python-deps Pillow==12.0.0
PYTHONPATH=build/1043-python-deps python3 tests/canvas/check_1043.py --main build/1043-main --candidate build/litebird
python3 tests/canvas/cost_1043.py --main build/1043-main --candidate build/litebird
```

The native suite covers gradients from all three factories, patterns made by
an HTML context and used by either context type, fill and stroke identity
and pixels, nested/empty/capped stacks, same-value resize, translucent colour
state, explicit property shadows/deletions, GC-only saved object retention,
unbound method lifetime, clone-brand controls and documentless/classic/module
worker contexts. Offscreen `createPattern()`/`reset()` exposure is not added
in passing.

## Still open

The HTML helper's pre-existing alpha/shadow defects, ordinary canvas colour/width/composite
readback and invalid-setter behavior, factory conversion gaps, interpolated
gradient pixel-centre differences and wider Canvas 2D completion remain open.
This phase does not claim a rasterization improvement or a speedup.
