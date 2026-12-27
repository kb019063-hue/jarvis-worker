# Finding 1491: a page that named caches got a ReferenceError

- **Phase:** [1491](../phases/1491-caches-answer-in-a-page-and-in-a-worker.md)
- **Suite:** `tests/suites/1491-caches-answer-in-a-page-and-in-a-worker.cpp`
- **Date:** 2026-12-27

## What a page saw

```js
const cache = await caches.open('v1');
// ReferenceError: caches is not defined
```

Nothing in the repository measured it: `navigator.serviceWorker`,
`ServiceWorker`, `caches`, `Cache` and `CacheStorage` were all
`undefined`, and no vendored web-platform-tests asked. Service workers
stood in `ROADMAP.md` as a non-goal until 23 December 2026, so it was no
defect of a phase; it was a door that was not there. Phase 1491 is the
first step (the cache, usable with no worker), per
[the task](../tasks/1368-service-workers-do-not-exist.md).

## What was found on the way

1. **`put` reads the response it is handed.** A response put in a cache
   has its body taken: afterwards `bodyUsed` is true, and putting an
   already-used body is a TypeError — as are a non-GET request, a 206
   response and a `Vary: *` response, the three refusals the spec lists
   beside it.
2. **Replacing an entry moves it.** Putting a URL the cache already holds
   removes the old entry and appends the new one, so `keys()` answers in
   the order of last putting. `CacheStorage.match` asks the caches in
   creation order and takes the first that answers.
3. **`addAll` fetches first, then puts.** A failure part-way — an
   unparseable URL, a non-OK answer — rejects the whole promise and
   stores nothing, not even the entries already fetched.
4. **An async continuation captured its own step by reference.**
   `addAll`'s fetch-in-turn loop held its next step in a local
   `std::function` the reactions named by reference; the native call
   returned, the local died, and the next fetch's reaction used freed
   memory (the suite segfaulted in its fourth block). The step and its
   state are shared now, captured by value — worth remembering wherever a
   reaction outlives the call that registered it.
