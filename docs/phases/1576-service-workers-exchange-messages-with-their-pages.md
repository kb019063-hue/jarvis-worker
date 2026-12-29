# Phase 1576: service workers exchange messages with their pages

[Finding 1576](../findings/1576-a-workers-reply-went-to-the-wrong-page.md).
What is left is [its task](../tasks/1368-service-workers-do-not-exist.md).

## What was wrong

A page and its service worker could not talk to each other: there was
no `postMessage` on `ServiceWorker`, no `Client`/`WindowClient` in the
worker global, and `clients.matchAll`/`clients.get` answered with
empty lists. A worker that wanted to tell its page "the cache is
updated" had no way to say so, and a page had no way to ask.

## What changed

All in `src/js/ServiceWorker.cpp`, reusing the structured-clone and
MessagePort machinery of dedicated workers:

- **`ServiceWorker.prototype.postMessage`** (page to worker): the
  message is structured-cloned on the sending agent, transfer list
  included (a clone failure throws `DataCloneError` on the sender,
  as in a dedicated worker). The worker thread receives a
  `message` event whose `data` is the clone, `origin` is the page's
  origin, `source` is a `Client` object for the sending page (or
  `null` when the sender cannot be identified), and `ports` are the
  transferred ports materialised in the worker's realm. Posting to a
  redundant worker, or one with no loop to deliver to, drops the
  message silently.
- **`Client.prototype.postMessage`** (worker to page): through
  `clients.matchAll` a worker can now post to each controlled client;
  the page's `message` event carries `source` = the
  `ServiceWorker` object (identical to `registration.active`) and
  `origin` = the worker script's origin. Delivery is a task on the
  page's loop, rooted while it waits.
- **`clients.matchAll`** (worker global): lists this origin's window
  clients -- only those controlled by this worker, unless
  `includeUncontrolled` -- each as a cached `WindowClient` (the same
  object `clients.get` returns). **`clients.get(id)`** resolves that
  client or `undefined`, promises in both cases.
- **`Client`/`WindowClient`** in the worker global (illegal
  constructors): `id` is a stable `client-N`, `url`, `type` is
  `"window"`, `frameType` is `"top-level"` and `visibilityState` is
  `"visible"` (every client we model is a top-level page).
  `focus()` marks that client the focused one of its origin and
  resolves with it. `navigate(url)` re-targets the client record
  (resolving against the client's URL, refusing cross-origin with a
  rejected TypeError, firing `controllerchange` if the controller
  changes) -- the record only: no page is loaded, there is no window
  machinery to load one into.
- **`FetchEvent.clientId`** now carries the requesting client's id
  (empty for a navigation's own fetch, the client id for fetches a
  controlled page makes).
- **`registration.unregister()`** (the missing lifecycle verb this
  step needed): clients the registration's workers controlled become
  uncontrolled (`controllerchange` fires), the workers go redundant
  and their threads terminate, the registration leaves the registry,
  and its GC root provider is dropped so an unregistered
  registration is not rooted for the life of the process. Resolves
  `true`.

Then the disk is the last step of
[the task](../tasks/1368-service-workers-do-not-exist.md).

## Measured

The new suite, `tests/suites/1576-service-workers-exchange-messages.cpp`,
serves scripts in-process, in five blocks: page-to-worker and
worker-to-page echo (`data` and `origin` both ways, `source.url`,
`source.type`, `source.id`, empty `ports`, and the container event's
`source === registration.active`); a broadcast through
`matchAll` controlled-only (two controlled pages reached, an
uncontrolled third not listed) and with `includeUncontrolled` (all
three listed); `clients.get` returning the `matchAll` object, the
client fields (`window`, `top-level`, `visible`, `focused`), an
unknown id reading `undefined`, `FetchEvent.clientId` equal to the
client's id, and `navigate()` re-targeting the client; a transferred
`MessagePort` carrying traffic both ways; and posting to a redundant
v1 worker (dropped silently) while v2 answers and serves fetches.
Every block ends with `unregister()`, so no worker thread outlives
its suite.

`make test` passes every suite (1,341 with this one added, plus the
114 cross-origin checks); `make js-conformance` 1202/1203,
`make dom-conformance` 678/678, `make wasm-conformance` 1218/1236
(18 listed, 0 unlisted) and `make wpt` 19612/20800 (1,188 listed, 0
unlisted; the pinned corpus grew since Phase 1542) are unchanged in
kind. web-platform-tests' `service-workers/service-worker/` is not
vendored, as before, so the suite above is the measure for now.

One local caveat: in this sandbox (3.9 GB) the full `make test` run
needs `MALLOC_ARENA_MAX=2` -- without it the process is OOM-killed
near the end. The base tree passes the same run, marginally; worker
threads' malloc arenas are retained for the life of the process,
and a suite that spawns five workers and ten pages is enough to tip
a run that was already near the limit. It is a sandbox memory limit
being met, not a leak found: with arenas capped, RSS stays flat and
all 1,341 suites pass. On a runner with ordinary memory it is a
non-issue, as Phase 1542's CI already showed.
