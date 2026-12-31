# Phase 1739: A detached document's message ports and observers deliver nothing

**What was wrong.** Phase 1688 stopped one timer of a document removed from the
window's tree and said what it had not stopped: the rest of that boundary.
This phase measured the rest rather than assuming it, and found two deliveries
still running, both of them tasks of the document that the browser never makes:

- a `MessagePort` message sent to a port whose owner is the removed frame —
  both the one queued before the removal and the one queued after it arrived,
  and the frame's `onmessage` ran;
- a `MutationObserver` of the removed frame's document — a callback for a
  mutation made before the removal and one for a mutation made after it both
  ran, where the browser runs neither.

**How it was measured.** Ten kinds of work started in an iframe's realm, the
iframe removed in the same script, answers read 400 ms later, once in this
engine and once in Chromium 158.0.0 — the reference browser `make
reference-diff` uses, the package `@sparticuz/chromium` in `build/reference`,
driven by puppeteer with the page's own report awaited. The table is in
[finding 1739](../findings/1739-a-detached-document-kept-two-deliveries.md);
it is the whole boundary, not a sample: timers, `requestAnimationFrame`,
`requestIdleCallback`, a `postMessage` to the window and a `Worker`'s message
already answered the browser, and a `Promise.then` and a `queueMicrotask` still
run in the browser after the frame is gone, because those belong to the agent.

**The mend.** Two guards, one on each delivery, both asking the predicate Phase
1498 wrote — the same one Phase 1688 put in front of the timer:

```cpp
// DomObserverBindings.cpp, in the delivery microtask
if (r->document && document_is_detached_frame(*r->document)) {
    ObserverPart& part = r->part<ObserverPart>();
    part.microtask_queued = false;
    part.pending.clear();
    return;
}
```

```cpp
// DomWindowBindings.cpp, in the posted task, after the realm is found
if (realm->document && dom::document_is_detached_frame(*realm->document)) {
    { std::lock_guard<std::mutex> lock(state->pending_mutex);
      state->pending.clear();
      state->delivery_queued = false; }
    return;
}
```

The whole port queue goes, not the one message: a document that has left the
tree cannot become active again, so a message left behind could only ever be
delivered wrongly. The observer's records go the same way.

**Measured.**

| | before | after |
| :--- | :--- | :--- |
| the probe, engine vs Chromium 158 | port ×2, observer ×2 ran that the browser does not | **the same lines as the browser** |
| `make test`, suite `a_detached_documents_ports_and_observers_deliver_nothing` | fails (`signal 6`, the assertion) | **passes** |
| `make wpt` | 19,864 / 20,837, 973 listed | **unchanged**, 973 listed, 0 unlisted |
| `run_wpt.py --filter dom/abort` | 36 / 37 | **unchanged** |
| `docs/metrics.json`, `WPT_FLOOR` | — | **not touched: no scoreboard moved** |

The full `make test` on this two-core box is subject to the sandbox's rotating
worker-startup flake, as in Phases 1620/1647/1666 and 1688: the run that carried
this suite failed in `worker_mime_policy_enforces_javascript_content_types`,
which passes alone on the same tree, and CI's `Build & unit tests` is where the
whole run is judged.

The suite asserts `gone-microtask,top-observer,top-port:page` — the page's own
port and observer deliver, the frame's deliver nothing, and the microtask the
frame queued still runs, so what stopped is the document's tasks and not the
agent's microtask queue. It was run against the tree without the two guards
first, where it fails on that line.

**What it did not make.** A `fetch()` started in the frame before the removal
still resolves here where Chromium rejects it; that difference belongs to the
browser discarding the frame's context, not to a rule about documents, and
what a *retained* realm should answer is unmeasured. Also untouched: the canvas
context-loss, the interface-object hiding and the 32-realm cap of row 1111, the
plain `EventTarget` of a detached realm, and the `AbortSignal.any()` half of
row 1616, which is #1681's.

**The task it leaves.**
[`docs/tasks/1739-a-detached-document-delivers-nothing.md`](../tasks/1739-a-detached-document-delivers-nothing.md)
holds this phase's boundary as it now stands, and the pieces of it that are
still open.
