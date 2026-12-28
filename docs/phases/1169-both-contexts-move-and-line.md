# Phase 1169: both contexts move and line

**Revision history:** the verification through `f8cc3362` and first return
below describes the original source `68fd1d6`. Junco rejected the docs-only
head `e166a74b`. The current source follow-up is described under **Second
return: repair the three lifecycle losses**; it requires zero losses, not a
ledger waiver. Original timings/acceptance below are historical, not fresh
measurements for that changed source.

## What was wrong

HTML and offscreen 2D contexts had captured own `moveTo` and `lineTo`
closures, absent from their prototypes. Borrowing used the original context,
unbranded receivers were accepted, missing arguments were ignored, and numeric
conversion did not run JavaScript ToNumber in WebIDL order. This is only the
coordinate-operation slice of ROADMAP Wave 1 Canvas 2D completion and the
canvas-interface parent task; the parent is not closed.

## What changed

`src/js/DomHtmlBindings.cpp` installs shared length-two nonconstructible
operations on both realm-local prototypes. Each validates actual native context
plus the interface's owner slot before requiring arguments or converting them.
Then x and y are converted in order using `to_double`/ToNumber, and the existing
native move or line method is called. Extra arguments are ignored.

CanvasPath uses **unrestricted double**, not finite double: non-finite x does
not skip y's conversion, and the unchanged native implementation ignores a
non-finite pair. Numeric narrowing remains the existing float representation.
Authored conversion may change path/transform/state before the native call.
Only the two legacy closures are removed from DOM contexts; renderer code,
standalone bridge, geometry, precision and other operations are untouched.

## Verification

Baseline `b6d455b560e6eb877fafd9a8a6ba0a1815006e8a`, source `68fd1d6`,
Chromium 158 through the repository's `tools/watch/chrome.sh`.

```
make -j2 all
make -j2 suite SUITE=tests/suites/1169-both-contexts-move-and-line.cpp
PYTHONPATH=build/python python3 tests/canvas/check_1169.py \
  --main build/1169/pm/litebird --candidate build/litebird
```

Retain main's binary before changing source as `build/1169/pm/litebird`.
The own suite fails on main at its first shared-operation assertion, passes
with the source. It checks identity/descriptors/construction, forged/inheriting/
cross-interface receivers, receiver-before-arity-before-conversion, ignored
extras, left-to-right conversion even with non-finites, thrown object identity,
number hints and valueOf/toString fallback, prototype mutation/deletion,
borrowing, path mutation during conversion, native stroke/transform behavior,
cross-realm/retained-receiver calls, GC reclamation, documentless offscreen,
and **completed classic and module worker messages**, errors and termination.

### Browser trials

The own page has **269 readings, 156 mended, zero LOST, zero remaining
wrong**. It includes 88 numeric vectors across two methods/two interfaces;
80 are unchanged primitive-coordinate controls. The eight `undefined` and
numeric-array vectors improve through IDL conversion. Twelve further native
subpath/save/transform/closure/pixel state readings are unchanged: **92
unchanged native numeric/state controls** in total. Non-finite admission and
float storage are retained; no geometry/precision repair is claimed.

All six historical answer maps are byte-for-byte unchanged from main: boundary
143, dash143, measurement151, TextMetrics634 (including360 metric numbers),
gradient929 and pattern110 readings. Their existing browser disagreements
remain, respectively,0/3/2/184/0/0; nothing is lost on those pages.

All seven actual PNGs agree with Chromium in480000/480000pixels. The own
coordinate PNG mends32000pixels with0LOST, keeping its320×20 native path/stroke
band byte-identical to main; all six historical PNGs are byte-identical to
main and exact against Chromium. Offscreen pixels use `getImageData` and
`putImageData`, not the separate unsupported `drawImage(OffscreenCanvas)` door.

### Controlled costs

Run alone, pinned to one core, one warmup plus17 measured rotations of main,
byte-identical main-copy and candidate (source `68fd1d6`):

```
python3 tests/canvas/cost_1169.py --main build/1169/pm/litebird \
  --candidate build/litebird --repeats 17
```

| Work | Main median | Main-copy median | Candidate median | Candidate vs main |
|---|---:|---:|---:|---:|
|160000 numeric move/line pairs, both interfaces|0.265443454s|0.260900888s|0.306779989s|+15.573%|
|16000 native closed-rectangle strokes, both interfaces|0.567169250s|0.575027894s|0.577780707s|+1.871%|

Main-copy differs -1.711%/+1.386%. The coordinate pair adds about0.258us per
pair (two receiver-checked and converted calls); stroke about0.663us each.
Median RSS35308KiB in all six cells, checksums160000/16000agree. These are
measured costs, not a claim of zero overhead. Short batches call `gc()`.

### Focused sanitizer

After push `1352675`, the canonical command
`make -j2 asan-suite SUITE=tests/suites/1169-both-contexts-move-and-line.cpp`
passed, no ASan/UBSan report. The target disables leak detection. No
sandbox-wide sanitizer suite, `make asan`, `asan-unit` or `make deep` was run.

### Strict render and exclusive fuzz

```
make diff-render BEFORE=build/1169/pm/litebird AFTER=build/litebird
make diff-render BEFORE=build/1169/pm/litebird AFTER=build/litebird \
  DIFF_RENDER_ARGS='--suite tests/render/body-origin.json'
ASAN_OPTIONS=detect_leaks=0 make -j2 BUILD_DIR=build-asan \
  CXXFLAGS='-std=c++20 -O1 -g -fno-var-tracking -Wall -Wextra -Iinclude -MMD -MP -fsanitize=address,undefined -fno-omit-frame-pointer' fuzz
```

Strict rendering:78+41pages,zero differences,zero errors,tolerance0, including
the recorded browser disagreement rather than excluding it.

With nothing else running beside the fuzz target, all seven sanitizer lanes
passed:400 parser mutations;400 pipeline runs;1927 XML documents+600mutations;
2400 media;5009colour;Brotli53valid49cap6invalid+2000mutations;network57curated+
150mutations, **4/4 planted faults caught**. Zero findings/crashes/sanitizer
reports. `check_suites.py`, `check_docs.py --base origin/main` and
`make check-numbers` pass; README's suite count is left to the landing session.
All planned local acceptance is complete. The lifecycle classification/record
condition below remains explicit: green gates alone do not grant that decision.

### Normal regression gates

Source `68fd1d6` passed locally:

- `make -j2 test`:1055 engine suites plus114 cross-origin checks, zero failures.
- HTML1973/1973, JavaScript1154/1158 plus90/90 probes, DOM678/678 plus68/68
  probes, URL1188/1188, XML1718/1718; no crash or timeout.
- `make wpt`:9570/9824,254 listed failures,zero unlisted.
- `make diff-trees`:four1500-page lanes,zero corrected-parse5 differences.
- `PYTHONPATH=build/python make diff-xml`:4000 differentials,zero DIFFER;
  3000 unchanged round trips.
- `make render-conformance`:77/78 plus41/41,one recorded RTL-inline failure,
  45016/45016 canvas checks. No floor/expectation changed.

### Removed-frame control — classification required before landing

`tests/canvas/1169-removed-frame.js`, with the ordinary coordinate HTML, gives
**17 readings, 7 mended, 3 LOST**. No row is excluded or called standard-leading.
Saved unaffected `rect`, `bezierCurveTo` and `isPointInStroke` read native path
state after removal, rather than counting a void return as success.

| Reading | Chromium | Main | Candidate |
|---|---|---|---|
| offscreen saved move path | true | true | false |
| offscreen saved line path | true | true | false |
| HTML live-local move/line path | false | false | true |
| saved measureText type, both interfaces (control) | object | undefined | undefined |
| HTML saved move path (control) | false | true | false |
| HTML saved line path (control) | false | true | false |

The first two losses reach the unchanged shared `make_function` dead-realm
operation guard, demonstrated by the already-shared `measureText` on main.
Task 1111 records the realm-shutdown root. The third loss is **different**:
live-local operations now reach retained native HTML drawing state through a
new door, where Chromium no longer records the path after frame removal.
The saved own HTML move/line probes show this fault on unchanged main, too.
The two saved-result void readings still agree: checking only those would
hide the failure. Offscreen's live-local path mends; all four live-local
operation result readings mend the previously absent prototype doors.

**Lander must classify both mechanisms and record the cases in the appropriate
row(s), or return this PR, before landing.** Previous Phase 1139/1154
classifications are evidence, not permission for this head. No guard bypass,
renderer/state workaround or change to frame teardown is added.

### First return: explicit lifecycle task destinations

At 03:04 UTC on 17 December 2026 Lander independently reran the removed-frame
page against current main `ad47f922` with exact head `f8cc3362`. All 17 lines
finished: main differs on 9, candidate on 5, **7 mended and 3 LOST**. His
[return](https://github.com/kb019063-hue/jarvis-worker/pull/1169#issuecomment-7793541177)
and [full comparison](https://github.com/kb019063-hue/jarvis-worker/pull/1169#issuecomment-7793544702)
require a fix or explicit lifecycle rows/findings, followed by a fresh trial.
This is a return, not an approval or a statement that the losses are waived.

The PR was taken back as draft with `WIP:` before edits. This follow-up takes
the explicit-record alternative and **changes only documentation**:

- Two saved offscreen operation losses map to the already-open
  [task 1111](../tasks/1111-a-removed-frames-document-loses-its-accessors.md),
  whose unchanged-main saved-`measureText` control demonstrates the common
  dead-realm guard. Finding 1169 now lists each lost question and the control;
  this does not create a duplicate guard task or claim that its row is closed.
- The retained HTML native-path discrepancy is recorded as a **separate new
  task and Open tasks row**,
  [1169: a removed frame's retained HTML canvas keeps recording paths](../tasks/1169-a-removed-frames-html-canvas-keeps-recording-paths.md).
  It lists the lost live-local question, both saved-own HTML main controls,
  exact browser/main/candidate answers, files, generator and closing criteria.

Production and all trial/suite fixtures remain byte-identical to `f8cc3362`
(source `68fd1d6`). The prior ordinary-page, numeric/pixel, performance and
sanitizer results remain evidence for those unchanged bytes; no new local
runtime result is claimed for this documentation follow-up. Lander's fresh
17-line result above is independent current-main evidence. Request a fresh
ordinary-coordinate and removed-frame trial on the new head. **Final control
classification and the watch-owned landing ledger row(s) are still Lander's,
not supplied by this task record.** No symptom workaround, geometry change or
unmeasured lifecycle repair is included.

### Second return: repair the three lifecycle losses

Junco's [return7795474377](https://github.com/kb019063-hue/jarvis-worker/pull/1169#issuecomment-7795474377)
rejects documentation as a substitute for a fix. Draft and `WIP:` were restored
before source edits. Source commit `41a593504` repairs both mechanisms; current
main `311889eed` was merged cleanly while the PR was returned.

The two numeric operations have no need for a Realm or an interpreter. They
are now shared native methods that remain callable after their originating
frame ends. Their originating TypeError prototype is a **traced JS capture**,
not an invisible lambda capture or a raw interpreter pointer. ToNumber's
existing algorithm gains an overload selecting the prototype for only its own
TypeErrors (symbol conversion, malformed/non-primitive conversion hooks).
Authored getter/callback exceptions propagate unchanged. No global intrinsic
or generic dead-realm guard is modified.

HTML coordinate drawing has separate receiver-owned loss state: weak registry
entries observe document disposal or navigation and mark contexts whose canvas
belongs to that document **at disposal time**. This handles adoption before
and after disposal without retaining a context, canvas or document. Offscreen
contexts are not registered. A context created for an already-discarded HTML
document starts lost; windowless documents do not. Both unrestricted-double
arguments are converted before loss is checked, so conversion may itself
remove/navigate the receiver's frame without drawing afterwards. Native path
algorithms, float storage, other operations and the renderer are unchanged.

The original 17-question generator stays unchanged; `check_1169.py` now
requires **7 mended, zero LOST**, leaving only the two pre-existing saved
`measureText` differences. The separate new
`tests/canvas/1169-coordinate-lifetime.js` has **113 questions** for saved and
live-local calls, attached/windowless/removed HTML and offscreen, removal in
conversion, adoption order, originating error realms and authored exception
identity. No missing end sentinel or lost line is accepted. A three-question
`1169-retained-rect-control.js` records unchanged broader lifetime work:
saved HTML `rect` still records a path where Chromium does not; offscreen
agrees. That baseline fault is not an exemption for any coordinate question.

The own suite additionally exercises GC after document disposal, both saved
and live-local functions, native path state, originating error prototypes,
exception identity, adoption, removal in conversion and document navigation,
beside its completed classic/module worker and earlier IDL/native controls.

#### Fresh current-main acceptance

Main is **`311889eed`**, source follow-up `41a593504`, merged/pushed as
`c3c53528c`. Main was separately archived and rebuilt from scratch, saved as
`build/1169/pm/litebird`; the candidate was then rebuilt against the merged
current main. Commands:

```
make -j2 all
make -j2 suite SUITE=tests/suites/1169-both-contexts-move-and-line.cpp
PYTHONPATH=build/python python3 tests/canvas/check_1169.py \
  --main build/1169/pm/litebird --candidate build/litebird
```

Both builds and the own suite pass. Fresh Chromium 158 comparisons:

- Ordinary coordinates: **269 questions, 156 mended, zero LOST, zero wrong**;
  all **92** native primitive numeric/state controls unchanged.
- Original removed-frame control: **17 questions, 7 mended, zero LOST**.
  All three questions from both returns now agree with Chromium/main. Only
  the two saved-`measureText` baseline faults remain; they are not losses.
- New lifetime page: **113 questions, 89 mended, zero LOST, zero wrong**.
- Separate retained-`rect` control: **3 questions, unchanged, zero LOST**;
  the one HTML baseline disagreement keeps the broader task open, not any
  coordinate question exempt. Offscreen and the end sentinel agree.
- Six historical maps (143/143/151/634/929/110 questions) unchanged with their
  same 0/3/2/184/0/0 baseline disagreements. Seven actual PNGs each exactly
  match Chromium in **480000/480000 pixels**. Own PNG **32000 mended, zero
  LOST**, native 320×20 band unchanged; six historical PNGs unchanged.

Fresh normal gates, sequential and successful:

- **1066 engine suites + 114 cross-origin checks**, zero failures.
- HTML 1973/1973; JavaScript 1154/1158 + 90/90; DOM 678/678 + 68/68;
  URL 1188/1188; XML 1718/1718; zero crashes/timeouts.
- WPT 9570/9824, 254 listed failures, zero unlisted.
- Four 1500-tree lanes, zero corrected differences; 4000 XML differentials,
  zero DIFFER, plus 3000 unchanged round trips.
- Render 77/78 + 41/41, one recorded baseline failure; 45016/45016 canvas checks.

No floor, expected baseline result, corpus exclusion or timeout was relaxed.
`check_suites.py`, `check_docs.py --base origin/main`, `make check-numbers`,
`check_pr.py claim 1169` and `git diff --check` pass. Main's AGENTS file was
already over its byte budget after the merge. Only this task's long parent
row title was shortened (all original facts remain in its task file), so the
new row is offset and the PR does not grow the over-budget file. No other row
or rule was shortened/deleted; the rules remain 39986/40000 bytes.

#### Fresh sanitizer, exclusive fuzz and strict rendering

After pushing `c3c53528c`, the canonical
`make -j2 asan-suite SUITE=tests/suites/1169-both-contexts-move-and-line.cpp`
passed, with no ASan/UBSan report (LSan disabled by the target). The first cold
build attempt did not reach the test: the compiler was killed for memory while
DomStyleBindings and DomHtmlBindings were compiled together. After that build
exited, the one missing DomStyleBindings object was precompiled **alone** with
unchanged Makefile ASAN_FLAGS; the exact canonical `-j2 asan-suite` command was
rerun successfully. No sanitizer/optimization flag was lowered. No all-suite
sanitizer run or `make deep` was attempted.

With nothing else running, sequential seven-lane sanitizer fuzz passed:
400 parser mutations; 400 pipeline runs; 1927 original XML + 600 mutations;
2400 media; 5009 colour; Brotli 53 valid, 49 cap, 6 invalid + 2000 mutations;
network 57 curated + 150 mutations, **4/4 planted faults caught**. Zero findings,
crashes or sanitizer reports. Command (same ASAN_FLAGS as the canonical build):

```
ASAN_OPTIONS=detect_leaks=0 make -j1 BUILD_DIR=build-asan \
  CXXFLAGS='-std=c++20 -O1 -g -fno-var-tracking -Wall -Wextra -Iinclude -MMD -MP -fsanitize=address,undefined -fno-omit-frame-pointer' fuzz
make diff-render BEFORE=build/1169/pm/litebird AFTER=build/litebird
make diff-render BEFORE=build/1169/pm/litebird AFTER=build/litebird \
  DIFF_RENDER_ARGS='--suite tests/render/body-origin.json'
```

Strict current-main/candidate rendering: **78 + 41 pages, zero differences,
zero errors, tolerance 0**, including the recorded browser disagreement.

#### Fresh isolated costs

After fuzz and rendering finished, with nothing else running, one warmup and
17 measured rotations of current main, its byte-identical main-copy and the
candidate, pinned to one core with `cost_1169.py`:

| Work | Main median | Main-copy median | Candidate median | Candidate vs main |
|---|---:|---:|---:|---:|
| 160000 numeric move/line pairs, both interfaces | 0.158004747 s | 0.168850385 s | 0.184086355 s | +16.507% |
| 16000 native closed-rectangle strokes, both interfaces | 0.364179200 s | 0.370556167 s | 0.375545287 s | +3.121% |

Main-copy differs **+6.864% / +1.751%**, showing measurable control variation;
this is not a zero-cost or optimization claim. Candidate-main absolute deltas
are about 0.163 us/pair and 0.710 us/stroke. Median RSS **35140 KiB in all six
cells**; checksums 160000 / 16000 agree. These fresh numbers supersede the
original source's historical costs, rather than mixing the two builds.

All planned local acceptance for the source follow-up is complete. The final
head still needs its own green CI and the landing session's independent
zero-loss trial/integration; none of the historical ledger requests is used
to excuse a loss.

### Third return: detached-frame realm retention and message reconciliation

Junco's independent watch trial on `2d14567` against `main` `311889e`
([7819938208](https://github.com/kb019063-hue/jarvis-worker/pull/1169#issuecomment-7819938208))
recorded **16 lines; main 8 wrong, head 0 wrong, mended 8, LOST 0** and held
`#1169`. In lot run `50169287165` (`#1017`), `1169-both-contexts-move-and-line.cpp:69`
failed alongside `#1182` (`ca163bc`), and Junco returned `#1169` as draft
([7823753463](https://github.com/kb019063-hue/jarvis-worker/pull/1169#issuecomment-7823753463))
with `2d14567`'s trial hold standing once merged with current `main` and
reconciled.

Draft `WIP:` was restored before edits. Current `origin/main` **`e310ba64`**
(including `#922`, `#1158`, `#1174`, `#1178`, `#1182`, `#1183`, `#1186` and
`#1017`) merged cleanly into `2d145675f`, and source commit **`8d1083040`**
reconciles both interactions:

- `#1182` keeps detached frame realms alive when an `iframe` disconnects, so
  `shutdown_realm` no longer fires on frame removal. `DomBindings.cpp`
  `hook_connected` now runs `discard_disconnected_frame_documents` when
  `!connected` before `note_connected` clears `iframe` `content_document()`,
  notifying `note_canvas_document_disposed` for the disconnected `iframe` and
  any nested descendant `iframe` documents while keeping `#1182`'s detached
  frame realm and accessors live. `1169-both-contexts-move-and-line.cpp` adds
  a nested-iframe removal check (`outer.remove()` marks the inner `iframe`
  canvas lost).
- `#1178` standardized WebIDL missing-argument sentences across DOM bindings;
  `moveTo` and `lineTo` now emit Chromium 158's exact `"Illegal invocation"`
  and `"Failed to execute '<name>' on '<interface_name>': 2 arguments required,
  but only <n> present."` strings.

#### Reconciled `e310ba64` acceptance

Clean `origin/main` **`e310ba64`** (`build/1169/pm/litebird`) and reconciled
source **`8d1083040`** (`build/litebird`) were built with relative dependency
paths and verified against Chromium 158:

- `check_1169.py`: ordinary **269 questions, 156 mended, 0 LOST, 0 wrong** (all
  92 primitive controls unchanged); unchanged `1169-removed-frame.js` **17
  questions, 7 mended, 0 LOST, 0 wrong** (all **17/17** now match Chromium 158
  because `#1182` fixed the 2 detached-frame `measureText` controls on `main`
  `e310ba64`); `1169-coordinate-lifetime.js` **113 questions, 89 mended, 0
  LOST, 0 wrong**; `1169-retained-rect-control.js` **3 questions, unchanged, 0
  LOST** (1 HTML baseline disagreement); all six historical maps unchanged (`0
  mended, 0 LOST`); all seven PNGs **480000/480000 exact** (`1169-path-pixels`
  **32000 mended, 0 LOST**).
- Sequential normal gates: **1075 engine suites + 114 cross-origin checks**
  (including `1169`, `1182` and `1178`), zero failures; HTML 1973/1973; JS
  1154/1158 + 90/90; DOM 678/678 + 68/68; URL 1188/1188; XML 1718/1718; WPT
  9570/9824 (254 listed, 0 unlisted); four 1500-tree parse5 lanes, 0 differ;
  4000 XML differentials, 0 DIFFER, plus 3000 round trips; render-conformance
  77/78 + 41/41 + 45016/45016 canvas checks.
- Strict rendering `e310ba64` vs candidate: **78 + 41 pages, 0 differ, 0
  errors (tolerance 0)**.
- Post-push sanitizer & exclusive fuzz on **`8d1083040`** (after precompiling
  `DomStyleBindings.o` alone with identical `ASAN_FLAGS`): canonical
  `make -j2 asan-suite SUITE=tests/suites/1169-both-contexts-move-and-line.cpp`
  passed, and sequential 7-lane sanitizer `fuzz` passed (400 parser, 400
  pipeline, 1927+600 XML, 2400 media, 5009 colour, Brotli 53+49+6+2000, network
  57+150 with **4/4 planted faults caught**, **0 findings**). Short CI run
  `50215819322` passed on `8d1083040`.
- Fresh isolated 17-rotation `cost_1169.py` on `e310ba64` (main / copy /
  candidate medians, 35288 KiB RSS in all six cells, checksums 160000 / 16000):
  - 160000 numeric pairs: `0.182250980 s` / `0.181953141 s` (`-0.163%`) /
    `0.215338175 s` (`+18.155%`, ~0.207 us/pair).
  - 16000 closed-rectangle strokes: `0.339700117 s` / `0.353696072 s`
    (`+4.120%`) / `0.340845009 s` (`+0.337%`, ~0.072 us/stroke).

## Still open

The canvas-interface parent remains open, including all other context/Path2D/
worker members and supported-source gaps. Native path geometry, coordinate
precision, other operations, state mirrors and save/restore/reset remain
unchanged. Only coordinate dispatch and its HTML drawing lifetime are repaired;
generic retained-realm behavior (task 1111), other operations on disposed HTML
contexts and context-lost events/restoration remain open. This is no wider
path or general realm-lifetime fix.
