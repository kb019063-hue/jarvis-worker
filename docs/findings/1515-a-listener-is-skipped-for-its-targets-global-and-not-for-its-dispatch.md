# Finding 1515: a listener is skipped for its target's global, not for its dispatch

`dom/events` asked a question Phase 1498 had only half answered. DOM's
"inner invoke" (`dom.spec.whatwg.org/#concept-event-listener-inner-invoke`) says:
before a listener runs, if the event target's **relevant global object** is a
`Window` whose associated Document is not fully active, return. It is said of
every object on the event path, and of every listener at the moment it would run.
Phase 1498 asked it once, of the object `dispatchEvent` was handed, and skipped
the whole dispatch — right for the frame that is already gone when the dispatch
starts, and silent on the frame removed *during* one, and on the target that is
no node at all.

`event-listener-not-fully-active-*.html` is four files and twenty-eight subtests
that live in that gap, and they name three separate things the engine had to
learn.

## Which document decides, for each of the three kinds of target

A **node**'s relevant global is the global of its *node document*, not of the
realm that made it. The distinction is what
`event-listener-not-fully-active-adopted-node.html` measures in both directions:
an element created in a frame's realm and adopted into this document keeps its
listeners when the frame is removed, and an element of this document adopted into
the frame's loses them with it. So the question is asked of
`node->owner_document()` (or of the node itself, for a Document) every time, and
`realm_for_node` — which answers the *creating* realm — is the wrong tool here.

A **Window** is its own relevant global; `f.contentWindow` after `f.remove()` is
the retained window of a detached realm.

An object that is **no node** — a bare `new EventTarget()`, an `AbortSignal`'s
signal — belongs to the realm whose interface prototype it carries, since each
realm builds its own prototypes (`Realm::protos`). `realm_of_prototype` walks
`live_realms()` for the prototype cell and takes that realm's document.

## A navigation keeps the realm, so the realm cannot be asked later

The probe this finding was measured with, in one line per dispatch:

| | `document` | `element` | `onclick` | `new EventTarget()` |
| :--- | :--- | :--- | :--- | :--- |
| frame attached | runs | runs | runs | runs |
| frame removed | skipped | skipped | skipped | skipped |
| frame navigated away | skipped | skipped | skipped | **ran, until now** |

The last cell is the one that needed the design. Navigating a frame in this
engine does not replace the realm: the same `Realm` stands, `WindowPart` is
reset, and `realm->document` becomes the new document while the old one keeps a
`Document` object whose `browsing_realm_id` has been cleared to 0
(`src/js/JsInterpreter.cpp`, `m_document->set_browsing_realm_id(0)`). So by the
time the retained `EventTarget` is dispatched on, asking its realm answers for
the **new** document — which is fully active, and is not the document the object
belongs to. `Realm::protos` cannot tell the two apart, because the realm handed
out both generations of prototypes from the same cells.

What fixes it is asking **once, when it is still true**. `ListenerStore` now
carries the document its object was made for
(`gate_document`, a `weak_ptr<const Document>` taken in `listeners_of` the first
time the object gets a listener, for objects that are no nodes), and the gate
consults that. A document a listener store outlives is a document that has been
freed, and the store says `gate_named` so the answer is "not fully active"
rather than "no opinion". A node keeps being asked live, since adoption is the
whole point of its answer.

## Full activity, as this engine can say it

`document_is_detached_frame` (Phase 1498) is deliberately narrow: it is true only
of a document whose own realm is flagged detached, because a document with no
realm at all — `DOMParser`'s tree, `createHTMLDocument`, an XML tree — must keep
its listeners (finding 1182). "Fully active" needs both ways a document stops:
removed frame and navigated-away. `document_is_fully_active` says it, and
`Document::has_window()` is what tells the two "no realm answers" cases apart: a
document a window once showed is not fully active when its realm is gone, and one
that never had a window is not being asked the question at all.

## What this leaves true that looks similar

- `dispatchEvent` on a not-fully-active target still answers **true**, still
  sets `target`, still leaves `currentTarget` null and `eventPhase` `NONE`, and a
  skipped listener does not cancel the event: the dispatch happens, the listener
  does not.
- `AbortController.abort()` from a removed frame still sets `signal.aborted`.
- A click's activation behaviour on a detached frame's control is **still run**,
  because it happens before the path is walked and no test says either way
  (finding 1498 left it unmeasured; this phase did not decide it).
- The engine has one realm per frame rather than one per navigation, so
  `event-listener-not-fully-active-navigated.html` passes by way of the stamp
  above, not by way of a discarded realm. Anything else that asks "which
  Window was this object made for" still cannot be answered after a navigation.
