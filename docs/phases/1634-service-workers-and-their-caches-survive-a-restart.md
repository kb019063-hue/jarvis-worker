# Phase 1634: service workers and their caches survive a restart

[Finding 1634](../findings/1634-a-restored-worker-must-replay-its-imports-not-refetch-them.md).
The task is finished: [its task](../tasks/1368-service-workers-do-not-exist.md)
has no step left (push and notifications were never in it).

## What was wrong

Everything service-worker-shaped lived for the process: registrations
in a process-wide map, caches in another. Restart the browser and a
site's offline cache, its registration and its controlling worker
were all gone -- `getRegistrations()` answered empty and a page that
had been controlled came back uncontrolled. Step 6 of the task asked
for registrations and caches that are there after a restart, one
directory for each origin, with a limit.

## What changed

Persistence is opt-in, set by the host, as localStorage's is: the
interactive shell and the GUI server (`src/main.cpp`) enable it under
`/tmp/litebird-service-workers`; every other mode (and every suite
that does not ask) starts empty and stays in memory.

- **Layout**: `<root>/<one directory per origin>/registration.bin`
  and `caches.bin`, each written atomically (a `.tmp` sibling renamed
  over) so a kill mid-write cannot tear an origin's file. The
  directory name is the origin key sanitised; the origin key is also
  the first record inside each file, and a file whose contents do not
  parse is ignored.
- **Registrations** (`src/js/ServiceWorker.cpp`): the origin's file
  is rewritten on every registration change -- a worker spawning, an
  install settling into `waiting`, an activation, a worker going
  redundant, an erase. It holds each registration's active and
  waiting workers with their script bytes and the (URL, bytes) pairs
  they imported. An installing worker is not saved: a restart
  discards it, as a browser's does. On load, each saved worker is
  respawned from its bytes in the state it left in (`activated` or
  `installed`); evaluating its script is all that happens -- no
  install or activate event fires again for a state it already
  reached.
- **Imports replay, they are not refetched**: a restored worker's
  `importScripts` consumes its saved pairs in order, so the bytes it
  runs are the bytes it ran before the restart -- which is also what
  keeps `update()`'s byte comparison meaningful across a restart (a
  changed library on the server is an update, not a silent swap).
- **Caches** (`src/js/CacheStorage.cpp`): an origin's whole store --
  cache names in creation order, entries as stored -- is rewritten
  on every mutation (`put`/`add`/`addAll` through the one
  `store_entry`, entry and whole-cache `delete`, `open` creating).
- **The limit**: a per-origin quota over stored entries (bodies,
  URLs and headers), 16 MiB by default, host-settable. A
  `put`/`add`/`addAll` past it rejects with a `QuotaExceededError`
  DOMException and stores nothing; `addAll` rolls back to its
  pre-store snapshot, keeping its all-or-nothing promise.
- **`restart_service_worker_storage()`**: terminates and joins every
  worker thread, drops the in-memory registries (registrations,
  clients, caches) and loads the directory again -- a restart as a
  suite simulates one; a real restart is this, at process start.

## Measured

The new suite, `tests/suites/1634-service-workers-survive-a-restart.cpp`,
pointing the engine at a fresh temp directory, in four blocks: a
registration and its caches survive (after the simulated restart a
fresh page finds the registration with no re-register, its active
worker `activated` and answering fetches, both the worker's and the
page's cache entries intact, and `update()` against the saved bytes
a no-op; on disk, exactly one origin directory holding both files);
a waiting worker survives in its slot (v1 active, v2 waiting, from
their saved bytes); the quota (at 256 bytes: a 200-byte put and a
second crossing put reject `QuotaExceededError`, a small one stores,
and the failed big put is really absent); and caches with no
registration at all, whose deletion also persists. The suite
restores the default limit, disables persistence and removes its
directory before it ends, so no other suite runs under it.

`make test` passes every suite (1,384 with this one added, plus the
114 cross-origin checks; in this 3.9 GB sandbox again under
`MALLOC_ARENA_MAX=2`, as in Phase 1576); `make js-conformance`
1202/1203, `make dom-conformance` 678/678, `make wasm-conformance`
1226/1236 (10 listed, 0 unlisted) and `make wpt` 19735/20800 (1,065
listed, 0 unlisted) are unchanged in kind. The earlier
service-worker suites (1491, 1516 x2, 1542, 1576) pass unmodified:
with no directory set, behaviour is what it was.

web-platform-tests' `service-workers/service-worker/` is not
vendored, as before, so the suite above is the measure.
