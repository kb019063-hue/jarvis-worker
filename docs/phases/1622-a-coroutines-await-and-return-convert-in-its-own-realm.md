# Phase 1622: an `await` and a `return` of a coroutine convert in the coroutine's realm

Finding 1622. Task: "An error a built-in throws belongs to the built-in's realm, and a call gives the caller's realm back" ([task](../tasks/1530-an-error-a-built-in-throws-belongs-to-the-built-ins-realm.md)), its "Still open" clause on the realm of a job and of a resumed coroutine.

## What was wrong

A coroutine's body runs on a thread of its own, and that thread's current realm is set when the body starts, so the body's own steps have always had the right realm. Its driver did not. `drive_coroutine` runs in whichever promise job resumes the body, and the value an `await` or a `return` hands over is converted there: `Promise::to_promise` for an `await`, `Promise::resolve` for a `return`. Both read `then`, and a revoked proxy refuses that read with a `TypeError`. The driver ran in the resumer's realm, so the page's `TypeError` came out where the coroutine's own realm's was right.

Measured in an iframe, against Chromium 158, with the proxy made in the frame:

| the frame's async function | Chromium 158 | base |
| :--- | :--- | :--- |
| `await null;` then `await r.proxy` (revoked), caught | frame | page |
| `await null;` then `return await r.proxy` (revoked), caught | frame | page |
| `await null;` then `return r.proxy` (revoked), rejects | frame | page |
| `await null;` then `r.proxy.x` (revoked), caught in the body | frame | frame |

The last row was already right: the body's own access is made on the body's thread. An async generator's `yield` and `return` of a revoked proxy were also already right in base, so the change is kept to `drive_coroutine`.

## What changed

- `include/litebird/js/Generator.hpp`: `GeneratorData` records the realm its body was made in (`realm`).
- `src/js/JsEval.cpp`: `spawn_frame` sets that realm from the interpreter that makes the frame, and `drive_coroutine` enters it with a `CallRealmScope` for the length of its steps. The first segment of an async function already runs inside its own call, so it is unchanged.

The body's thread keeps its own current realm, so nothing in the body moves.

## Verification

- `make -j2 suite SUITE=tests/suites/1622-a-coroutines-await-and-return-convert-in-its-own-realm.cpp`: passes on this branch. With the two changed files stashed, the suite fails on the three cases the table gives as `base`, the first three rows, and passes on the fourth and on its page-realm controls.
- `TZ=UTC make -j2 test`: see the record in the pull request.
- test262 before and after on `built-ins/Promise`, `built-ins/AsyncFromSyncIteratorPrototype`, the async function, async arrow, async generator and `await` directories, and `for-await-of`: `tools/conformance/run_test262.py --binary before=... --binary now=...`, see the record in the pull request.

## Overlap

PR #1620 (Goldcrest) changes the same function's `await` conversion to PromiseResolve, which reads `constructor`. This change does not touch that conversion; it changes only the realm the driver runs in. Whichever lands second merges `main`.
