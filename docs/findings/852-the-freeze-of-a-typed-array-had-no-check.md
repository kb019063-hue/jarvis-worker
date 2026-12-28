# Finding 852 — `Object.freeze` never refused a typed array with elements

Finding 852, from Phase 852.

## What was wrong

`Object.freeze` set the frozen, sealed and non-extensible flags on any object,
typed arrays included, and answered it. An array with elements cannot be
frozen: `SetIntegrityLevel` makes each index non-writable, and an index of a
typed array refuses that. Node v22.22.3 throws `TypeError: Cannot freeze array
buffer views with elements`, and this engine did not.

A typed array with no elements (zero length, detached, or out of bounds) freezes
in both engines. `Object.seal` and `Object.preventExtensions` never refused a
typed array in either engine.

## Where it came from

The freeze was written in the rebuild of the JavaScript front end and standard
library, `d7222861` (2026-11-11). At that commit `Object.freeze` in
`src/js/BuiltinsObject.cpp` sets `cell->frozen`, `cell->sealed` and
`cell->extensible` with no check on the object's kind, and nothing else in the
file tests for typed-array elements. Phase 56 (`e0349442`, 2026-11-17) added the
cross-origin refusal to the same function, but it is not the origin of the
missing typed-array check. Both were checked with `git show d7222861:…` and
`git blame`.

## Why it survived

- **The one test that covers it also covers something else.** test262's
  `freeze/typedarray-backed-by-resizable-buffer.js` fails on a missing
  constructor (`BigInt64Array`) before its freeze assertions are reached, and
  its zero-length loops disagree with Node (Phase 852, section 4), so the failure
  never pointed at the freeze.
- **The defineProperty directories pass at 99.6 per cent.** The gap sat in the
  long tail of the test262 failures that Phase 841 read.

## What the fix does

`typed_array_has_elements` (`src/js/TypedArray.cpp`) answers true only for a
typed array that is in bounds, has elements, and is not over an immutable buffer
(an immutable buffer's elements already refuse writes and redefinition, so the
freeze changes nothing there, and Phase 482 freezes such a view on purpose). `Object.freeze` checks it before
it sets any flag, and prevents extensions before it throws, as `SetIntegrityLevel`
does. A refused freeze therefore leaves the array non-extensible and not frozen,
which matches Node.

## Lesson

A freeze that succeeds on the wrong kind of object is a missing refusal, not a
missing feature, and it does not show up as a missing name in a message. Read
the test's assertions, not only its first error.
