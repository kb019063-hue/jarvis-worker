# Phase 1117: both context interfaces make gradients

## Scope and baseline

This is ROADMAP Wave 1 Canvas 2D completion's bounded gradient-factory slice,
from the still-open context-interface task. Exact baseline is main `04a9c9e`
(the merged Phase 1108), built before engine edits as `build/1117/main`.
Engine source is `8303c01`; later fixture/document commits do not change it.

CanvasGradient already had its interface, shared addColorStop and intrinsic
clone refusal. Its three producers still lived on each HTML/offscreen context,
with a wrapper calling a captured-owner renderer closure. Prototype patching
found no method; a saved operation ignored its receiver. Missing arguments
silently became zero, linear/radial factories accepted non-finites, and negative
radial radii produced paints. The old conic bridge checked finiteness only
*after* narrowing a finite IDL double to float.

## Change

Shared enumerable/configurable/writable `createLinearGradient` (length 4),
`createRadialGradient` (6) and `createConicGradient` (3) operations are installed
on both context prototypes. Each validates its own interface's native receiver
before required-count checking or authored conversion, then converts IDL doubles
left-to-right, rejecting each non-finite before visiting the next argument.
Radial radius range checks happen after all six conversions, in double precision:
`-1e-300` is negative even when native float narrowing would erase its sign.

The existing native factory still supplies the paint. The returned object is
made directly with CanvasGradientState and the same gradient payload; no
per-object addColorStop or factory-upgrade closure is needed. The DOM context
removes only the renderer bridge's three legacy own factory properties.
Renderer-only consumers keep their existing bridge; no renderer file changes.

The independent cross-realm trial caught an important detail before acceptance:
a borrowed method makes a gradient in the **receiver context's** relevant realm,
not the method's realm. A traced hidden intrinsic-prototype edge on the context
preserves that identity after authored prototype mutation, frame navigation,
frame removal or native realm shutdown, without a native Realm/Window capture.
TypeError and DOMException failures still belong to the called operation's realm.

Conic angles larger than 1e6 in magnitude are reduced modulo a turn *before*
narrowing to native float. A finite double can overflow float, or have an ULP
larger than a turn: passing it to the existing repeated-turn sampler could stop
a fill forever. Ordinary angles retain their previous native representation.
This bounded factory normalization is not a general interpolation/raster repair. The focused `1117-large-conic.js` proof
ends at its sentinel with exact red pixels in Chromium and the candidate;
unchanged main times out with status 124 after two seconds on angle 1e10
(`build/1117/large-conic-{main,candidate,chrome}.log`).

## Independent proof

```sh
PYTHONPATH=build/python python3 tests/canvas/check_1117.py \
  --main build/1117/main --candidate build/litebird
make -j2 suite SUITE=tests/suites/1117-both-contexts-make-gradients.cpp
python3 tests/canvas/check_1108_return.py --main build/1117/main --candidate build/litebird
python3 tests/canvas/check_1108_async.py --main build/1117/main --candidate build/litebird
```

Chromium reference is 158. The generated readings are equality comparisons,
not an expectation file rewritten from the candidate. A sentinel is required.

| Page | Readings | Mended | LOST | Remaining wrong |
| --- | ---: | ---: | ---: | ---: |
| Own factory/prototype/receiver/coercion/realm page | 929 | 502 | 0 | 0 |
| Original Phase 1037 gradient page | 505 | 0 | 0 | 48 |
| Original Lander gradient page, unchanged generator | 752 | 248 | 0 | 16 |
| Original Phase 1108 factory page | 110 | 0 | 0 | 0 |
| Phase 1108 asynchronous pla | 454 | 0 | 0 | 121 |

All 48 original numeric interpolation readings are byte-identical to main.
The 16 remaining Lander gradient differences are eight per context: two bad
fillStyle-admission/readback answers and six existing no-stop/zero-length/
interpolation/transform paint answers. They are not called passes or hidden.
The Lander generator's asynchronous worker tail is not counted in its 752
synchronous browser readings: real classic/module worker completion is asserted
separately by the native suite.

Actual 800x600 PNG: **480000/480000 pixels exact**, **4800 mended, zero LOST**.
Both original instance-door control bands are unchanged; six new prototype-door
cells per context use the same constant native ramps. The original Phase 1037
gradient and Phase 1108 pattern PNGs are separately **480000/480000 exact**,
byte-identical to this main, zero LOST. A single visible canvas
keeps this factory witness independent of multi-element layout. A preliminary
two-canvas page exposed pre-existing block-canvas placement divergence; no
layout code or exception in the production code was added to hide it.

The own native suite genuinely fails on unchanged main's own-method assertion
(`build/1117/native-red.log`), then passes on the implementation. It covers
required arguments, receivers/prototype mutation, finite/order/range failures,
clones, paint identity and independent returns, context collection while retaining a
method/paint, relevant-realm identity after native realm shutdown, huge conic
angles, documentless offscreen use and completed classic/module workers.
Raw focused results: `build/1117/{independent,pattern-neighbours,pattern-async,native-green}.log`.

## Isolated costs

```sh
python3 tests/canvas/cost_1117.py --main build/1117/main --candidate build/litebird
```

One pinned core; warmup plus nine interleaved rounds; no concurrent heavy work.
Wall time includes process startup and explicit between-batch collections;
identical-main copy is a control. RSS medians are all 34940 KiB. Raw SHA256s,
rounds and medians are in `build/1117/cost.log`.

| Workload | Main | Main copy | Candidate |
| --- | ---: | ---: | ---: |
| 12000 factories + two stops + paint identity, all six doors | 0.078560 s | 0.076301 s | 0.084609 s |
| 240000 context factory lookups | 0.246977 s | 0.248141 s | 0.265478 s |

Creation is nominally **+7.70%**, about **0.504 microseconds per call**;
lookup **+7.49%**, about **77 ns per read**. Copy drift is -2.88%/+0.47%.
The cost of validation and inherited lookup is real, not called noise or a
speedup. There is no per-pixel work added by this change.

## Acceptance

Fresh full normal acceptance on pushed source `8303c01` passes **1007 engine
suites plus 114 cross-origin checks**. HTML 1973/1973, JS 1154/1158 (no crashes
or timeouts), DOM 678/678, URL 1188/1188, XML 1718/1718, and WPT 9570/9824
(254 listed failures, zero unlisted) retain their floors. All four 1500-page
tree lanes, 4000-document XML differential and 3000 round trips pass.
Render-conformance and 45016/45016 canvas-data checks pass. Strict main/repair
PNG comparison is 78+41 pages, zero differences/errors at tolerance zero;
surrounding-DOM jsdom controls are 80/80 on both. The jsdom comparison was
rerun after installing the pinned 31.0.0 dependency; its first attempt did
not run because the fresh sandbox had no build/jsdom, not because of a DOM
mismatch. Logs under `build/1117/` are named for the make targets, plus
`pixel-regression.log`, `body-regression.log` and `jsdom.log`.

Canonical post-push `make -j2 asan-suite
SUITE=tests/suites/1117-both-contexts-make-gradients.cpp` passes alone, with no
ASan/UBSan report (`build/1117/asan-suite.log`). LSan is disabled by the target;
the explicit weak-owner and collection assertions still pass. It includes
completed classic/module workers and the ended-frame relevant-realm case.
No sandbox-wide sanitizer unit/deep run is attempted. Exclusive `make fuzz`
then passes all seven lanes: 400 parser mutations, 400 pipeline runs, 1927
XML inputs plus 600 mutations, 2400 media cases, 5009 colour inputs, Brotli
53 valid/49 capped/6 invalid plus 2000 mutations, and network 57 curated plus
150 mutations with 4/4 planted controls caught. Zero findings/crashes; no
competing heavy work ran (`build/1117/fuzz.log`). All acceptance is fresh on
source `8303c01`, not inherited from an older task's successful run.

## Still open

Other context/canvas/Path2D/worker interfaces, general state setter and restore
semantics, unsupported pattern sources, taint propagation, general matrix
precision and gradient interpolation/no-stop/zero-length behavior are not part
of this slice. The parent task remains open. No unrelated phase or baseline
floor is changed. Only the landing session merges.
