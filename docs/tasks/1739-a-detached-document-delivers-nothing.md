# A detached document delivers nothing, and what is left of that boundary

A frame removed from the window's tree stops being fully active, and HTML runs
none of the tasks of a document that is not active. This engine keeps the
frame's realm standing (Phase 1182) so a script holding one of its objects is
not torn out from under it, which means the rule has to be written at every
delivery instead of inherited from a discarded context.

**Done, each with the browser's answer measured first:**

- **listeners** — Phase 1498: a dispatch on the retained element, document or
  window fires nothing ([phase](../phases/1498-a-removed-frame-runs-no-listener.md)).
- **timers, `requestAnimationFrame`, `requestIdleCallback`** — by
  `browsing_realm_of`, the frame clock guarded since Phase 1030.
- **`AbortSignal.timeout()`** — Phase 1688
  ([phase](../phases/1688-a-detached-frames-timeout-does-not-abort.md),
  [finding](../findings/1688-a-detached-frames-timeout-still-aborted.md)).
- **`MessagePort` messages and `MutationObserver` callbacks** — Phase 1739
  ([phase](../phases/1739-a-detached-document-delivers-nothing.md),
  [finding](../findings/1739-a-detached-document-kept-two-deliveries.md)), and
  the probe it began with says the rest of the ten kinds already answered the
  browser.

**Still open, unclaimed:**

- **`fetch()`, done in Phase 1759** ([phase](../phases/1759-a-fetch-from-a-document-that-left-the-tree-is-refused.md),
  [finding](../findings/1759-a-fetch-from-a-document-that-left-the-tree.md)):
  a request in flight when the frame goes rejects `TypeError: Failed to fetch`
  as Chromium does, and one started from the retained realm afterwards rejects
  with a `TypeError` that says the document is not fully active, where the
  browser says the global scope is shutting down.
- **`XMLHttpRequest`, done in Phase 1781** ([phase](../phases/1781-an-xmlhttprequest-of-a-document-that-left-the-tree-sends-nothing.md),
  [finding](../findings/1781-an-xmlhttprequest-kept-its-document-alive.md)):
  `send()` from a document that left the tree throws the browser's own
  `NetworkError` (*"… Document is already detached."*) and leaves the object
  DONE, and a request in flight when the frame went fires nothing and stays
  OPENED — measured, and identical to Chromium 158.0.0 on every line.
- **A plain `EventTarget` of a detached realm, done in Phase 1803**
  ([phase](../phases/1803-a-plain-eventtarget-of-a-detached-realm-runs-no-listener.md),
  [finding](../findings/1803-a-plain-eventtarget-of-a-detached-realm.md)): any
  target of that realm — an `EventTarget`, an `AbortSignal`, a `MessagePort` —
  takes a dispatch and runs no listener, whichever realm the listener was made
  in, and eight listed `dom/events` subtests pass with it.
  Phase [1816](../phases/1816-a-dispatch-is-re-judged-as-it-is-walked.md)
  asks the same question again at every listener, so the one that removes the
  frame takes the listeners after it with it, on the target and on the rest of
  the path — three more `dom/events` subtests ([finding 1816](../findings/1816-a-dispatch-is-re-judged-as-it-is-walked.md)).
- The canvas context-loss, the interface-object hiding (`frame.contentWindow.Event`
  is not `undefined` where a browser's removed frame has no such object) and
  the 32-realm cap — the rest of row 1111.
- The `AbortSignal.any()` half of row 1616, which is #1681's.

**How to measure it again.** Ten kinds of work started in an iframe's realm,
the iframe removed in the same script, answers read 400 ms later, once here and
once in `build/reference`'s Chromium (finding 1739's table is that run); the
suite `tests/suites/1739-a-detached-documents-ports-and-observers-deliver-nothing.cpp`
pins the four that matter at the engine's own level.

## Described in

[phase 1739](../phases/1739-a-detached-document-delivers-nothing.md),
[finding 1739](../findings/1739-a-detached-document-kept-two-deliveries.md),
[task 1616](1616-what-the-dom-abort-family-reveals.md), which named the
boundary first.
