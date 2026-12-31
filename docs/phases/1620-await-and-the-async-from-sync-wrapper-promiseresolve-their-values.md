# Await and the async-from-sync wrapper PromiseResolve their values

**Phase 1620** gives two adoption points the spec's
`PromiseResolve(%Promise%, x)` (§27.2.1.4) instead of the engine's
internal `to_promise` shortcut, and routes `for await` over a sync
iterable through the wrapper §14.13.5 prescribes. `to_promise`
returns a native promise's own state and never reads its
`constructor`; `PromiseResolve` reads it (returning the promise itself
only when the read answers `%Promise%`), and the read is observable —
pinned test262 counts it, in tick order. Three consequences, each
measured:

- **AsyncFromSyncIteratorContinuation** (§27.1.6.2 steps 6–7): an
  abrupt `PromiseResolve` on the result's value — a `constructor`
  getter that throws — now closes the sync iterator (when the step
  was not done and rejections close) and rejects the wrapper's
  promise with the getter's own error. Before, the poisoned promise
  was adopted silently, the sync iterator was never closed, and the
  consumer saw the poisoned value as a fulfilment. The wrapper's
  missing-`throw` path gets the same spec shape: the `IteratorClose`
  that precedes the protocol TypeError rejects with its own abrupt
  when the close throws, instead of always reporting the TypeError.
- **Await in async functions** (§27.6.1): `drive_coroutine` (and the
  blocking `eval_await`) now `PromiseResolve` the awaited value
  before subscribing, with an abrupt read injected at the await point
  — catchable by the function's own `try`, in the same job. Async
  generators already did this; async functions were the odd path out.
- **`for await` over a sync iterable** took `js_iterate` +
  `eval_await(value)` per item, one suspension and one
  `constructor` read fewer than the spec's
  `GetIterator(obj, ASYNC)` → `CreateAsyncFromSyncIterator` →
  await-twice-per-item. The loop now acquires its iterator exactly as
  §7.4.1 says (async method, else the wrapped sync one, a present
  non-callable `@@asyncIterator` a TypeError) and runs the existing
  async loop — whose close semantics were already the wrapper's.

Chromium 158 cannot be driven asynchronously by the probe driver, so
the pinned expectations are the oracle; the sync-observable half was
probed there and matches: inside `ag.next()` over a poisoned yielded
promise, Chromium fires the `constructor` getter and the sync
iterator's `return` synchronously, and Litebird now does the same
(before: neither). The suite is
[`tests/suites/1620-await-and-the-async-from-sync-wrapper-promiseresolve-their-values.cpp`](../../tests/suites/1620-await-and-the-async-from-sync-wrapper-promiseresolve-their-values.cpp).

## What changed

All in `src/js/JsEval.cpp`:

- `js_call_awaited`: after reading `done`/`value`, capture
  `Promise::resolve_from(%Promise%, value)`; on abrupt, close via the
  existing `js_close_sync_inner` when `!done && closeOnRejection` and
  answer `make_rejected(thrown)`; otherwise subscribe to the resolved
  wrapper exactly as before.
- The wrapper `throw` method's missing-method arm: capture the close
  (`return` get + callable check + call); abrupt rejects with the
  close error, completion rejects with the missing-`throw` TypeError.
- `drive_coroutine`: capture `resolve_from` on the parked awaited
  value; abrupt re-enters the driver as a throw at the park point.
- `eval_await` (blocking path): `resolve_from` before `to_promise`,
  abrupt throws out of the await.
- `exec_for_each`: the `is_await` branch no longer requires an
  `@@asyncIterator` method; absent (nullish) it wraps the sync
  iterator with `js_make_async_from_sync`, present-but-not-callable
  throws a TypeError, non-iterable throws as `js_iterate` did.

## Verification

- Pinned test262 (2e58f87d8350):
  `built-ins/AsyncFromSyncIteratorPrototype` poisoned-wrapper cases
  4 → 0; `language/statements/for-await-of` 1231/1234 → 1234/1234
  (the continuation-abrupt ordering and both constructor-lookup tick
  logs). Combined run over AsyncFromSyncIteratorPrototype,
  AsyncIteratorPrototype, for-await-of and Iterator: 1968/1969, the
  one failure being zipKeyed's close-order case, a separate row
  untouched here.
- Graded set unchanged at 15,669/15,686 on this base (before and
  after; these directories sit outside it), and `for-of`'s three
  `head-using-*` failures are the pre-existing unimplemented `using`
  declarations, verified identical on the clean base.
- Chromium 158 sync probe: identical logs before/after on the
  poisoned-continuation and good-promise-lookup cases.
- `make -j2 test`: suite 1620 passes alone, as do the neighbouring
  promise suites (441, 522, 1535, 1592). The full run aborts in this
  sandbox on a rotating worker-startup assertion (`module_worker_*`,
  then `structured_clone_*`, then `text_codecs_*` across three runs);
  each passes alone on both the patched and the clean tree — left
  for CI to judge.
