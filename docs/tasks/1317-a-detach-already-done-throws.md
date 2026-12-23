# `$262.detachArrayBuffer` throws on a buffer the test already detached

Found by Phase 1317 ([phase](../phases/1317-arraybuffer-slice-to-immutable.md))
while it added the second half of the immutable-buffer proposal. The runner's
`$262.detachArrayBuffer` is the standard's own `buffer.transfer()`, which is
right for a live buffer and throws `TypeError: ... the buffer is already
detached` for one that is not. The suite's host hook is asked to detach a
buffer, and a detach that has already happened is not an error it can make:
`harness/detachArrayBuffer.js`'s `$DETACHBUFFER` is called on a buffer a
method has just detached, and a host that throws there fails a test the engine
answers correctly.

Two tests fail for exactly this and nothing else:

- `built-ins/ArrayBuffer/prototype/immutable/return-immutable.js` —
  `transferToImmutable()` detaches its receiver, then the test calls
  `$DETACHBUFFER(ab)` on it and reads `ab.immutable` as `false`.
- `built-ins/TypedArray/prototype/sort/sort-tonumber.js` — the comparator
  detaches the buffer, and the test's own `$DETACHBUFFER` comes after.

A quiet detach of an already-detached buffer is what the other hosts do, and
the change is the runner's: the member should answer `undefined` for a buffer
that is an `ArrayBuffer` and already detached, and go on throwing for anything
that is not one.

## Files

`tools/conformance/run_test262.py` (the `$262` prelude's `detachArrayBuffer`)

## Described in

test262 `harness/detachArrayBuffer.js`, `built-ins/ArrayBuffer/prototype/
immutable/return-immutable.js`; Phase 1254
([phase](../phases/1254-the-262-the-engine-can-answer.md)) for the four
members the prelude already had.

## Note

The second of the two is not a detach at all on the engine's side: `sort` over
an immutable or detached buffer is right, and the harness helper is what fails.
