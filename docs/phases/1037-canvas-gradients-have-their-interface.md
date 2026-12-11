# Phase 1037: canvas gradients have their interface

## Landing return: cloneability regression and repair

Lander returned head `11e10d57`: its wider 752-answer trial found **four
LOST** answers, despite the original 427-answer page's zero LOST. A gradient
could be cloned or posted to a worker after its own function property moved
to the prototype. Main and Chromium both refuse it with `DataCloneError`.
The old refusal was coincidental, but removing it was still a regression.
The acceptance below is historical until the repaired-source reruns complete.

The repair gives each DOM gradient intrinsic `CanvasGradientState` host state.
Both existing clone walks already reject non-serializable host state, without
consulting a prototype, class-name string or an artificial own function.
No clone implementation or renderer changes are required. Regression tests
cover all six factories, direct/nested clones, messages, prototype mutation,
getter non-observation, ordinary prototype/tag impostor controls and failed
transfer atomicity. Real classic/module workers also check local clones and
outgoing posts, rather than claiming coverage from the landing page's
ungraded asynchronous tail. `gen_1037_lander.py` preserves the independent
wide generator from Lander's PR comment for reproducible reruns.

Returned head `11e10d57` genuinely fails the new native assertion requiring
`structuredClone(other)` to throw `DataCloneError`
(`build/1037-return-native-red.log`). Repaired source `291831f5` passes the
expanded native suite. The same Lander page, regenerated without changing its
questions and run through `tools/watch/try.sh` against main `ac71d0ad` and
Chromium `158.0.8127.0`, reproduces the return exactly:

| Candidate | Answers | Main differences | Candidate differences | Mended | LOST |
| --- | ---: | ---: | ---: | ---: | ---: |
| Returned `11e10d57` | 752 | 629 | 275 | 358 | 4 |
| Repaired `291831f5` | 752 | 629 | 271 | 358 | **0** |

To reproduce the independent page (after building the main and candidate
binaries named below):

```sh
mkdir -p build/1037-lander/pm
(cd build/1037-lander && python3 ../../tests/canvas/gen_1037_lander.py)
ln -sf "$PWD/build/1037-main" build/1037-lander/pm/litebird
WATCH_SANDBOX="$PWD" WATCH_STATE="$PWD/build/1037-lander" \
  TRY_LOT="$PWD/build/litebird" bash tools/watch/try.sh build/1037-lander/grad
```

Logs: `build/1037-return-lander-{red,green}.log`. The 271 remaining differences
are pre-existing factory-argument and painting gaps, outside this interface
slice. No asynchronous worker-tail answer is counted in those 752 lines.

The expanded own fixture now has **505 answers: 201→454 correct, 253 mended,
zero LOST**. All 48 interpolated-pixel answers remain exactly as main, and
454/457 structural/argument/identity/clone answers match; only the same three
offscreen restored-style reads differ. PNG results remain **9/180→171/180,
162 mended, zero LOST**, with precisely the same 1600 red pixels in that old
restore cell and full browser equality elsewhere
(`build/1037-return-independent.log`).

Fresh isolated costs on `291831f5`, nine interleaved measured rounds after
warmup and the machine to itself (`build/1037-return-cost.log`):

| Workload | Main | Main copy | Repaired | Repaired vs main |
| --- | ---: | ---: | ---: | ---: |
| 80000 creations + two stops + identity | 0.288702 s | 0.296659 s | 0.296724 s | +2.78% |
| 1920000 method lookups | 0.599371 s | 0.589236 s | 0.639241 s | +6.65% |

All peak-RSS medians are 34260 KiB. Copy drift is +2.76%/−1.69%, so the
creation delta is within the control's variation, not an optimization or a
measured regression claim. The method-lookup tradeoff remains real (about
21 ns per read on this run). These fresh costs supersede the historical
`248233b5` costs below; do not compare absolute wall times across sandboxes.

Repaired-source canonical `make -j2 asan-suite
SUITE=tests/suites/1037-canvas-gradients-have-their-interface.cpp` passed after
the source push, alone, with no ASan/UBSan report
(`build/1037-return-asan.log`). As with the original canonical run, LSan is
disabled; the explicit weak-context/heap assertions cover focused lifetime.
The fresh full normal run passes **952 suites plus 114 cross-origin checks**.
All twelve broad gates pass with the same scores/known exceptions recorded
in the historical section below; no expectations or floors changed. Strict
main/repaired PNG comparison passes **119 pages, zero different, zero errors,
tolerance 0**. The unchanged surrounding-DOM jsdom control is **80/80 on both
binaries**. Logs use `build/1037-return-`: `test.log`, `broad.log` and its
per-target logs, `strict{,-body}.log`, `jsdom-{main,candidate}.log`.
Exclusive `make fuzz` also passed all seven lanes, alone: 400 parser
mutations, 400 pipeline runs, 1927 XML round trips + 600 mutations, 2400 media
cases, 5009 colour inputs, Brotli 53 valid/49 capped/6 invalid/2000 mutations,
and network 57 curated + 150 mutations (4/4 planted controls caught). Zero
findings/crashes (`build/1037-return-fuzz.log`).

Lander independently confirmed `grad` **752 answers, 358 mended, zero LOST**
and its new `gclone` **1734 answers, 218 mended, zero LOST** on `f023da91`
against main `879df67`. The latter asks 13 gradient states across 14 clone
sinks plus ordinary-object and neighbour controls. An own rerun of the exact
`gclone` generator on the repaired binary agrees: main 387 differences,
repaired 169, 218 mended, zero LOST (`build/1037-return-gclone.log`). Those
169 remaining differences are pre-existing: absent BroadcastChannel, offscreen
restored stroke-style reads, neighbour serialization, History state cloning
and forged paint acceptance. No asynchronous browser-worker claim is made;
real classic/module-worker clone/post assertions passed in the native suite.

The clone repair itself remains `291831f5`. After a documentation-only
conflict prevented the final CI run from starting, the owner took the PR back
to draft/WIP and merged main `879df67` as `643a4ed6`. Only AGENTS.md and the
normalized task stub conflicted; engine changes merged without a conflict.
Main's task row and suite-count README were retained, with the new offscreen
follow-up row and the full task survey still linked. No PR was self-merged.

Fresh integration checks on `643a4ed6` use a newly built main `879df67` binary:
`grad` **752/358 mended/zero LOST**, `gclone` **1734/218 mended/zero LOST** and
the own fixture **505/253 mended/zero LOST** all reproduce the repaired results.
Raw pixels, known offscreen restore cell and real PNG results stay unchanged.
Native focused tests pass again. Logs: `build/1037-integrated-{native,grad,
gclone,independent}.log`.

A fresh isolated nine-round main/copy/integrated cost run supersedes the
previous tables for the integrated tree (`build/1037-integrated-cost.log`):

| Workload | Main | Main copy | Integrated | Integrated vs main |
| --- | ---: | ---: | ---: | ---: |
| 80000 creations + two stops + identity | 0.296045 s | 0.295618 s | 0.303235 s | +2.43% |
| 1920000 method lookups | 0.598480 s | 0.582293 s | 0.648581 s | +8.37% |

All RSS medians are 34256 KiB; copy drift −0.14%/−2.70%. This run shows a
small creation overhead and the inherited-lookup cost, not a speedup. The
extra intrinsic state allocation is not free. No optimization is claimed.
The canonical own sanitizer passed again on the merged source, alone, with
no ASan/UBSan report; the normal run now passes **955 suites plus 114
cross-origin checks**. All twelve integration broad gates pass with the same
scores/exceptions documented above: JS 1154/1158, DOM 678/678, WPT 9570/9824
with no unlisted failures, render 77/78 + 41/41, Chromium 35 pages/308 boxes,
computed-style ledger exact at 13 existing disagreements, selectors all
5542 questions/18992 answers with zero disagreements. Strict pixels again
pass **119 pages, zero different/errors, tolerance 0**; jsdom controls remain
**80/80 on both**. All seven exclusive fuzz lanes passed again with the same
counts listed above and zero findings/crashes, with no other heavy work
alongside. Logs use `build/1037-integrated-`. Integrated local acceptance is
complete; the final-head CI run and landing session's lot remain before merge.
Only the landing session merges.
The original acceptance below is historical, not evidence that the returned
head was safe.

## What was wrong

DOM HTML/offscreen gradient factories returned plain objects, with a captured
`addColorStop` closure on every object. `CanvasGradient` was not defined in
Window or workers. A borrowed method changed its original gradient instead
of the receiver, and invalid offsets, missing arguments and invalid colours
were silently accepted. This is the CanvasGradient slice of task 1009 and
Roadmap Wave 1 Canvas 2D completion; the rest of task 1009 remains open.

## What changed

The DOM binding exposes a realm-local, nonconstructible `CanvasGradient`
interface with one writable/enumerable/configurable prototype `addColorStop`.
HTML and offscreen linear, radial and conic factory results are upgraded in
place to that prototype, removing the captured own closure but retaining the
existing native paint payload. The factory conversion and renderer paths are
not rewritten. `fillStyle`, `strokeStyle` and save/restore keep object identity.
The method checks the actual native receiver, converts its required finite
double and DOMString arguments in order, checks the offset in double precision,
parses the colour and only then appends the stop. `currentColor` resolves to
black, as required for a gradient rather than an element's computed colour.
Worker globals and `self` expose the same realm's interface.

Only the three JS binding files change; no Canvas2D renderer, compositing,
shaping, general language, CanvasPattern or context-prototype migration.
The older native `CanvasGradient::to_js_value` helper stays as it was for
non-DOM clients; DOM factories wrap its results, with the original factory
stored as a collector-visible function capture.

## Verification

Main `ac71d0ad` is genuinely red at `typeof CanvasGradient === 'function'`
(`build/1037-red.log`), after the suite compiles. The native suite covers all
six HTML/offscreen factories, interface/method descriptors, illegal and
inherited receivers, borrowing across gradients/realms, conversion order,
error nonmutation, style identity, actual paint payloads, mutable prototypes,
collection of discarded gradients and release of a context while paint stays
alive, plus classic/module workers and non-Window globals.

```sh
make -j2 suite SUITE=tests/suites/1037-canvas-gradients-have-their-interface.cpp
# Only after a push, alone:
make -j2 asan-suite SUITE=tests/suites/1037-canvas-gradients-have-their-interface.cpp
PYTHONPATH=build/1037-python-deps python3 tests/canvas/check_1037.py --main build/1037-main --candidate build/litebird
# Alone, interleaved with a copied-main control:
python3 tests/canvas/cost_1037.py --main build/1037-main --candidate build/litebird
```

The independent fixture asks the browser, main and candidate about interface
shape, every factory, receiver and conversion errors, borrowing, style
identity and raw pixel values. A second fixture paints interface outcomes
and real opaque linear/radial/conic gradients into actual PNGs, independently
decoded by Pillow. Existing interpolated-pixel answers must stay unchanged;
any pre-existing browser differences are reported, not hidden.

Native green passes on production source `248233b5`. The independent trial
against main `ac71d0ad` and Chromium `158.0.8127.0` asks 427 questions:
129→376 correct, **247 mended, zero LOST**. All 48 raw interpolated-pixel
answers are unchanged from main (all still differ from Chromium). Of the
379 interface/argument/identity questions, 376 match; exactly three existing
offscreen restored-style identity answers remain wrong. The trial pins their
exact names and main parity rather than allowing arbitrary mismatches.

The real PNG trial improves **9/180→171/180**, 162 mended, zero LOST. The
remaining nine samples are one visibly red offscreen restored-identity cell.
The full 800×600 browser/candidate images agree except exactly its 1600
unchanged red pixels; all three actual opaque-gradient paint controls agree.
Both HTML and offscreen raw interpolated questions record the existing
pixel-centre/interpolation gap. Native offscreen painting does restore the
gradient despite its stale property read. These are pre-existing, not new
gradient changes.
The latter is separately queued in
[task 1037](../tasks/1037-an-offscreen-context-reads-the-wrong-paint-after-restore.md).

Reference WebIDL: WPT `interfaces/html.idl` blob
`fa2daa3b778e321e97e49b1e145a44ab3e13f087` declares an opaque
Window/Worker-exposed `CanvasGradient` with `undefined addColorStop(double
 offset, DOMString color)` and no constructor.

## Isolated costs

Production source `248233b5`, measurement harness `6db5c5e9`. Nine measured
interleaved rounds after a warmup, alone, with an SHA256-identical copied-main
control; GC between short allocating batches. Checksums must exactly prove
80000 gradient creations and 1280000 lookup predicate results respectively.
Times include process startup and GC (`build/1037-cost-final.log`).

| Workload | Main median | Main-copy median | Candidate median | Candidate vs main |
| --- | ---: | ---: | ---: | ---: |
| 80000 gradient creations + two stops + paint identity each | 0.213847 s | 0.207534 s | 0.211069 s | −1.30% |
| 1920000 method lookups on an existing gradient | 0.392852 s | 0.388952 s | 0.416392 s | +5.99% |

All RSS medians are 34248 KiB. Main-copy drift is −2.95%/−0.99%.
The creation difference is inside the control's variation, not a speedup.
The lookup slowdown is the small real cost of an inherited method instead
of an own closure (about 12 ns per read here). No optimization is claimed.
An initial shorter calibration is in `1037-cost.log`; the longer final run
above supersedes it and had the machine to itself.

## Native, sanitizer and regression gates

Canonical `make -j2 asan-suite
SUITE=tests/suites/1037-canvas-gradients-have-their-interface.cpp` passed after
the push, alone, with no ASan/UBSan report (`build/1037-asan-suite.log`). The
canonical command disables LSan; explicit weak-context and heap-cell tests
supply the focused lifetime assertions. Production source remains `248233b5`.

- Full normal run: **952 suites plus 114 cross-origin checks**, zero failures
  (`build/1037-test.log`).
- Twelve broad targets passed their gates: HTML 1973/1973; JS 1154/1158
  (everyday 90/90); DOM 678/678 (everyday 68/68); URL 1188/1188;
  XML 1718/1718 with 261 canonical forms; WPT 9570/9824, all 254 failures
  listed and none unlisted.
- Four tree differential modes, 1500 pages each, zero corrected-reference
  differences. XML differential: 4000 documents, zero differences; 3000
  round trips all equal.
- Render conformance: 77/78 with one existing recorded failure; body-origin
  41/41; data-URL checks 45016/45016. Chromium layout: 35/35 pages,
  308 boxes. Computed-style ledger remains exact with 13 existing differences.
  Selectors: 5542 questions/18992 answers, zero disagreements/cascade drift.
- Strict main/candidate PNG comparisons: **119 pages, zero differing pixels,
  zero errors, tolerance 0** (`build/1037-strict{,-body}.log`).
- Surrounding canvas DOM control through jsdom: **80/80 lines equal on both
  binaries** (`build/1037-jsdom-{main,candidate}.log`), reusing Phase 1001's
  control without edits. jsdom has no canvas backend and is not the gradient
  oracle.

Logs: `build/1037-broad.log` and its per-target logs. No existing expectations,
floors or ledgers were relaxed. Exclusive `make fuzz` passed all seven lanes,
with no other heavy check/build/timing alongside it: 400 parser mutations,
400 pipeline runs, 1927 XML round trips + 600 mutations, 2400 media cases,
5009 colour inputs, Brotli 53 valid/49 capped/6 invalid/2000 mutations and
network 57 curated + 150 mutations (4/4 planted controls caught). Zero
findings/crashes (`build/1037-fuzz.log`).

A final run through the landing session's own `tools/watch/try.sh` on the same
427-question page confirms **247 mended, zero LOST**; 51 existing differences
are the same 48 interpolated pixels and three offscreen restore reads
(`build/1037-watch-trial.log`). These initial measurements used `248233b5`.
That narrower acceptance missed the four clone regressions found by Lander;
the repair and its fresh acceptance above supersede it. The owner does not
self-merge.
