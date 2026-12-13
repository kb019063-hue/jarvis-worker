# Phase 1108: both context interfaces make patterns

## What was wrong

The remaining Canvas 2D interface work in ROADMAP.md Wave 1 includes the
factory as well as its product. Phase 1068 gave CanvasPattern its interface,
but HTML contexts still owned a bound `createPattern` closure and offscreen
contexts had none. An offscreen canvas was not an accepted pattern source.
The HTML factory returned null for non-sources and invalid repetitions,
including the empty string, and did not perform observable DOMString
conversion. Phase 280's tests explicitly asserted those incorrect nulls.

## What changed

Each context interface now has its own shared `createPattern` method (length
2, writable/enumerable/configurable), with the existing intrinsic context and
owner-slot brands. It accepts only that interface's receiver, including after
prototype removal, not an inheriting object, prototype or the other context
interface. No per-context closure retains the receiver.

The binding accepts the engine's HTML canvas/image and ImageBitmap sources,
and adds OffscreenCanvas sources without changing drawImage's dispatch.
A contextless canvas is read without locking its context kind. Argument count
and source conversion precede repetition conversion. The latter uses
`[LegacyNullToEmptyString] DOMString`: null and empty mean repeat, explicit
undefined does not. Authored conversion exceptions propagate. Zero-size
canvases and detached bitmaps throw InvalidStateError after conversion but
before invalid-repetition SyntaxError; unloaded images return null only after
repetition validation. Reentrant conversions that resize a source or close a
bitmap are checked against the resulting state, not the earlier bitmap.

The existing native factory still owns pixel snapshotting. Results retain the
realm's CanvasPattern prototype and intrinsic clone refusal. The factory
copies the source's origin-clean flag into the existing pattern payload; this
does not repair the older general pattern-taint consumption gap. Raster
sampling, transforms, compositing, state mirrors and other context members
are unchanged. Only the incorrect Phase 280 factory-input assertions change.

## Verification

Engine source `3e80cb6`, actual-PNG fixture `e96ff51`, against main
`57654dcc39a603a4ff7b0a8fbf00ce5de8f63cec`. The normal engine binary is unchanged
between those two candidate commits.

```sh
make -j2 all
make -j2 suite SUITE=tests/suites/1108-both-contexts-make-patterns.cpp
python3 tests/canvas/check_1108.py --main MAIN_BINARY --candidate build/litebird
python3 tests/canvas/cost_1108.py --main MAIN_BINARY --candidate build/litebird
```

`check_1108.py` needs Pillow and the browser dependencies installed by
`tools/watch/chrome.sh`. Its script trial has **110 answers: 76 mended,
zero LOST, candidate exactly matches Chromium 158**. The real PNG, independently
screenshotted by Chromium, improves **477952 to 480000 / 480000 pixels**:
**2048 mended, zero LOST**. Both pre-existing 32x32 control bands are unchanged.
This is actual painting, not solely successful getImageData calls.

The own normal suite passes in Window, documentless interpreters, and real
classic/module workers. It also checks source snapshot independence, clone
refusal, borrowed/wrong receivers, mutation during conversion, authored shadows
and weak receiver lifetime with a retained shared method. The full normal run
passes **1001 suites and 114 cross-origin checks**.

After the source push, canonical `make -j2 asan-suite
SUITE=tests/suites/1108-both-contexts-make-patterns.cpp` also passes, alone,
with no ASan/UBSan report (`build/1108-asan-suite.log`). LSan is disabled by
that target as usual; the explicit weak-context assertion covers the focused
retained-method lifetime. No sandbox-wide sanitizer unit or deep run was
attempted; those belong to the lot's CI.

| Local gate | Result |
| --- | --- |
| HTML conformance | 1973/1973 |
| JavaScript conformance | 1154/1158, no crashes/timeouts |
| DOM conformance | 678/678 |
| URL conformance | 1188/1188 |
| XML conformance | 1718/1718 |
| WPT | 9570/9824, zero unlisted failures |
| diff-trees | 4 x 1500, zero differences from corrected parse5 |
| diff-xml | 4000 documents, zero DIFFER; 3000 identical round trips |
| render-conformance | 78/78 accounted for (one recorded failure), 41/41 body pages |
| canvas_to_data_url | 45016/45016 checks |
| strict main/candidate PNG regression | 78 + 41 pages, zero differ/errors, tolerance 0 |
| surrounding-DOM jsdom control | 80/80 on main and candidate |

The first diff-xml invocation found no lxml installed. Installing it into the
ignored `build/python` and rerunning with `PYTHONPATH=$PWD/build/python` passes;
no expectation or floor changes. Logs are `build/1108-TARGET.log`,
`build/1108-trial.log`, `build/1108-pixels.log`, the two `*regression.log` files,
and `build/1108-jsdom-{before,after}.log`.

Cost was measured exclusively on one pinned CPU: one warmup, nine interleaved
rounds of main / identical main-copy / candidate, with GC between bounded
loops. `build/1108-cost.log` records raw values and binary SHA256s.

| Workload | Main ms | Main copy ms | Candidate ms |
| --- | ---: | ---: | ---: |
| 10000 2x2 pattern snapshots | 14.998349 | 14.698325 | 16.600895 |
| 2000 8x8 pattern fills | 12.377296 | 12.234833 | 11.681945 |
| 2000 8x8 ordinary fills | 0.799294 | 0.787651 | 0.797015 |

The new branded factory and validation have a **real creation cost** of about
10.7%, or 0.160 microseconds per snapshot here, beyond copy drift (-2.0%).
This is not called noise or an optimization. Pattern fills and ordinary fills
show no slowdown in this bounded trial; no general rendering speedup is
claimed. Neither the rasterizer nor its per-pixel path changed.

Exclusive `make fuzz` passes all seven lanes, after the sanitizer suite:
400 parser mutations; 400 pipeline runs; 1927 XML inputs and 600 mutations;
2400 media cases; 5009 colour inputs; Brotli 53 valid, 49 capped, 6 invalid
and 2000 mutations; network 57 curated plus 150 mutations, with 4/4 planted
faults caught. Zero findings/crashes (`build/1108-fuzz.log`). The committed
`check_1108.py` helper reproduces the 110-answer and actual-PNG results
(`build/1108-independent.log`); `cost_1108.py --repeats 1` also passes as a
harness smoke test, not a replacement for the nine-round cost above.

## Still open

All other context/canvas/Path2D/worker interfaces in the parent task remain
open. Unsupported video/SVG-image sources, broader pattern-taint handling,
singular/noninvertible and non-repeating sampling, and the general
matrix/mirror/setter issues are not repaired here. The native C++ factory's
internal invalid-repetition null sentinel is unchanged: this binding validates
its WebIDL input before calling it.
