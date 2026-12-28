# Phase 1542: service workers update their scripts

[Finding 1542](../findings/1542-a-changed-service-worker-waited-forever.md).
What is left is [its task](../tasks/1368-service-workers-do-not-exist.md).

## What was wrong

Deploying a new service-worker script changed nothing observable:
`ServiceWorkerRegistration.update` was `undefined`, a re-`register` of
changed bytes was compared only against the active and installing
workers (never the waiting one), a new worker waited behind the active
one until something called `skipWaiting` -- even when the active worker
controlled no client at all and activating was invisible -- and
`importScripts` did not exist in the worker global, so a worker using
it failed to evaluate, and nothing a worker imported counted anywhere
when bytes were compared.

## What changed

- **`update()`** (`src/js/ServiceWorker.cpp`): `registration.update()`
  fetches the registration's script (bypassing service workers, as a
  registration's own fetches must), then fetches what the newest
  worker imported, and byte-compares the lot with that worker's bytes
  (its script plus its imports, in evaluation order). Unchanged: the
  promise resolves with the registration and nothing else happens.
  Changed: a new worker installs (`updatefound` fires, the previous
  installing worker goes redundant) and the promise resolves with the
  registration when the check completes. A fetch that fails, or a
  script that is not ok, rejects `update()` with a TypeError and
  changes nothing. `register()` now runs the same comparison --
  against the newest worker, waiting included -- instead of its
  narrower active/installing check, so re-registering changed bytes
  is an update, and unchanged bytes are a no-op.
- **Activation when nobody is disturbed**: a worker that finishes
  installing now activates at once not only on `skipWaiting` or when
  there is no active worker, but also when the active worker controls
  no client. A newer waiting worker that replaces an older waiting
  one (or is skipped past at activation) makes the replaced worker
  redundant.
- **`importScripts`** in the worker global: fetches (same-origin,
  JavaScript MIME only, as dedicated workers require) and evaluates
  each script on the worker thread, recording URL and bytes on the
  worker record -- which is what makes an imported script's change
  an update even when the main script is byte-identical.
- **`updatefound` dispatch**: listeners are page listeners, so they
  are now dispatched on page loops only. Worker-scope registration
  wrappers (realms whose intrinsics are marked when the wrapper is
  made for `self.registration`) are skipped; before, the same
  listeners could run a second time on a worker's loop.

Messages and clients are the next step of
[the task](../tasks/1368-service-workers-do-not-exist.md), then the disk.

## Measured

The new suite, `tests/suites/1542-service-workers-update-their-scripts.cpp`,
serves scripts from one in-process HTTP server whose routes change
between phases (no-store, so the loader's cache cannot answer an
update with yesterday's bytes), in six blocks: unchanged bytes
(update() and re-register are no-ops, the same active worker);
changed bytes under skipWaiting+claim (updatefound once, old worker
redundant, controllerchange, the new worker answering); a waiting
worker held behind a controlling active worker, then replaced by a
second update (the first waiting worker redundant, still the old
answers); no client controlled (the update activates with no
skipWaiting); failures (a 404 script rejects update() with TypeError
and changes nothing; a changed script that throws makes only the new
worker redundant); and an import-only change (main script identical,
lib.js changed: updatefound fires and the new worker answers with
the new import's value).

`make test` passes every suite (1,320 with this one added);
`make js-conformance` 1202/1203, `make dom-conformance` 678/678,
`make wpt` 19006/20137 (1,131 listed, 0 unlisted) and
`make wasm-conformance` 1218/1236 (18 listed, 0 unlisted) are
unchanged in kind (the corpora grew on `main` since Phase 1516).
web-platform-tests' `service-workers/service-worker/` is not
vendored, as before, so the suite above is the measure for now.
