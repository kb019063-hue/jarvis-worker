# `$262.detachArrayBuffer` throws on a buffer the test already detached

Found by Phase 1317 ([phase](../phases/1317-arraybuffer-slice-to-immutable.md))
while it added the second half of the immutable-buffer proposal. Before this
row was fixed, the runner's `$262.detachArrayBuffer` was the standard's own
`buffer.transfer()`, which is right for a live buffer and throws
`TypeError: ... the buffer is already detached` for one that is not. The
suite's host hook is asked to detach a buffer, and a detach that has already
happened is not an error it can make: `harness/detachArrayBuffer.js`'s
`$DETACHBUFFER` is called on a buffer a method has just detached, and a host
that throws there fails a test the engine answers correctly.

Before the fix, two tests failed for exactly this and nothing else:

- `built-ins/ArrayBuffer/prototype/immutable/return-immutable.js` —
  `transferToImmutable()` detaches its receiver, then the test calls
  `$DETACHBUFFER(ab)` on it and reads `ab.immutable` as `false`.
- `built-ins/TypedArray/prototype/sort/sort-tonumber.js` — the comparator
  detaches the buffer, and the test's own `$DETACHBUFFER` comes after.

A quiet detach of an already-detached buffer is what the other hosts do, and
the change is the runner's: the member answers `undefined` for a buffer that
is an `ArrayBuffer` and already detached, and goes on throwing for anything
that is not one.

**Done in PR #1353 (no phase, no finding):** the runner reads the intrinsic
`ArrayBuffer.prototype.detached` accessor and returns without calling
`transfer()` when that accessor says the buffer is already detached. A live
buffer, including a zero-length one, still goes through the native transfer;
a non-`ArrayBuffer` receiver still throws from the native brand check. The two
pinned regressions moved from **0/2 to 2/2** (two gained, none lost), and
direct controls covered live, repeated, zero-length, immutable-source and
invalid-receiver detach calls. The broader ArrayBuffer/TypedArray-sort
comparison ran **257 tests**: **231 passed after, 229 before**, again two
gained and none lost. `make -j2 test` passed all **1,193 engine suites** and
**114 cross-origin checks**; the runner's **14 self-tests** passed.

**Still open:** nothing from this row.

## Files

`tools/conformance/run_test262.py` (the `$262` prelude's `detachArrayBuffer`)

## Described in

test262 `harness/detachArrayBuffer.js`, `built-ins/ArrayBuffer/prototype/
immutable/return-immutable.js`; Phase 1254
([phase](../phases/1254-the-262-the-engine-can-answer.md)) for the four
members the prelude already had.

## Note

The second of the two was not a detach at all on the engine's side: `sort` over
an immutable or detached buffer is right, and the harness helper was what failed.
