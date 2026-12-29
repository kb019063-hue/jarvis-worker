# Finding 1634: a restored worker must replay its imports, not refetch them

- **Phase:** [1634](../phases/1634-service-workers-and-their-caches-survive-a-restart.md)
- **Suite:** `tests/suites/1634-service-workers-survive-a-restart.cpp`
- **Date:** 2026-12-29

## What a page saw

```js
// before the restart: old-waiting answers 'v1', update() is a no-op
const reg = await navigator.serviceWorker.getRegistration();
await reg.update();
reg.waiting;   // the v2 worker, installed

// after the restart, if a restored worker refetched its imports:
// the server's lib.js was redeployed meanwhile, so the "same"
// waiting worker now runs different code than the one that
// installed -- and update() byte-compares the new script against
// bytes that include the refetched library, so the swap is
// invisible to the one check meant to catch it.
```

## What was found on the way

1. **A worker's identity is its bytes, imports included.** Phase
   1542 made `importScripts` record what it pulled in, because an
   imported change must read as an update. Persistence has to keep
   the same bargain: a restored worker that refetched would run
   whatever the server serves *now*, silently becoming a different
   worker in its old slot. So the saved (URL, bytes) pairs are
   replayed in order during the restored evaluation
   (`restored_imports` on the worker record), and `importScripts`
   only fetches for a worker that is genuinely evaluating for the
   first time. The pairs had to become a first-class record:
   `import_bytes` is a concatenation built for comparison, and
   splitting it back into pairs is ambiguous when a body contains a
   newline, a URL, and a newline -- so `importScripts` now records
   the pairs beside the concatenation.
2. **A restored lifecycle must not run.** Respawning a saved worker
   through the fresh path would fire `install` (and for the active
   worker, `activate`) a second time, re-running whatever those
   handlers do -- cache seeding, claims, version bumps. The thread
   now knows its restored state and stops after evaluation: an
   `activated` worker is activated, an `installed` one waits, and
   neither event fires again. The suite's block 1 leans on this:
   its worker seeds a cache entry in `activate`, and after the
   restart the entry is there because the file says so, not
   because the handler ran twice.
3. **Write-through or it did not happen.** There is no shutdown
   hook to flush at, and a browser that is killed (the common way
   restarts actually happen) would lose anything merely marked
   dirty. So every slot change rewrites the origin's file:
   spawn, install-settle, activation, redundancy, erase -- the
   last one matters, because `unregister()` persists as an empty
   registration list, and a registration that only *looked*
   unregistered would resurrect on the next start. The same
   write-through shape serves caches, whose mutations all funnel
   through `store_entry` except `delete`/`open`, which persist at
   their own sites.
4. **Quota breaks `addAll`'s atomicity unless it rolls back.**
   `addAll` stores entry by entry; a quota rejection in the middle
   would leave the earlier ones stored, which the spec's
   fetch-all-first shape forbids. The store now snapshots the
   origin before the loop and restores it (in memory and on disk)
   when any entry does not fit, rejecting the whole `addAll` with
   `QuotaExceededError`.
