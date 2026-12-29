# Finding 1516 (step 3): fetch events were never dispatched

- **Phase:** [1516](../phases/1516-service-workers-register-install-and-activate.md)
- **Suite:** `tests/suites/1516-service-workers-answer-fetches.cpp`
- **Date:** 2026-12-27

## What a page saw

```js
await fetch('/api/data');
// always the network's answer, even with an activated service worker
// whose fetch handler would have answered from a cache. The worker's
// fetch listeners never ran: there was no FetchEvent, and nothing in
// the loader asked the worker anything.
```

Step 2 made workers register, install and activate. Until step 3 the
worker still answered nothing: `FetchEvent` did not exist in its scope,
and page loads went straight to the network, so a cache-first service
worker was a script that ran but was never consulted.

## What was found on the way

1. **Two load paths, two interception points.** `fetch()` and
   subresources go through `load_for_page`, but an http(s) navigation
   goes through `load_navigation` and never touches it. A controlled
   navigation therefore cannot be intercepted from one place; both
   paths were hooked, and the navigation path also marks the new client
   controlled (with `controllerchange`) whether the worker answers or
   falls through — the control comes from the scope, not the answer.
2. **The asking thread must wait, with a limit.** A load runs
   synchronously on the page's thread; the worker's listeners run on
   the worker's own event loop and thread. The load posts a task to the
   worker loop and blocks on a condition variable — but a worker that
   never answers cannot wedge the page's load forever, so the wait is
   capped (five seconds) and a timeout falls through to the network.
   The worker thread's late answer finds its dispatch abandoned and is
   discarded.
3. **Only the registration's own fetch is exempt.** A script being
   registered is fetched through the same loader code; without an
   exemption the old worker would answer the new script's fetch. The
   context flag `bypass_service_worker` carries that exemption, and
   every other load of a controlled client is asked.
4. **A streamed answer is read on the worker thread.** The page thread
   cannot safely consume a body stream owned by the worker's realm, so
   the worker reads its answer's body to the end where it lives and
   hands back plain bytes; the loader builds an ordinary response from
   them. Likewise a rejected or malformed `respondWith` becomes a
   network error on the page side, which is what `fetch()` reports as
   a `TypeError`.
