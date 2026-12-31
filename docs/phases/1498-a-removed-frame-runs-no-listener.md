# Phase 1498: a removed frame's retained tree runs no listener

The listener-suppression remainder of Phase 1182, under the removed-frame
row since Phase 1111
([task](../tasks/1111-a-removed-frames-document-loses-its-accessors.md),
[finding 1498](../findings/1498-the-detached-frame-ran-its-listeners.md)).

## What was wrong

Phase 1182 kept a removed frame's realm alive, detached, so the objects a
page retained — its window, document, elements — keep answering. Its
finding recorded ten lost lines where the browser does teardown work the
retained realm then undid, chiefly this one: **Chromium 158 runs no
listener of a detached window**. A dispatch on a removed frame's element
or window runs nothing. DOM §2.10's dispatch algorithm does not ask
whether the target's ScriptState is alive, so the spec text alone gives
no rule; the browser's behaviour does.

Measured on the before-binary (the claim base `f6cf06b`, probe page
through the CLI): listeners registered on the frame's element, document
and window counted 1,1,1 before `iframe.remove()` — and 2,2,2 after it,
the document and window dispatches likewise firing. The realm being
alive, the engine fired everything the browser suppresses. Controls that
must not move: the parent window's and document's listeners, and a
DOMParser document's element, all fired before and fire after.

## The fix

All in the dispatch path:

- `document_is_detached_frame` (`src/js/DomBindings.cpp`, declared in
  `include/litebird/js/DomBindings.hpp`): true when the document has a
  realm that stands and is alive with a window, but `browsing_realm_of`
  answers null for it — Phase 1182's detached flag, asked through the one
  place that reads it. A windowless document (DOMParser's, an XML tree)
  has no such realm and is not a detached frame.
- `dispatch()` (`src/js/DomEventBindings.cpp`) judges the target once:
  a node of a detached frame's document, or that frame's window object
  (found by identity among the live realms, the `source` door's scan).
  For such a target the propagation path is still built — so
  `event.target` reads as it does on any dispatch — but the invocation
  loops run nothing. Nested frames are detached recursively by Phase
  1182's teardown, so the inner retained tree is silent with the outer.

## Evidence

- Suite `1498-a-removed-frame-runs-no-listener.cpp`: red with the three
  source files restored to the base (the assertion fails at
  `detached el,doc,win,cap`), green here. It carries the live-frame
  counts, the frozen counts after removal (element, document and window
  dispatches, capture included), the parent and DOMParser controls, and
  a nested frame removed with its outer.
- The CLI probe above, before and after: after counts frozen at 1,1,1 /
  1 / 1; every control line identical.
- `make diff-events`: 200 cases, 4,448 graded answers, **0 disagreements**
  — the lane asks no detached frame, which is why this needed its own
  suite.
- `make wpt`: 12,087/12,630 subtests pass (floor 12,082). Five subtests of
  `dom/events/event-listener-not-fully-active-*.html` that the list carried
  as failing now pass — *Element of a removed iframe*, *Event handler IDL
  attribute on an element in a removed iframe*, *Window of a removed
  iframe*, *Document of a removed iframe*, and the adopted-node file's
  *Node created in this realm and adopted into an iframe's document, iframe
  removed* — and are off `tests/wpt/expected-failures.txt`. The rest of
  that family stays listed: a plain `EventTarget` of the removed frame,
  an iframe removed during dispatch (the check here is made once, at the
  dispatch's start), and the AbortSignal listeners.
- `make test`: **1,287 engine suites + 114 cross-origin checks**, all
  passing.

## Still open

- The rest of finding 1182's list stands: the removed frame's **canvas
  context is context-lost** in Chromium (the row of Phases 1139/1154,
  where `main` is wrong on a control already); the browser **hides
  interface objects** it has not been asked for yet on a detached window
  (`fw.Event` reads `undefined`, a saved constructor keeps working); and
  the **32-realm retention cap** diverges from the browser, which keeps a
  removed window alive while a reference to it is held.
- Unmeasured here: a plain `EventTarget` made in the detached realm (it
  still fires on this head; no browser answer was taken for it), and
  whether a click's activation behaviour is suppressed with its listeners
  (the activation still runs; only invocation is skipped).
