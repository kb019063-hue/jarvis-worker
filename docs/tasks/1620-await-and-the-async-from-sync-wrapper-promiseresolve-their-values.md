# Await and the async-from-sync wrapper PromiseResolve their values

**Two spec steps were read as plain adoption instead of
`PromiseResolve(%Promise%, x)` (§27.2.1.4), so a promise whose
`constructor` getter throws sailed through both.** In
`AsyncFromSyncIteratorContinuation` (§27.1.6.2) the wrapper settles
each sync result's `value` through the engine-internal
`Promise::to_promise`, which returns a native promise's own state
without ever reading its `constructor`; the spec's
`valueWrapper = PromiseResolve(%Promise%, value)` reads it, and on an
abrupt completion closes the sync iterator (when the step was not
done and rejections close) and rejects with the original reason. The
same shortcut sits in `Await` for async functions
(`drive_coroutine`): §27.6.1/§27.2.1.4 make every await a
`PromiseResolve`, whose `constructor` read is observable — pinned
test262 counts it, in tick order, twice per `for await` iteration over
a sync iterable (once in the wrapper's continuation, once in the
loop's Await) and once per iteration over an async one. And
`for await` over a sync iterable skipped the wrapper altogether: the
loop awaited each yielded value directly (`js_iterate` +
`eval_await`), where §14.13.5's `GetIterator(obj, ASYNC)` wraps the
sync iterator in `CreateAsyncFromSyncIterator` — one suspension
(and one observable constructor read) fewer per item.

Measured on the pinned test262 (2e58f87d8350): four
`built-ins/AsyncFromSyncIteratorPrototype` poisoned-wrapper cases
(the `constructor` getter's error neither rejects the wrapper's
promise nor closes the sync iterator; and a missing `throw` method
whose close itself throws reports a fresh TypeError instead of the
close's error — §27.1.6.2's throw-missing steps reject with the
`IteratorClose` abrupt when there is one), plus three
`language/statements/for-await-of` cases (the continuation-abrupt
ordering and the two constructor-lookup tick logs). Chromium 158
cannot be driven asynchronously by the probe driver, so the pinned
test262 expectations are the oracle; the sync-observable half (the
getter firing during `next()`/`throw()` on the wrapper, and the sync
iterator's `return` being called) is probed synchronously against
it.

## Files

`src/js/JsEval.cpp` (the async-from-sync wrapper's continuation and
throw-missing close, `drive_coroutine`'s Await, the blocking
`eval_await`, and `for await`'s iterator acquisition)

## Described in

Phase 1620 / finding 1620; ECMA-262 §7.4 `GetIterator` (async hint),
§27.1.6 `%AsyncFromSyncIteratorPrototype%` and
`AsyncFromSyncIteratorContinuation`, §27.2.1.4 `PromiseResolve`,
§27.6.1 `Await`, §14.13.5 `ForInOfBodyEvaluation` (await); test262
`built-ins/AsyncFromSyncIteratorPrototype/{next,throw}/*poisoned*`,
`language/statements/for-await-of/{async-from-sync-iterator-continuation-abrupt-completion-get-constructor,ticks-with-*}`
at the pinned commit. Phase 441 for the wrapper's close-on-rejection
contract this extends to the abrupt-`PromiseResolve` step; Phase 1592
for the async prototype's other missing method.
