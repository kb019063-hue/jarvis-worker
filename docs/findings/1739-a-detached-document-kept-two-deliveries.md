# Finding 1739: The engine kept two of a removed frame's deliveries running

Phase 1688 stopped one timer of a detached document and said plainly what it
had not stopped: *the rest of that boundary — every other task a detached
document's loop still runs*. This is the rest of it, measured first.

**What was measured.** One page, one iframe, ten kinds of work started in the
iframe's realm, the iframe removed from the tree in the same script, and the
answers read 400 ms later. The same page and the same script ran in the
reference browser, Chromium 158.0.0 (`@sparticuz/chromium`, the copy
`make reference-diff` uses), through a driver that awaits the page's own
report.

| started in the frame | Chromium 158 | the engine, before | after |
| :--- | :--- | :--- | :--- |
| `setTimeout` | — | — | — |
| `setInterval` | — | — | — |
| `requestAnimationFrame` | — | — | — |
| `requestIdleCallback` | — | — | — |
| `window.postMessage` to it | — | — | — |
| `MessagePort` message (**two**: one queued before the removal, one after) | **—** | **ran, ran** | — |
| `MutationObserver` callback (**two**: a mutation before, a mutation after) | **—** | **ran, ran** | — |
| `Worker` `message` | — | — | — |
| `Promise.then` | ran | ran | ran |
| `queueMicrotask` | **ran** | ran | ran |

The two in bold are the finding. Everything else already answered the browser,
which is why Phase 1688's fix looked so small: the timers had
`browsing_realm_of`, and the listener path had `document_is_detached_frame`,
and the two deliveries in the middle had neither.

**Why the microtask is the line, and not an exception to it.** A microtask
belongs to the agent, not to a document: the browser ran the frame's
`queueMicrotask` after the frame was gone, so does this engine, and it does now
that the other two stop. That is the whole difference between "the document
runs none of its tasks" and "the realm is dead" — and the engine's realm is
deliberately *not* dead (Phase 1182 keeps it standing so a script that holds
one of its objects is not torn out from under it), which is why every one of
these has to be said rather than inherited.

**Why Chromium's answer is "nothing at all" here.** The browser discards the
frame's context when the frame leaves the tree, so there is no port and no
observer left to deliver to. This engine has decided, since Phase 1182, to keep
the realm; a kept realm that answers the browser means asking the predicate
before every delivery it makes on the document's behalf. That is what Phase
1498 did for listeners, Phase 1688 for one timer, and this phase for the port
and the observer.

**What it did not make.** A `fetch()` started in the frame before it was
removed still resolves here and is rejected in Chromium; the browser's
rejection comes from the discarded context, not from a rule about documents,
and nobody has measured which of the two answers a page should get from a
*retained* realm — it stays open, unclaimed. Also untouched: the canvas
context-loss, the interface-object hiding and the 32-realm cap of row 1111, and
the `AbortSignal.any()` half of row 1616 (#1681).

Phase [1739](../phases/1739-a-detached-document-delivers-nothing.md) closes
this much of it.
