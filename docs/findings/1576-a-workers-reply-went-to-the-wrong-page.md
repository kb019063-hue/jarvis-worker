# Finding 1576: a worker's reply went to the wrong page

- **Phase:** [1576](../phases/1576-service-workers-exchange-messages-with-their-pages.md)
- **Suite:** `tests/suites/1576-service-workers-exchange-messages.cpp`
- **Date:** 2026-12-29

## What a page saw

```js
// page A (earlier block) registered a worker and got a reply fine.
// a later page B, on the same thread, posted through a transferred
// MessagePort; the port's reply arrived at B -- but the worker's own
// answer, posted to the client it believed was the sender, was
// delivered to A's listeners:

navigator.serviceWorker.addEventListener('message', (e) => {
  // fired on the wrong page, carrying B's round-trip data
});
```

Page-to-worker `postMessage` has to say *which* page is the source
(the event's `source` is that page's `Client`, and the worker's
reply goes back through it). The natural key is the sending realm's
intrinsics -- but in this engine intrinsics are per *agent*, and in
the test harness every page on the test thread is the same agent.
The first page's container state matched the key, so every later
page's messages were attributed to it.

## What was found on the way

1. **Match the client by document URL first.** A realm knows its
   document's URL, which is href-normalised and therefore directly
   comparable with a client record's URL, and pages of one origin
   usually differ there. `container_for_current_realm` now matches
   on the realm document's URL against the client records, using
   the realm key only as a tie-break. The residual case -- two
   same-URL pages on one agent in synthetic tests -- can still
   mis-pick, which is acceptable for now: a real browser has one
   page per agent-realm pairing here. The suite's block 4 (port
   round trip) is the case that caught it: the port reply arrived
   because ports carry their own routing, while the
   `source.postMessage` answer went astray.
2. **A live worker thread is a permanent tenant.** Nothing in the
   steps so far could stop a worker: no `unregister()`, and
   redundant workers terminate only when replaced. A suite that
   leaves five workers ticking their loops keeps five threads (and
   their malloc arenas) for the remaining ~900 suites of `make
   test`, which in a small sandbox is enough to OOM-kill the run
   near the end -- and to starve timing-sensitive suites on the
   way. `registration.unregister()` now exists (Phase 1576), the
   suite calls it at the end of every block, and it also drops the
   registration's GC root provider, without which the registration
   and its wrapper would be rooted for the life of the process.
3. **Container states are retained by design, and it shows.**
   Client records live in a process-wide registry keyed by origin
   and are never evicted (they are how `matchAll` finds pages whose
   JS realms are long gone -- the record is what matters, and
   block 2 of the suite relies on exactly that). But a record also
   holds the page's listeners, so a page that never removes them
   keeps its realm graph reachable through the registry. The suite
   removes every listener before unregistering; a browser would
   drop the whole client when the page closes, which we do not
   model yet. Worth remembering when step 6 (the disk) designs
   what a client record persists.
