# Phase 1108: both context interfaces make patterns

## Second landing return: images without a browsing context

On `05eac5a`, Lander's new asynchronous **pla** page found two LOST among
454 browser readings. Main accepted loaded bytes of an image created by
`createHTMLDocument`, but its bad handling of empty/null repetition accidentally
returned the browser's null in those two cases. Correcting repetition exposed
that old image-usability fault; it still counts as a loss.

The factory now treats an image whose owner document has never had a Window
as unusable, using `Document::has_window()`. It observes this after authored
repetition conversion (which may adopt the image), and still validates the
repetition before returning null. It does not alter `draw_source_from`,
`drawImage`, image loading, canvases from inert documents, or rendering.
The distinction matters: checking for a *live current* browsing realm instead
also rejected a frame's Image created before navigation; the preserved full
async page caught that, and that attempted check was discarded before commit.

The supplied `pla.html`/`pla.js` and timing `t.html`/`t.js` are preserved
verbatim in `tests/canvas/1108-lander-*`. The async browser driver waits for
`pla the end`, rather than using a synchronous snapshot of the output.

```sh
python3 tests/canvas/check_1108_async.py --main MAIN_BINARY --candidate build/litebird
```

The exact returned binary reproduces **454 readings, 394 main differences,
129 candidate differences, 267 mended, 2 LOST**. The repair gives **121
candidate differences, 273 mended, zero LOST**. The expanded native suite
fails on the returned binary's inert-image null assertion and passes after
repair; it covers both contexts, valid/invalid/throwing conversions and the
inert-canvas control. Logs: `build/1108-return/context-{native,async}-{red,green}.log`.
Fresh pat remains **1985/1199 mended/0 LOST**, namespaces **721/375/0 LOST**
(all equal), own factory **110/76/0 LOST** (all equal), and the actual PNG
**480000/480000**, 2048 mended, zero LOST, old control bands unchanged.
On pushed engine repair **`38558db2`**, fresh normal acceptance again passes
1006 engine suites plus 114 cross-origin checks; all HTML/JS/DOM/URL/XML/WPT
floors, tree/XML differentials, render-conformance and canvas-data checks match
the first-return counts below. Strict main/repair PNG regression remains
78+41 pages with zero differences/errors at tolerance 0, surrounding jsdom
80/80 on both. After push, canonical own ASan/UBSan suite passes alone with
no reports, then exclusive `make fuzz` passes all seven lanes with zero
findings/crashes and 4/4 network controls caught. Logs are
`build/1108-return/context-{test,conformance,js-conformance,dom-conformance,url-conformance,xml-conformance,wpt,diff-trees,diff-xml,render-conformance,pixel-regression,body-regression,jsdom,asan-suite,fuzz}.log`.

Fresh exclusive nine-round pinned main/copy/repair cost after fuzz completes
(`context-cost.log`): 10000 snapshots **11.523073 / 9.662835 / 12.526091 ms**;
2000 pattern fills **7.666035 / 6.575151 / 7.352647**; ordinary fills
**0.572327 / 0.561757 / 0.604783**. Snapshot nominal delta is +8.7% vs main,
+29.6% vs identical copy (0.100 microseconds per call vs main); copy drift
is -16.1%. Pattern fill is -4.1% vs main, +11.8% vs copy. The validation
cost is not hidden, and this is not evidence of a speedup or a resolved
per-pixel regression. No renderer code changes. Lander's independent timing
on prior `05eac5a` likewise found equal-work snapshot/fill times even; newly
correct thrown failures cost about 12 microseconds each on that host. Those
prior-head timings do not replace this new-head measurement.
The first-return acceptance below belongs to `e44992ec`.

## Landing return: source identity repair

Lander returned `a0f4d8d`: his wider **pat** page lost **38 of 1985**
answers despite the original 110-answer page being clean. Eight were unloaded
SVG `image` sources: main/browser returned null, ours threw TypeError. Thirty
were SVG-namespace `img`/`canvas` impostors through the newly opened offscreen
factory: the browser and main threw TypeError, ours accepted their spelling.
Main's coincidental correctness still counts. The earlier green evidence below
was insufficient and is historical, not acceptance of that returned head.

After integrating main `d6b9722` as `5919a41a`, repair **`e44992ec`** uses
`is_html_element` for HTML canvas/img sources and namespace-qualified SVG
`image` recognition. It preserves the existing unloaded-SVG null route after
repetition conversion/validation; it does not add loaded SVG-image decoding or
change drawImage. Foreign namespace lookalikes fail before authored conversion.
Only the source admission predicates change in the engine.

The original Lander generator is preserved verbatim in
`tests/canvas/gen_1108_lander_pat.py`; generated pages stay in ignored build/.
The expanded native suite fails on the unrepaired binding's SVG null assertion
and passes on the repair (`build/1108-return/native-{red,green}.log`).
The exact current-main engine was built first with main's sole differing
engine file, DomHtmlBindings.cpp; then the unmodified returned binding and
repaired binding were compiled against the same other current-main objects.
This is not called a full rebuild of the historical returned commit.

```sh
python3 tests/canvas/check_1108_return.py --main MAIN_BINARY --candidate build/litebird
python3 tests/canvas/check_1108.py --main MAIN_BINARY --candidate build/litebird
make -j2 suite SUITE=tests/suites/1108-both-contexts-make-patterns.cpp
```

Against exact main `d6b9722`, Chromium 158:

| Page | Answers | Main differences | Returned differences | Repaired differences | Mended by repair vs main | LOST |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Lander pat, unchanged | 1985 | 1491 | 382 | 292 | 1199 | **0** (returned: 38) |
| New namespace/case/coercion neighbours | 721 | 375 | 198 | 0 | 375 | **0** (returned: 94) |
| Original own factory page | 110 | 76 | 0 | 0 | 76 | **0** |

The namespace page asks both context factories about six local-name spellings
in HTML, SVG, MathML, null and custom namespaces; authored conversion is observed
as well as its result. The original screenshot again improves 477952 to
480000/480000 pixels: 2048 mended, zero LOST, both old control bands unchanged.
Logs: `build/1108-return/{pat-red,namespaces-red,repair-trial,own-trial}.log`.

Pat's remaining 292 differences are 34 unloaded-video answers, 256
non-repeating paint rows, and two pre-existing offscreen reset failures. All
576 old/new candidate paint rows are byte-identical: the admission fix did not
repair or worsen the raster debt. Those residuals are not waived as passes.

Fresh exclusive cost on `e44992ec`, nine pinned interleaved rounds after one
warmup (`build/1108-return/cost.log`), milliseconds:

| Workload | Main | Identical main copy | Repair |
| --- | ---: | ---: | ---: |
| 10000 snapshots | 10.289897 | 11.150041 | 11.554175 |
| 2000 pattern fills | 6.533163 | 7.705869 | 7.039844 |
| 2000 ordinary fills | 0.543916 | 0.572292 | 0.561152 |

Snapshot median is nominally +12.3% vs main (0.126 microseconds each), +3.6%
vs copy; the known validation cost is not hidden. The shared host is noisy:
copy medians drift +8.4%, +18.0%, +5.2%; main's fill range is 6.441–8.128 ms
and the repair's is 6.567–8.066 ms. Thus the nominal +7.8% pattern-fill delta
is not a resolved per-pixel regression; nor is this called an optimization.
No rasterizer/per-pixel code changed. Historical costs below are not new costs.

Fresh normal acceptance on the repair passes **1006 engine suites plus 114
cross-origin checks**. HTML 1973/1973, JS 1154/1158, DOM 678/678, URL 1188/1188,
XML 1718/1718 and WPT 9570/9824 (zero unlisted failures) reproduce their floors.
The four 1500-page tree lanes, 4000-document XML differential/3000 round trips,
render-conformance and 45016/45016 canvas-data checks pass. Strict main/repair
PNG regression is 78+41 pages, zero differences/errors at tolerance 0;
surrounding-DOM jsdom is 80/80 on both. Fresh logs are under
`build/1108-return/`, named for their make targets.

After the repair push, canonical `make -j2 asan-suite
SUITE=tests/suites/1108-both-contexts-make-patterns.cpp` passes alone with no
ASan/UBSan report (`build/1108-return/asan-suite.log`). It includes the expanded
namespace regression and real classic/module workers. LSan is disabled by the
target as usual. No sandbox-wide sanitizer unit/deep run was attempted.

Exclusive `make fuzz` then passes all seven lanes: 400 parser mutations,
400 pipeline runs, 1927 XML inputs plus 600 mutations, 2400 media cases,
5009 colour inputs, Brotli 53 valid/49 capped/6 invalid plus 2000 mutations,
and network 57 curated plus 150 mutations with 4/4 planted controls caught.
Zero findings/crashes (`build/1108-return/fuzz.log`). All acceptance above is
fresh on repaired source `e44992ec`, not inherited from the returned head.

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

## Historical verification before the landing return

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
open. Unsupported video and loaded SVG-image sources, broader pattern-taint handling,
singular/noninvertible and non-repeating sampling, and the general
matrix/mirror/setter issues are not repaired here. The native C++ factory's
internal invalid-repetition null sentinel is unchanged: this binding validates
its WebIDL input before calling it.
