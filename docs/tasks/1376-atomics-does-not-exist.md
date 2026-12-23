# `Atomics` is not a name a script knows

Found by Phase 1376 ([phase](../phases/1376-a-buffer-under-two-names.md)),
which made `SharedArrayBuffer` — the buffer these operations are for — and left
the operations themselves. `Atomics` is `undefined`, so all 389 tests of
`built-ins/Atomics` fail at the first line that names it, and the buffer this
phase adds has nothing to do with them yet: no `Atomics.load`, no `store`, no
`add`, no `compareExchange`, no `isLockFree`.

What is reachable without an agent — the suite's `$262.agent` member, which the
runner does not have — is most of the directory: 277 of the 389 tests never ask
for a second agent, and they are the plain ones. `Atomics.load`, `store`,
`add`, `sub`, `and`, `or`, `xor`, `exchange` and `compareExchange` answer on an
`Int32Array` (or `Uint8Array`-shaped view of 1, 2, 4 bytes) over a
`SharedArrayBuffer`, coerced with `ToIndex` and `ToInt32`; `isLockFree` answers
`true` for 1, 2, 4 and 8 and `false` for everything else; `exchange` returns the
old value, `compareExchange` compares with `===` on the int32 and returns the
old value either way. The three that need a waiter — `wait`, `waitAsync`,
`notify` — are required to *exist* with the right descriptors and to throw for a
receiver that is not a shared buffer, and their waiting behaviour is a
`$262.agent` job.

`Atomics` is an ordinary object with `Symbol.toStringTag`, not a constructor;
each of its methods has the name of its property, a length of 2 or 3 as the
standard gives it, and refuses a non-shared backing buffer with a `TypeError`.

## Files

`src/js/TypedArray.cpp` (one namespace object; the shared buffers it operates on
arrive with Phase 1376), `tests/suites/1376-*.cpp`

## Described in

ECMA-262 §25.4 (`Atomics`); test262 `built-ins/Atomics/*`; the runner's missing
`$262.agent` ([finding 1254](../findings/1254-the-detached-buffer-tests-were-counted-against-the-engine.md))
for the 112 that want a second agent.

## Note

The 112 that want `$262.agent` stay failing after this: they wait on a real
shared-memory agent, which is a Workers phase and not an `Atomics` one.
