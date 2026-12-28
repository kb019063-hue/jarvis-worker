# 1317. The immutable buffer could be made by transfer and could not be sliced

`ArrayBuffer.prototype.sliceToImmutable`, added by
[phase 1317](../phases/1317-arraybuffer-slice-to-immutable.md).

## What was wrong

Phase 482 read the immutable-`ArrayBuffer` proposal for its transfer half and
built it: `transferToImmutable()`, the `immutable` accessor, bytes that no door
can write. The proposal has two ways to make an immutable buffer, and the other
one — `sliceToImmutable(start, end)`, which copies a window and leaves the
receiver alone — was never written. `ArrayBuffer.prototype.sliceToImmutable`
was `undefined`, ten tests failed as `sliceToImmutable is not a function`, and
Phase 981's inventory of the binary-data directories counted them as `10
sliceToImmutable` among the failures it laid at other features' doors. Seven of
the ten now pass; three wait on `BigInt` and `SharedArrayBuffer`.

## The three things worth keeping

**A copy method is not `slice` with a flag.** `ArrayBuffer.prototype.slice` is
written in terms of a species constructor — it reads
`ArrayBuffer[Symbol.species]`, constructs from it, then type-checks the result
(`detached`, `immutable`, `this`, `too small`). `sliceToImmutable` has none of
that: `%ArrayBuffer%` is not the species, the answer is made by the operation
itself, and the only thing read from the receiver is its internal slots and its
length. Copying `slice` and adding `immutable = true` would have read
`Symbol.species` where the standard reads nothing, which is a page-visible
difference: the suite puts a counting getter on `ArrayBuffer[Symbol.species]`,
calls `slice(1)` (count 1), then `sliceToImmutable(1)` (still 1).

**The length is taken before the arguments, and the bytes after.** This is the
one order the standard fixes and intuition gets backwards. `len` is read
first; both arguments are then coerced, and a `valueOf` may resize the receiver
— even detach it; the clamp is against that first `len`, so the answer is the
window the receiver *had*. Then, before copying, the length is read again and
`currentLen < final` is a `RangeError`, so a receiver that shrank under the
window is refused rather than silently shortened. And the detachment check
comes before that range check, which `this-shrinks.js` states in as many words
("Must verify non-detachment before final bounds check") and which is exactly
the sort of ordering that is unguessable from the prose alone.

**The flag was already enforced everywhere; the method only had to set it.** A
buffer made by `transferToImmutable` refuses an index write silently in sloppy
code and with a `TypeError` in strict, refuses `fill`, `copyWithin`, `reverse`,
`sort` and `set`, refuses every `DataView` setter, and reports its elements as
non-writable, non-configurable. Nothing of that had to be re-implemented for
`sliceToImmutable` — the suite proves the new buffer carries all of it, which
is the only way to know that a second way of making the same kind of object
did not make a second kind of object.

## What is still open

Three of the directory's ten need other features (`BigInt` twice,
`SharedArrayBuffer` once), and two tests elsewhere — `built-ins/ArrayBuffer/
prototype/immutable/return-immutable.js` and `built-ins/TypedArray/prototype/
sort/sort-tonumber.js` — fail only because the runner's `$262.detachArrayBuffer`
throws on a buffer the test already detached, which is now
`docs/tasks/1317-a-detach-already-done-throws.md`. The engine's answer there is
right: `transferToImmutable()` detaching its receiver is the proposal's step,
and the suite's `$DETACHBUFFER` is expected to be quiet about a detach that has
already happened.
