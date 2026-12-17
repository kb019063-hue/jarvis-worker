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

Current-main acceptance results are recorded below once the fresh build and
checks finish; the earlier source's results are not silently reused.

## Still open

The canvas-interface parent remains open, including all other context/Path2D/
worker members and supported-source gaps. Native path geometry, coordinate
precision, other operations, state mirrors, save/restore/reset, and frame
lifetime/retained-context faults remain unchanged. This is no wider path fix.
