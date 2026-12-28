# Phase 1491: caches answer in a page and in a worker

[Finding 1491](../findings/1491-a-page-that-named-caches-got-a-referenceerror.md).
What is left is [its task](../tasks/1368-service-workers-do-not-exist.md).

## What was wrong

`navigator.serviceWorker`, `caches`, `Cache` and `CacheStorage` were
`undefined`: a page that named `caches` without a guard got a
ReferenceError, and nothing could work offline. Service workers became a
goal on 23 December 2026 (Wave 8), and their first step needs no worker at
all: the cache itself, which a page and a worker can both use.

## What changed

- **`src/js/CacheStorage.cpp`** is the Cache Storage API, in memory, one
  store per origin shared by that origin's pages and workers:
  `CacheStorage.open/has/delete/keys/match` and
  `Cache.put/add/addAll/match/matchAll/delete/keys`, behind the `caches`
  object and two constructors that are illegal to call, as in a browser.
  An entry is stored as plain data — the request's method, URL and
  headers, and the response's status, headers and bytes — and matching
  follows the spec: method, URL (the query ignored, or the stored URL
  began by the given one, as asked), then `Vary` against the stored
  request's headers. `put` refuses what a browser refuses: a non-GET
  request, a 206 response, an already-used body, a `Vary: *` response;
  putting a URL again replaces its entry, at the end. `add` fetches and
  refuses a non-OK answer; `addAll` fetches everything first, so a failure
  anywhere has stored nothing. A streamed response body is read to its
  end and stored, and putting reads a body, so it is used afterwards.
- **Installed in three realms**: the page's (`JsInterpreter.cpp`, mirrored
  on `window`), a worker's over the interpreter's own with the worker
  script's origin (`Worker.cpp`), and the bytecode VM's (`VM.cpp`). A
  data-URL worker's origin is opaque, so its caches are its own.

Registrations, fetch events, updates and persistence are the later steps
of [the task](../tasks/1368-service-workers-do-not-exist.md); nothing here
answers a fetch yet.

## Measured

The new suite, `tests/suites/1491-caches-answer-in-a-page-and-in-a-worker.cpp`,
in eight blocks: the storage's bookkeeping (creation order, `has`,
`delete`, the illegal constructors); put/match with `ignoreSearch` and
`prefixMatch`, `keys` answering the stored requests, replacement moving
an entry to the end; each of `put`'s refusals as a TypeError rejection;
`add` and `addAll` over `data:` URLs with `addAll` storing nothing when
one URL does not parse; `Vary` deciding a match until `ignoreVary`; a
streamed body put and matched, used after putting; `CacheStorage.match`
asking caches in creation order; and a worker putting and matching in
its own caches and answering its page.

`make test` passes every suite (1,281 with this one added);
`make js-conformance` 1202/1203, `make dom-conformance` 678/678,
`make wpt` 11513/11770 (257 listed, 0 unlisted) and
`make wasm-conformance` 1218/1236 (18 listed, 0 unlisted) are unchanged.
web-platform-tests' `service-workers/cache-storage/` is not vendored in
`tests/wpt`, so the suite above is the measure for now.
