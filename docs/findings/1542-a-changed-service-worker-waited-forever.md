# Finding 1542: a changed service worker waited forever

- **Phase:** [1542](../phases/1542-service-workers-update-their-scripts.md)
- **Suite:** `tests/suites/1542-service-workers-update-their-scripts.cpp`
- **Date:** 2026-12-28

## What a page saw

```js
const reg = await navigator.serviceWorker.register('/sw.js');
typeof reg.update;
// "undefined" -- there was no way to ask for an update check

// and after the server was deployed a new /sw.js:
// (a re-register installed the new worker, but with no active
// worker controlling this page it sat in `waiting` indefinitely;
// navigations kept being answered by the old script, and this
// page's fetches too once it was controlled by the old worker.)
```

Phase 1516 made workers register, install, activate and answer
fetches. Updating one was missing: no `update()`, a byte comparison
on `register()` that ignored the waiting worker, no
`importScripts`, and a waiting worker that only `skipWaiting` could
wake.

## What was found on the way

1. **`skipWaiting()` inside `waitUntil` never settles.** The promise
   `skipWaiting()` returns resolves when the worker reaches
   `activated`, which is after `install` settles. A handler written
   as `e.waitUntil(self.skipWaiting())` -- the form every example
   shows -- therefore deadlocks the install event against our
   lifecycle (the first version of the Phase 1542 suite hung exactly
   there, at `ready`, until its deadline). The suite calls
   `skipWaiting()` bare, which the engine's install-settle already
   honours; resolving the promise at activation *start* would let
   the `waitUntil` form through and is left as a possible later
   refinement, noted here because the deadlock is silent.
2. **`updatefound` ran on the worker's loop too.** Registration
   wrappers exist per realm, including the worker's own
   (`self.registration`). Dispatching the page's listeners on every
   wrapper's loop ran them twice -- once correctly on the page, once
   on a worker thread. Counting `updatefound` in the suite caught it
   (`found=2` where 1 was expected). Worker-realm wrappers are now
   marked at creation and skipped; a worker's own `updatefound`
   listeners share the record's listener list and are not dispatched
   separately, a known simplification.
3. **Imported scripts are part of a worker's bytes.** `importScripts`
   did not exist, so an importing worker was redundant at first
   evaluation. Implementing it by recording each import's URL and
   bytes on the worker record made the update comparison cover
   imports for free -- and the suite's import-only-change block
   (main script identical, `lib.js` changed) is the case that proves
   the recording, since the fetched main bytes alone compare equal.
4. **An update must revive an erased registration.** When the last
   worker of a registration goes redundant the record leaves the
   registry. Spawning from `update()` now re-registers the record,
   or the new worker would be installed into a registration no
   navigation could ever find.
