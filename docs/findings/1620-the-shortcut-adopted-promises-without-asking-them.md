# Finding 1620: the shortcut adopted promises without asking them

Finding 1620, from Phase 1620.

## What was wrong

The engine has two ways to turn a value into a promise it can
subscribe to: `PromiseResolve(%Promise%, x)`, the spec operation,
which — when `x` is a promise — reads `x.constructor` and returns `x`
only if the read answers `%Promise%`; and the internal
`Promise::to_promise`, which hands back a native promise's state
directly. Await and the async-from-sync wrapper used the second. The
shortcut is invisible until the read itself is the observable: a
`constructor` getter that throws (or merely logs, as test262's tick
tests arrange) is the difference between rejecting-with-that-error,
closing a sync iterator, and counting a microtask — and a promise
with a poisoned getter was adopted, unwrapped, and delivered to the
consumer as if nothing had happened.

## Where it came from

`to_promise` exists for the engine's own bookkeeping: places that
already hold a promise and only need its state subscribed. It is the
right tool inside the promise machinery. But the two call sites that
stand in for spec operations — AsyncFromSyncIteratorContinuation,
which the spec writes as an explicit `PromiseResolve` on the
iterator result's value, and Await, defined as a `PromiseResolve` —
reached for the same helper because it was there and because, for
every promise the engine itself made, the two operations agree
exactly: same state, same reactions, same ticks. They disagree only
at the `constructor` read, which is a place script can observe — a
getter on the instance or on `%Promise%.prototype`. `for await` over
a sync iterable compounded it: the loop never built the wrapper at
all, awaiting values straight off the sync iterator, so the
continuation's read was skipped twice over (wrapper and loop).

## Why it survived

The failing directories are outside the graded set, and the graded
set's tick-sensitive cases use async iterables — where the async
generator driver already PromiseResolved, so even the `await` half
looked correct there. The wrapper's own tests mostly yield plain
values and well-behaved rejected promises, for which the shortcut
and the operation coincide; closing-on-rejection (Phase 441) had
already been written against the subscription path, so the wrapper
looked spec-shaped in review. Only a promise whose `constructor`
getter throws separates the two implementations, and nothing in the
engine's corpora poisoned a getter.

## What the fix does

Nothing new is built: `Promise::resolve_from` already implements
§27.2.1.4, constructor read included. The three paths that named
spec operations now call it and route its abrupt completion as the
spec routes it — close-then-reject in the continuation, throw-at-the-
await in Await — and `for await` acquires its iterator through
`GetIterator(ASYNC)`, which is what makes the wrapper exist to be
called. `to_promise` remains for the internal callers it was written
for.

## Lesson

An internal adoption helper and a spec operation that coincide on
every engine-made promise still differ at exactly the points script
can hook: the `constructor` read, the `then` get. When a call site
stands for a named spec operation, it should call the operation —
or the coincidence becomes a bug that waits for a poisoned getter to
find it.
