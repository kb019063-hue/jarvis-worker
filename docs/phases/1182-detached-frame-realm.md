# Phase 1182: a removed frame's realm is retained

## What was wrong

`iframe.remove()` shut the child realm down at once: the frame's entry was
erased and the only shared pointer to its interpreter dropped, so `main` lost
the realm from the realm table and the page that kept the frame's window,
document or an element saw every accessor answer `undefined` (row 156 of task
1111, `docs/tasks/1111-a-removed-frames-document-loses-its-accessors.md`).
Chromium 158 keeps the realm of a removed frame alive: the document loses its
view, `location` and its `getSelection` doors, `history` refuses, and the
rest of the retained window, document and elements keep answering, including
saved constructors, closures, `eval`, `postMessage` and `setTimeout`.

## What changed

`src/js/DomWindowBindings.cpp` detaches instead of dropping:
`detach_child_frame_entry` marks the child realm `detached`, recursively
detaches its own child frames, and moves the interpreter to the root realm's
`WindowPart::detached_frames`. `browsing_realm_of` answers null for a
detached realm's document, and the not-fully-active doors read it: the
detached window getters (`closed`, `document`, `window`, `self`, `frames`,
`parent`, `top`, `frameElement`, `length`, `navigator`, `location`),
`Document.location`'s receiver and active-view check, `History`'s
`SecurityError` on every getter and method, `selection_object`'s null,
`postMessage` accepted and undelivered, `requestIdleCallback` scheduled and
unfired. `src/js/JsInterpreter.cpp` gates `requestAnimationFrame`,
`setTimeout` and `setInterval` on the window's document being active and
guards the function-caller lifetime with `m_alive`, so a detached interpreter
runs nothing for its dead document but still runs what a page kept.
`src/js/DomTraversalBindings.cpp` returns `null` from `selection_object`
when the document has no browsing realm.

The retention is bounded at 32 detached realms per page
(`kMaxDetachedFrames`); the oldest beyond the cap is stamped `closed` and
released the way `main` released every one of them at once, and a frame whose
window or document was never exposed is released at once. No renderer,
layout, canvas, style-matching or event-dispatch code changes;
`DomHtmlBindings.cpp`, `DomEventBindings.cpp` and `Canvas2D` are untouched.

## Verification

Baseline: `311889eed0a9b5607d1224b920f9b541f1f09df7`. Browser: Chromium 158
(the repository's `tools/watch/chrome.sh`). A main binary built before the
source change is kept at `/tmp/watch/pm/litebird`.

```
make -j2 all
make -j2 suite SUITE=tests/suites/1182-detached-frame-realm.cpp
TRY_LOT=build/litebird tools/watch/try.sh PAGE        # for each probe below
```

The suite is red on `main` at its first detached accessor (`kept
f.contentDocument`), green with this source. Its 103 lines are Chromium 158's,
line for line, and cover: the retained document's identity, visibility and
tree; the retained window's own accessors and its `history` `SecurityError`;
saved constructors, closures, `eval`, intrinsics and timer doors;
`postMessage`; reinsertion making a fresh realm while the kept one keeps
answering; a computed style made in the frame's realm answering through both
doors, empty detached and live adopted; nested frames detaching recursively;
navigation to the address the frame is at keeping everything; twenty frames
made and removed in a row each keeping its realm; and the measure control of
phases 1139 and 1154.

Independent answers, browser against `main` and this source
(`tools/watch/try.sh`):

| Page | Lines | main wrong | mended | LOST |
|---|---:|---:|---:|---:|
| `tests/dom/1111-windowless` | 89 | 3 | 3 | 0 |
| `tests/dom/1111-child-realm` | 31 | 6 | 6 | 0 |
| `tests/canvas/1154-removed-frame` | 19 | 6 | 5 | 1 |
| `1139-rf` (the note of #1139) | 18 | 13 | 11 | 0 |
| `1182-frame-matrix` | 57 | 57 | 54 | 0 |
| `1182-frame-more` | 5 | 5 | 5 | 0 |
| `1182-frame-history` | 6 | 6 | 6 | 0 |
| `1182-frame-sel` | 4 | 2 | 2 | 0 |
| `1182-frame-detail` | 10 | 2 | 2 | 4 |
| `1182-frame-events-and-async` | 19 | 11 | 2 | 3 |
| `1182-frame-docopen` | 2 | 2 | 0 | 0 |
| `1182-iface` | 12 | 3 | 3 | 2 |
| `1182-navigate` | 8 | 0 | 0 | 0 |
| `1182-canvas-control` | 5 | 4 | 0 | 0 |

99 mended, 10 lost. The probes are in `tests/dom/` beside the cost scripts:
`1182-frame-matrix`, `1182-frame-more`, `1182-frame-history`, `1182-frame-sel`,
`1182-frame-detail`, `1182-frame-events-and-async`, `1182-frame-docopen`,
`1182-iface`, `1182-navigate`, `1182-docopen-live`, `1182-canvas-control`,
`1182-srcdoc-nav` and `1182-timer-exit`, each with its page; `1139-rf` is the
note of #1139. The six `nav1` lines the browser prints and the candidate
does not are the `load`-before-external-script ordering, not a missing
answer: the candidate fires an `srcdoc` frame's `load` after the external
script runs, and the page's deferred list is flushed before it. The
`1182-srcdoc-nav` probe, whose check waits for the load, shows the browser
and the candidate agreeing on every line: the navigation replaces the
document, detaches the old one (`defaultView` `null`, `location` `null`,
mended from `main`, which kept the old document's `location`), and keeps the
window. The `1182-timer-exit` probe is the same story for the timers: a
timer scheduled on a window the page kept does not fire in the browser and
does not fire here; on `main` the callback of the dead realm ran anyway, and
both engines end the page at once either way.

## Classification required before landing

All ten lost lines are browser teardown work `main` does not do, where
`main` matches the browser only by its realms being dead. Each family, its
control and its row are written in finding 1182:

| What the browser does | Lost lines | Control on `main` | Row |
|---|---:|---|---|
| a removed frame's canvas 2D context is context-lost | 1 (`1154-removed-frame`; 2 left of `1139-rf`) | `1182-canvas-control`: 4 lines, `main` wrong, mended 0, LOST 0 | `1111-a-removed-frames-document-loses-its-accessors` (of #1139 and #1154, no new one) |
| the listeners of a detached window are suppressed | 4 (`1182-frame-detail`), 2 (`1182-frame-events-and-async`) | none: `main` fires nothing because its realms are dead | Lander's to say whether the browser deviates from DOM §2.10 |
| interface objects not yet asked for are hidden | 2 (`1182-iface`), 1 (`1182-frame-events-and-async`) | none: `main` answers `undefined` because its realms are dead | Lander's to say |

`document.open`/`document.write` on the retained document (2 left lines of
`1182-frame-docopen`) are main's own: the `1182-docopen-live` control shows both
wrong on a live document on `main`. The candidate adds no hiding workaround
for any of these: the detached realm stays a realm, its canvas context is not
marked lost, its listeners are not suppressed, and its interface objects stay
installed.

## Normal regression gates

Source passed locally, each against the baseline's own numbers:

- `make -j2 test`: 1066 engine suites; 114 cross-origin checks, zero failures.
- `make conformance`: 1973/1973.
- `make js-conformance`: 1154/1158; 90/90 everyday probes, no crash/timeout.
- `make dom-conformance`: 678/678; 68/68 everyday probes, no crash/timeout.
- `make url-conformance`: 1188/1188.
- `make xml-conformance`: 1718/1718.
- `make wpt`: 9570/9824; 254 listed, zero unlisted failures.
- `make diff-trees`: four 1500-page lanes, zero differences from corrected parse5.
- `PYTHONPATH=build/python make diff-xml`: 4000 differentials, zero DIFFER;
  3000 round trips unchanged.
- `make render-conformance`: 77/78 plus 41/41; one recorded RTL-inline failure;
  45016/45016 canvas checks. No floor or expectation was changed.

`python3 tools/ci/check_suites.py`, `python3 tools/ci/check_docs.py --base
origin/main`, `python3 tools/ci/check_rows.py` and `make check-numbers`:
each reports zero failures. `make diff-render
BEFORE=/tmp/watch/pm/litebird AFTER=build/litebird` and the same with
`DIFF_RENDER_ARGS='--suite tests/render/body-origin.json'` passed: **78 + 41
pages, zero differences, zero errors, tolerance zero**, including the
recorded browser disagreement rather than hiding it.

## Controlled costs

Run alone, pinned to one core, one warmup plus 17 measured rotations of main
/ byte-identical main-copy / candidate:

```
python3 tests/dom/cost_1182.py --main /tmp/watch/pm/litebird \
  --candidate build/litebird --repeats 17
```

| Work | Main median | Main-copy median | Candidate median | Candidate vs main |
|---|---:|---:|---:|---:|
| 300 frames made, held and removed (`1182-detach-cost.js`) | 0.761226 s | 0.747320 s | 2.528400 s | +232.149% |
| 600 rounds of work on kept objects (`1182-realm-cost.js`) | 1.617969 s | 1.609374 s | 5.360531 s | +231.312% |

Median RSS is 55748 / 56888 KiB on main and 213508 / 218084 KiB on the
candidate: the 32 retained realms, flat at 300 and at 600 frames. Before the
cap, retaining every detached realm measured 1.68 GB and 44.5 s at 600
frames, which is why the cap is part of the change and not a note. The
checksums agree in all cells (300 / 600). Each retained realm is live data in
the engine's single global GC heap, and the marker walks it; the extra time
is that walk. The suite of #1076, this engine's frame-churn stress (120
frames held, 400 made and removed, 20,000 allocations), passes on this
source in 7.9 s where main takes 7.3 s.

## Focused sanitizer

`make -j1 asan-suite SUITE=tests/suites/1182-detached-frame-realm.cpp`
passed, no ASan/UBSan report (`-j1`: the sandbox's memory killed the
parallel build's compiler, not a finding of the suite), and `build-asan` was
removed afterwards. No sandbox-wide sanitizer suite, `make asan`, `asan-unit`
or `make deep` was run.

## Still open

Task 1111 is not closed. The cap's divergence from reference-driven
lifetime, the single-heap walk that a retained realm costs, the browser's
context-loss, listener suppression and interface-object hiding (the three
families above), `document.open`/`write` on live documents, and the
cross-realm `EventTarget` brand check are each their own work. No renderer,
canvas, event-dispatch or style-matching change is made.
