# Finding 1516: a page that named its service worker got undefined

- **Phase:** [1516](../phases/1516-service-workers-register-install-and-activate.md)
- **Suite:** `tests/suites/1516-service-workers-register-install-and-activate.cpp`
- **Date:** 2026-12-27

## What a page saw

```js
navigator.serviceWorker;
// undefined
isSecureContext;   // on http://127.0.0.1:8080
// false
```

`navigator.serviceWorker`, `ServiceWorker` and
`ServiceWorkerRegistration` were `undefined`, and the one secure-context
answer a local page did get was wrong for loopback. Phase 1516 is step 2
of [the task](../tasks/1368-service-workers-do-not-exist.md):
registration and the life of a worker.

## What was found on the way

1. **`eval` swallows a throwing script.** The interpreter's `eval`
   reports `Uncaught ...` and answers `undefined`; it does not throw.
   Registration has to know whether the worker script ran, so it uses
   `run`, which propagates — a script that throws while evaluating
   rejects the register promise instead of installing an empty worker.
2. **A realm's prototypes must be reached through the realm.** The first
   design cached one set per realm in a process-wide map keyed by the
   realm's intrinsics. Unrooted, the cached prototypes were collected
   when their realm died and the next realm to reuse the address crashed
   in an unrelated canvas suite; rooted forever, they inflated the live
   heap until suite 1177's collection-count comparison moved. Resolving
   the prototypes through the constructors installed as globals — the
   way script reaches them — ends both: they live exactly as long as
   their realm.
3. **`set_payload_captured` is only sound before the value is copied.**
   Its own header says so; called after the constructor had been copied
   into its prototype's `constructor` property, the collector's payload
   accounting kept the whole install set alive past its realm's death —
   about 85 cells per realm, caught by suite 1008's exact live-cell
   count. Set beside `set_property("prototype")`, as the cache's
   constructors do, it is exact.
4. **A native function has no cell until `function_cell()` makes one.**
   Its properties sit in a loose table, so a stash kept on the
   constructor has to go through `function_cell()` — or, here, ride in
   the payload captures, where script cannot see it at all.
