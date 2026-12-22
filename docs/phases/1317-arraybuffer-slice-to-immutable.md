# Phase 1317: the slice that had no method

`ArrayBuffer.prototype.sliceToImmutable`, finding 1317
([finding](../findings/1317-the-slice-that-had-no-method.md)).

## What was wrong

Phase 482 gave the Stage 2.7 immutable-`ArrayBuffer` proposal its transfer half
— `transferToImmutable()` and the `immutable` accessor, immutable bytes, and a
typed array that refuses every write — and left the slice half unwritten.
`ArrayBuffer.prototype.sliceToImmutable` was `undefined`, so the ten tests of
`built-ins/ArrayBuffer/prototype/sliceToImmutable` all failed as
`sliceToImmutable is not a function`, and Phase 981's inventory of the
binary-data directories' remaining failures listed them as `10
sliceToImmutable`. No proposal feature was missing from the engine's
*knowledge* of immutable buffers; one prototype method was missing, and it is
the one a page reaches for when it wants a read-only view of a live buffer
without giving the buffer up.

## What changed

One method in `src/js/TypedArray.cpp`, registered beside `slice`, differing
from it in three ways that the standard makes explicit:

- **No species.** `slice` reads `ArrayBuffer[Symbol.species]`; this does not
  read anything of the receiver's but its internal slots and the two
  arguments. The suite proves it with a species getter that counts its calls:
  `slice(1)` makes the count 1, `sliceToImmutable(1)` leaves it at 1.
- **The bounds are the ones the length before the coercions gave.** `len` is
  read first, both arguments are then coerced (each may resize the receiver),
  and the clamp is against that first `len` — the proposal's `ResolveBounds`.
  `this-shrinks.js` is the test that tells the two orders apart: with the
  receiver shrunk to 8 and 9 bytes inside the two `valueOf`s, the answer is
  still the three bytes `4,5,6`.
- **The copy happens after**, so a receiver that shrank below the resolved
  `final` is a `RangeError` (step 14's `currentLen < final`) and one detached
  inside a coercion is a `TypeError` — checked *before* the range check, which
  the test states outright: "Must verify non-detachment before final bounds
  check".

The result is an `ArrayBuffer` with `[[ArrayBufferImmutable]]` set and every
byte copied: `immutable` is `true`, `resizable` and `maxByteLength` are
`false` and the length, and the source is neither detached nor immutable
afterwards. The write refusal was already there for every door — the index
setter, `fill`, `copyWithin`, `reverse`, `sort`, `set`, the `DataView` setters
— so the new method only had to make a buffer that carries the flag.

## What it was measured with

```
python3 tools/conformance/run_test262.py built-ins/ArrayBuffer
        # 221 run, 193 pass before, 200 after; of the 21 that still fail,
        # 12 are SharedArrayBuffer's, 8 reach for BigInt (six by name, two
        # that crash inside the test's own receiver list while building it),
        # and 1 is the runner's $262.detachArrayBuffer
python3 tools/conformance/run_test262.py --json /tmp/bin.json built-ins/ArrayBuffer \
    built-ins/DataView built-ins/TypedArray built-ins/TypedArrayConstructors \
    built-ins/Uint8Array          # 3,042 run, per-test diff: 7 gained, 0 lost
python3 tools/conformance/run_test262.py --json /tmp/after.json --jobs 2 built-ins
        # 23,866 run, 16,518 pass before, 16,525 after
make -j2 build/test_suite && ./build/test_suite
        # All 1160 engine test suites passed
```

The seven are `modify-source-after-return.js`, `not-a-constructor.js`,
`prop-desc.js`, `this-becomes-detached.js`, `this-grows.js`,
`this-has-no-arraybufferdata-internal.js` and `this-shrinks.js` — every test
of the directory that does not ask for `BigInt` or `SharedArrayBuffer`.

## What is still open

- **Three of the ten** wait on other features rather than on this method:
  `argument-coercion.js` and `this-is-not-object.js` reach for `BigInt` (both
  would pass now — the second one crashes in its own `badReceivers` array
  because `typeof BigInt === "undefined"` inserts an `undefined` element), and
  `this-is-sharedarraybuffer.js` for the buffer type.
- **The runner's `$262.detachArrayBuffer` throws on a buffer that is already
  detached**, where the suite's `$DETACHBUFFER` expects a quiet detach: two
  tests fail for it and nothing else, `built-ins/ArrayBuffer/prototype/
  immutable/return-immutable.js` (the buffer `transferToImmutable()` just
  detached) and `built-ins/TypedArray/prototype/sort/sort-tonumber.js`. It is
  a row of its own now, `docs/tasks/1317-a-detach-already-done-throws.md`.
