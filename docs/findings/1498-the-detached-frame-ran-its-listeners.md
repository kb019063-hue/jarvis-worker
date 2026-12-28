# Finding 1498 — The detached frame ran its listeners

**Severity:** conformance, visible to any page that keeps a removed
frame's objects: listeners the browser does not run fire here, so a
removed frame's handlers can still act — mutate the retained tree, log,
submit — after the frame has left the page.

Phase 1182 retained a removed frame's realm instead of shutting it down,
so the kept window, document and elements keep their accessors as
Chromium 158 has them. The retention subtracted the shutdown that had
been suppressing dispatch by accident: with the realm alive,
`dispatch()` in `src/js/DomEventBindings.cpp` invoked the retained
tree's listeners exactly as on a live frame. Measured on the base
(`f6cf06b`) through the CLI: element, document and window listeners
counted 1,1,1 before `iframe.remove()` and 2,2,2 after it. Chromium
runs nothing on any of the three dispatches (Phase 1182's
`1182-frame-detail` probe), though the objects themselves go on
answering.

Phase 1498 suppresses the invocation when the dispatch target is a node
of a detached frame's document or that frame's window — judged by
`document_is_detached_frame` in `src/js/DomBindings.cpp`, which asks for
a realm that stands but is detached (`browsing_realm_of` null), so a
windowless document's listeners keep running. The propagation path is
still built and `event.target` still reads. Evidence: suite 1498 is red
on the base at the named line and green here, controls (parent, live
frame, DOMParser, nested) included; `make diff-events` 4,448 graded, 0
disagreements; `make test` 1,287 suites + 114 cross-origin checks.

Left as recorded in finding 1182: the canvas context-loss, the
interface-object hiding and the 32-realm cap. Unmeasured and unchanged:
a plain `EventTarget` of the detached realm, and click activation on a
retained tree.
