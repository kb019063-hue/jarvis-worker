# Service workers do not exist

`navigator.serviceWorker`, `ServiceWorker`, `caches`, `Cache` and `CacheStorage`
are `undefined`. A site that guards the registration works without one; nothing
works offline, and one that names `caches` without a guard gets a
ReferenceError. (Read on 23 December 2026, with `main` at `16932b77f`.)
ROADMAP.md listed this as a deliberate non-goal until that day, when the person
made it a goal (Wave 8).

**Cache and CacheStorage since Phase 1491**
([phase](../phases/1491-caches-answer-in-a-page-and-in-a-worker.md),
[finding](../findings/1491-a-page-that-named-caches-got-a-referenceerror.md)):
`caches`, `CacheStorage` and `Cache` answer in a page and in a worker, in
memory — `open`, `has`, `delete`, `keys`, `match`, `put`, `add`, `addAll`,
`matchAll`, and `Vary`. The suite is
`tests/suites/1491-caches-answer-in-a-page-and-in-a-worker.cpp`.

**Registration and the life of a worker since Phase 1516**
([phase](../phases/1516-service-workers-register-install-and-activate.md),
[finding](../findings/1516-a-page-that-named-its-service-worker-got-undefined.md)):
`navigator.serviceWorker` exists in a potentially trustworthy context --
`isSecureContext` now agrees about `http://127.0.0.1` too. `register` fetches
the script, refuses a cross-origin URL and an over-wide scope (with
`Service-Worker-Allowed`), and runs it on its own thread; `install` and
`activate` are dispatched and waited on, `skipWaiting` and `clients.claim`
work, and `ready`, `getRegistration`, `getRegistrations` and `controller`
answer. The suite is
`tests/suites/1516-service-workers-register-install-and-activate.cpp`.

**Fetch events since Phase 1516 (step 3)**
([phase](../phases/1516-service-workers-register-install-and-activate.md#step-3-fetch-events),
[finding](../findings/1516-fetch-events-were-never-dispatched.md)):
a navigation, a subresource and a `fetch()` of a controlled page ask
the worker before the network; `respondWith` answers (a promise may),
a rejection or a malformed answer is a network error, and no answer
falls through. The worker has a thread of its own that a load waits for
with a five-second limit. The suite is
`tests/suites/1516-service-workers-answer-fetches.cpp`.

**Updates since Phase 1542**
([phase](../phases/1542-service-workers-update-their-scripts.md),
[finding](../findings/1542-a-changed-service-worker-waited-forever.md)):
`registration.update()` fetches the script and byte-compares it (with
what the newest worker imported via the now-existing `importScripts`)
against that worker: unchanged bytes are a no-op, changed bytes fire
`updatefound` and install a new worker, which activates at once when
the active worker controls no client and otherwise waits. `register()`
runs the same comparison. The suite is
`tests/suites/1542-service-workers-update-their-scripts.cpp`.

**Messages and clients since Phase 1576**
([phase](../phases/1576-service-workers-exchange-messages-with-their-pages.md),
[finding](../findings/1576-a-workers-reply-went-to-the-wrong-page.md)):
`postMessage` both ways with structured clone and transferred ports,
`message` events whose `source` is the page's `Client` (from the worker) or
the `ServiceWorker` (from the container), `clients.matchAll` and
`clients.get`, `Client`/`WindowClient` with `focus()` and a record-only
`navigate()`, `FetchEvent.clientId`, and the lifecycle verb that was missing,
`registration.unregister()`. The suite is
`tests/suites/1576-service-workers-exchange-messages.cpp`.

**The disk since Phase 1634**
([phase](../phases/1634-service-workers-and-their-caches-survive-a-restart.md),
[finding](../findings/1634-a-restored-worker-must-replay-its-imports-not-refetch-them.md)):
with a host-set directory, registrations and caches persist under one
directory per origin and are there after a restart -- active and waiting
workers respawn from their saved bytes (imports replayed, no lifecycle
refired), caches with their creation order -- under a per-origin quota
(16 MiB by default; past it, `QuotaExceededError`). The interactive shell
and GUI server enable it; every other mode starts empty. The suite is
`tests/suites/1634-service-workers-survive-a-restart.cpp`.

That was the last step: the task is done.

Push and notifications are not part of this.

## Files

`src/js/CacheStorage.cpp` for the cache (since Phase 1491),
`src/js/ServiceWorker.cpp` for the registrations (since Phase 1516);
`src/js/Worker.cpp` for a worker with another global;
`src/net/ResourceLoader.cpp` and `src/net/Fetch.cpp` for the fetch events;
`src/js/DomWindowBindings.cpp` for `navigator`

## Described in

Service Workers (W3C); Fetch, "HTTP fetch", for where the worker is asked

## Note

web-platform-tests has `service-workers/cache-storage/` for step 1 and
`service-workers/service-worker/` for the rest. The second needs a server that
runs Python handlers, which `tools/conformance/run_wpt.py` does not have: say in
the pull request what was asked instead.
