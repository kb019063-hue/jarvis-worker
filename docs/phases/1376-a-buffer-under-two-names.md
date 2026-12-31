# Phase 1376: a buffer under two names

`SharedArrayBuffer`, finding 1376
([finding](../findings/1376-a-buffer-under-two-names.md)).

## What was wrong

`SharedArrayBuffer` was not a name a script knew. Not a wrong answer about it —
no object, no prototype, no constructor — so the whole of
`built-ins/SharedArrayBuffer` failed at its first line, 104 tests of it, and
the tests that only wanted *a* buffer to be shared failed with it: 39 in
`built-ins/DataView`, 56 in `built-ins/TypedArrayConstructors`, 12 in
`built-ins/ArrayBuffer`, 7 in `built-ins/TypedArray`, and
`Object/seal/seal-sharedarraybuffer.js`. 219 tests out of the 23,866 of
`built-ins`, every one of them for a type that was missing rather than for a
step that was wrong.

The engine was closer to it than the count suggests. `ArrayBufferData` is the
bytes, the length, the maximum length and the flags; a view holds a
`shared_ptr` to it and has no opinion about which constructor made it;
`buffer_of` answers for any object carrying one. The one thing that was
ArrayBuffer-specific was the prototype `allocate_buffer_object` gave it.

## What changed

One file, `src/js/TypedArray.cpp`:

- **`shared` on `ArrayBufferData`.** The same bytes, the same length and
  maximum length, the same views; one flag more. `allocate_buffer_object`
  chooses `%SharedArrayBuffer.prototype%` or `%ArrayBuffer.prototype%` by it.
- **Two brands instead of one.** `array_buffer_of` is `buffer_of` restricted
  to a non-shared buffer, `shared_buffer_of` to a shared one. Every accessor
  and method of `ArrayBuffer.prototype` — `byteLength`, `maxByteLength`,
  `resizable`, `detached`, `immutable`, `slice`, `resize`, `transfer`,
  `transferToFixedLength`, `transferToImmutable`, `sliceToImmutable` — moved
  to `array_buffer_of`, which is §25.1's "if IsSharedArrayBuffer(O) is true,
  throw a TypeError" and closes the hole from the other side: before this
  change there was no second kind of buffer for those methods to be wrong
  about.
- **`install_shared_array_buffer`**, modelled on `install_array_buffer` one
  screen above it: the constructor with its `{ maxByteLength }` option, the
  `byteLength`/`maxByteLength`/`growable` accessors, `grow`, `slice`,
  `[Symbol.species]`, `[Symbol.toStringTag]`.

Three details are the standard's and not a choice:

- **`grow` grows.** It refuses a buffer that is not growable before it reads
  its argument (a `TypeError`, not the `RangeError` a bad length would be), it
  refuses a length past `maxByteLength`, and it refuses one below the current
  length — a shared buffer is grown, not shrunk, and the bytes already there
  stay where they are so that a second agent's view of them stays valid.
- **`slice` consults the species and refuses three answers.** An ordinary
  `ArrayBuffer`, the receiver itself, or a shorter buffer is a `TypeError`;
  another shared buffer of the same length is not, because only the receiver
  is refused.
- **`ToIndex` truncates.** `new SharedArrayBuffer(1.5)` is a one-byte buffer
  and only a negative length or one past 2^53 is a `RangeError`, exactly as
  `new ArrayBuffer(1.5)` answers.

The typed arrays and the `DataView` needed no change at all: they were written
against `buffer_of`, and a shared buffer is a buffer.

The one line of the prototype that a phase elsewhere can move is the key
`[@@toStringTag]` sits under. `Symbol.iterator`'s key has carried a byte after
the `@@` since Phase 1726 (`@@\x01iterator`), so that no script's string finds a
symbol's slot, and Phase 1776 gives the other well-known symbols keys of their
own the same way. A spelling fixed here would be the wrong one on one side of
that phase, and #1376 and #1776 did meet in one lot and the suite failed there
(`built-ins` apart, this is the only coupling between the two): the tag is
written under whichever key `%ArrayBuffer.prototype%` — installed a step
earlier, in the same file — has its own tag under, so that the two buffers
answer `Object.prototype.toString` alike before and after that phase.

## What it was measured with

```
python3 tools/conformance/run_test262.py --json /tmp/after_bin.json \
    built-ins/ArrayBuffer built-ins/DataView built-ins/TypedArray \
    built-ins/TypedArrayConstructors built-ins/SharedArrayBuffer
        # 3,076 run, 2,852 pass before, 3,070 after: 218 gained, 0 lost
        # (SharedArrayBuffer 104, TypedArrayConstructors 56, DataView 39,
        #  ArrayBuffer 12, TypedArray 7)
python3 tools/conformance/run_test262.py --json /tmp/after_bi.json built-ins
        # 23,866 run, 18,286 pass before, 18,505 after: 219 gained, 0 lost
        # (the two hundred and nineteenth is Object/seal/seal-sharedarraybuffer.js)
make -j2 build/test_suite && python3 tools/ci/one_suite.py build/test_suite \
    tests/suites/1376-shared-array-buffer.cpp
        # shared_array_buffer_and_its_views passed, and it is the only suite
        # this phase adds; the binary's 1,092 suites are run whole by CI, whose
        # run of the head is what says they all pass on the `main` it is merged
        # with (a timing suite of my own machine's is not that measurement)
```

Each side of the per-test diff was the same runner over the same test262
commit (`2e58f87d8350`), both measured on this branch with `main` `7ecdc91`
merged into it — the queue had moved the baseline twice while this stood: the
before side is the same tree with `src/js/TypedArray.cpp` taken from `main` and
the one file recompiled.

## What is still open

- **`Atomics` is absent**, and it is the other half of the type: 389 tests, of
  which 277 never ask for a second agent. It is a row of its own,
  `docs/tasks/1376-atomics-does-not-exist.md`.
- **`structuredClone` of a shared buffer gives back an ordinary one** — the
  clone's node has no place for the flag. Also a row of its own,
  `docs/tasks/1376-a-cloned-shared-buffer-comes-back-ordinary.md`.
- **Nothing is actually shared.** This engine's agents are one thread and its
  `Worker` is an event loop under the same interpreter, so a shared buffer's
  bytes are ordinary memory here; what the type buys today is the API and the
  brand, which is what the standard says a script can observe. A `grow` that
  another agent could see mid-operation is the part that waits for real
  Workers.
