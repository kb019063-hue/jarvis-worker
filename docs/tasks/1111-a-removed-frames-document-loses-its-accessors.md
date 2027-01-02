# A removed frame's retained document and elements lose their accessors

**Still open:** after removal of an iframe, a page that kept references to its
document and an element in that document sees the old objects' accessors
answer `undefined`. Chromium 158 keeps the objects usable: the document's
`defaultView` becomes `null`, `body` remains an element, and the child's
`ownerDocument` remains the old document. The retained wrappers here still
exist, but their realm has been shut down and the getter functions no longer
run. Do not assume repairing `getComputedStyle` alone repairs the old objects.

The independent probe `tests/dom/1111-windowless.html` and
`tests/dom/1111-windowless.js` prints the three `frame removed` questions:
Chromium answers `true` for each and both main `d6b9722` and #1111 answer
`false` for each. It holds a reference to both `contentDocument` and
`contentWindow` before removing the iframe. Other methods, listeners, nested
frames, navigation and retained references need their own measurement.

**Landed with #1139 under the rule of 14 December 2026**
(`docs/rules/landing.md`, "What a pull request shows and did not make";
written by the landing session on 16 December 2026). The same shut-down
realm stops every operation of an interface, not only the accessors.
#1139 makes `getLineDash` one operation of `CanvasRenderingContext2D` and
of `OffscreenCanvasRenderingContext2D`, as the browser has it, where
`main` gave each context a function of its own, which went on answering.
`getLineDash` kept from a frame's context and called after the frame is
removed answers `undefined` at `7746f79`: 5 lines of the control are lost
(is it an array and what `typeof` says, in both interfaces; the values of
the offscreen context). The control is `measureText`, an operation of the
interface on `main` already, kept and called the same way on `main`
`e259f78`: `undefined` where the browser answers a `TextMetrics`, in both
interfaces. The control has 18 lines; 3 are mended, 5 lost. Two pages of
143 and 222 lines beside it have 61 mended and none lost. The pages, the
control and the counts are in the note of 16 December in #1139 that says
it holds.

**Landed with #1154 under the same rule** (written by the landing session
on 16 December 2026, in #1155). #1154 makes `beginPath` and `closePath`
operations of the two interfaces in the same way. Kept from a frame's
context and called after the frame is removed, each does nothing at
`447d812`, where `main`'s own function on the context went on working: 3
lines of the pull request's removed-frame control are lost (a point is
still in the path after the kept `beginPath`, in both interfaces; a point
is not on the stroke after the kept `closePath` of the offscreen context).
The control is `measureText` again, on `main` `97d3ec4`: `undefined` where
the browser answers a `TextMetrics`, in both interfaces. The control has 19
lines; 3 are mended, 3 lost. The page of 143 lines beside it has 92 mended
and none lost. The pages are in the pull request
(`tests/canvas/1154-path-boundaries.js`, `tests/canvas/1154-removed-frame.js`);
the counts are in the note of 16 December in #1154 that says it holds.

**In review, phase 1182** (`docs/phases/1182-detached-frame-realm.md`,
finding 1182, PR #1182): the realm of a removed frame is retained detached
instead of shut down, and the retained document, window and elements keep
their accessors — `defaultView`, `location` and both `getSelection` doors
answer as the browser has them, `history` refuses with `SecurityError`,
saved constructors, closures, `eval` and `postMessage` keep working, and a
computed style of the child realm answers through both doors. The retention
is bounded at 32 detached realms per page. Three browser teardown families
(context loss, listener suppression, interface-object hiding) and the cap's
divergence are written down in finding 1182 for the landing session to
classify.

**The listener suppression is done since Phase 1498** ([phase](../phases/1498-a-removed-frame-runs-no-listener.md), [finding](../findings/1498-the-detached-frame-ran-its-listeners.md)): Chromium 158 runs no listener of a detached window — a dispatch on the retained element, document or window fires nothing — and Phase 1182's retention, by keeping the realm alive, had the engine firing them all (measured 2,2,2 after removal where the browser holds 1,1,1). `dispatch()` now judges the target by `document_is_detached_frame` (a realm that stands but is detached; a windowless DOMParser document is not one) and skips the invocation, the path and `event.target` still reading as on any dispatch. Still open of the 1182 list: the canvas context-loss, the interface-object hiding (`fw.Event` `undefined` on a detached window), and the 32-realm cap; measured and done in Phase 1803 for the first: a plain `EventTarget` of the detached realm (and an `AbortSignal` of it) takes a dispatch and runs no listener, which un-listed eight `dom/events` subtests ([phase](../phases/1803-a-plain-eventtarget-of-a-detached-realm-runs-no-listener.md)); the dispatch now asks that question again at every listener, so the listener that removes the frame takes the ones after it with it ([Phase 1816](../phases/1816-a-dispatch-is-re-judged-as-it-is-walked.md), +3 subtests); the last `not-fully-active-listeners` subtest is a document its iframe has navigated *away from*, which is machinery of its own. Click activation on the retained tree is still unmeasured.

## Files

`src/js/DomBindings.cpp`, `src/js/DomWindowBindings.cpp`, realm lifetime and
node wrapper code.

## Described in

Phase 1111 ([phase](../phases/1111-windowless-computed-style.md)).
