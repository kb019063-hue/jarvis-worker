# Phase 1515 — a listener whose global is not fully active is not invoked

`ROADMAP.md` wave 7 row 37, "The rest of web-platform-tests is vendored and run
family by family". Phase 1440 vendored `dom/events`, listed 291 of its 860
subtests under fourteen words, and wrote down which of those words named a rule
the engine could actually be fixed for: **`not-fully-active-listeners`**, 17 rows
of DOM's dispatch skipping the listeners of a target whose relevant global object
is a Window whose associated Document is not fully active. Phase 1498 landed
meanwhile with `document_is_detached_frame` and five of those rows went off the
list with it. This phase took the rest: **twelve rows, thirteen words now, and the
family at 586 of 860.**

## What was wrong

Three things, all in the one step of the dispatch, and each found by reading what
the four `event-listener-not-fully-active-*.html` files actually ask
(`tests/wpt/README.md` has the table):

1. **The question was asked once per dispatch, not once per listener.** DOM's
   "inner invoke" applies to every object on the event path and at the moment
   each listener would run. Phase 1498 asked it of the object `dispatchEvent` was
   handed and skipped the whole walk, so a frame removed by a listener partway
   through a dispatch still ran the listeners after it, and a frame removed during
   the capture phase still ran the target and bubble phases.
2. **A target that is no node had no answer at all.** `new EventTarget()` made
   inside a frame, and the `AbortSignal` of an `AbortController` made there, are
   not nodes; their relevant global is the realm that made them, and nothing in
   the engine could say which realm that was for an arbitrary object.
3. **The realm cannot be asked after a navigation, because a navigation keeps it.**
   A navigated frame's old document has its `browsing_realm_id` cleared, while the
   `Realm` stands and shows the *new* document; the prototypes the old object
   carries are still in that realm's `protos`. Asked late, the question answers
   "fully active". This is the part that took the design in the finding rather
   than a line of code.

## What changed

`src/js/DomEventBindings.cpp`:

- `realm_of_prototype` and `document_of_realm_object`, which answer the realm of
  an object that is no node by the interface prototype it wears — each realm
  builds its own — and the document that realm was showing.
- `ListenerStore` records `gate_document` (a `weak_ptr<const Document>`) and
  `gate_named` when the store is made for an object that is no node, so the
  answer is taken while it is still true. A store whose document has been freed
  is not fully active, which is the `gate_named` half.
- `listeners_may_run(realm, object)` asks the live question for a node —
  `owner_document()`, or the node itself for a Document, since **adoption** is
  what those two files measure — and the recorded one otherwise.
- `invoke_listeners` returns before any of an object's listeners when its global
  is not fully active, and re-asks between listeners, so the object that is
  removed mid-dispatch stops the ones after it. The coarse once-per-dispatch
  block is gone with it: the path is still built, `target`/`currentTarget`/
  `eventPhase` and `dispatchEvent`'s return value are what an unrun dispatch
  leaves them, and a click's activation behaviour is still not skipped (finding
  1498 left that unmeasured and this phase did not decide it).

`src/js/DomBindings.cpp` and `include/litebird/js/DomBindings.hpp`:

- `document_is_fully_active(document)`: a live realm still shows this document and
  its frame still stands. `Document::has_window()` — set once, when a realm first
  shows a document, and never cleared — separates "a document that lost its
  browsing context" from "a document that never had one", which is the line
  finding 1182 drew so that `DOMParser`'s trees and XML trees keep their
  listeners.

`tests/wpt/expected-failures.txt` loses twelve rows and keeps every other word;
`tests/wpt/README.md` says the family's new totals, drops the
`not-fully-active-listeners` row from its table, and refreshes the sanitizer
figures to the ones this tree measures; `Makefile` raises `WPT_FLOOR` and leaves
`WPT_ASAN_FLOOR` and `WPT_ASAN_ABSENT` where Phase 1493 set them, because this
phase moves both of them the safe way (`docs/tasks/1493-…` is the row that keeps
the bound honest).

## Measured

| | before, on `main` `87cac3596` | after |
| :--- | ---: | ---: |
| `make wpt` | 12,087 / 12,630, 543 listed | **12,099 / 12,630, 531 listed**, 0 unexpected |
| `dom/events` alone | 574 / 860, 286 listed | **586 / 860, 274 listed**, 0 unexpected |
| the four `not-fully-active` files | 16 / 28 | **28 / 28** |
| listing rows for the family | 280 under fourteen words | **268 under thirteen words** |
| `--timeout 600`, plain binary (the sanitizer lane's clock) | 12,035 / 12,486, 91 unnamed lines | **12,052 / 12,486, 91 unnamed lines** |

The last row is the one to read sideways: the 600-second clock loses *other*
lines, and lost none of the twelve this phase fixed — which is why
`WPT_ASAN_ABSENT` stays at 120 with the same headroom Phase 1493 measured, and why
the bound is printed on every run rather than trusted.

`tests/suites/1515-a-listener-whose-global-is-not-fully-active-does-not-run.cpp`
holds twelve sentences, each of which the page answers as Chromium 158 does: the
four kinds of target before and after `f.remove()`, the shape of an event nobody
ran (`true/false/true/null/0`), a listener added after the removal, a
`handleEvent` getter never read, removal inside a listener and inside the capture
phase, `abort()` with no listener, adoption in both directions, and the two
things that must *not* change — an element out of the tree in a live document, and
a document no window ever showed.

## What the family still needs

The thirteen words are in `tests/wpt/README.md`. Of the 274 that remain, **192 are
three subsystems** the engine does not have (78 a scroll that fires `scrollend`,
61 an input channel for `testdriver`, 49 a real animation timeline — the same
three Phase 1440 counted, less what has landed since), and the rest are rules:
24 of `body-handler-own-attribute`, 28 of activation on a dispatched click, 7 of a
`Performance` that is not an `EventTarget`, 6 of `window.event`, 5 of a
cross-realm `handleEvent`, 4 of the incumbent global across frames, and six
singles. `not-fully-active-listeners` is off the list, and the four files that
asked it pass whole.
