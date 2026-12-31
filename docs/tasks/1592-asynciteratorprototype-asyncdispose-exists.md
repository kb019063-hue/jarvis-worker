# %AsyncIteratorPrototype%[@@asyncDispose] exists and disposes async

**The async twin of `Iterator.prototype[Symbol.dispose]` (Phase 1101's
family) was never installed:** `%AsyncIteratorPrototype%` carries
`[@@asyncIterator]` alone, so `iter[Symbol.asyncDispose]` is
`undefined` and every dispose of an async iterator is a TypeError from
the lookup. §27.1.4.2 (explicit resource management):
`GetMethod(this, "return")` with abrupt completions *rejecting* the
returned promise (`IfAbruptRejectPromise`), no `return` answering a
fulfilled `undefined`, otherwise `Call(return, this)` awaited through
`PromiseResolve` with its value discarded — errors from the getter,
the call, or a rejected result all reject with the original reason,
and the `return()` call itself happens synchronously inside the
method, with no arguments.

Measured on the pinned test262 (2e58f87d8350), directory
`built-ins/AsyncIteratorPrototype/Symbol.asyncDispose` (outside the
graded directories): 9 failures, all of this one absence
(`is-function`, `length`, `name`, `prop-desc`, `invokes-return`,
`return-val`, `throw-return`, `throw-rejected-return`,
`throw-return-getter`). Chromium 158 probed: present, length 0, name
`[Symbol.asyncDispose]`, descriptor writable/non-enumerable/
configurable, a no-`return` receiver answering a fulfilled promise —
and Litebird's sync twin (`%IteratorPrototype%[@@dispose]`,
`src/js/BuiltinsIterator.cpp`) already answers the synchronous half of
the same shape.

## Files

`src/js/BuiltinsIterator.cpp` (install on
`realm.async_iterator_proto` beside the sync `@@dispose`),
`tests/suites/1592-async-iterator-dispose.cpp`

## Described in

Phase 1592 / finding 1592; ECMA-262 §27.1.4.2
`%AsyncIteratorPrototype% ∊ @@asyncDispose`, §7.4.11 `IteratorClose`
for the synchronous twin's contrast; test262
`built-ins/AsyncIteratorPrototype/Symbol.asyncDispose/*.js` at the
pinned commit. Phase 1101 for the iterator-helper family this joins.
