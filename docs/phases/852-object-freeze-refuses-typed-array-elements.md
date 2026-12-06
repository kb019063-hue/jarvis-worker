# Phase 852 — `Object.freeze` refuses a typed array with elements

Task: "`Object.freeze` of a typed array with elements throws a TypeError"
(its row is struck in this pull request, and its task file is
`docs/tasks/841-object-freeze-refuses-no-typed-array.md`). Found in Phase 841.
Finding 852; agent Tern.

## 1. What was wrong

`Object.freeze(new Uint8Array(4))` froze the array and answered it. Node
v22.22.3 throws `TypeError: Cannot freeze array buffer views with elements`.
The same holds for a `Float64Array`, for a subclass, for a fixed view of four
elements on a resizable buffer, and for a length-tracking view of four elements.
`Object.seal` and `Object.preventExtensions` answer the same in both engines, so
only freeze was wrong. Origin: finding 852.

## 2. Node's rule, measured

For a typed array the freeze throws if and only if its current length is
nonzero. Measured with `node` v22.22.3:

| Case | Node |
|---|---|
| `new Uint8Array(4)`, `Float64Array(1)`, a subclass of 2 | TypeError |
| fixed view of 4 on a resizable buffer, length-tracking view of 4 | TypeError |
| length-tracking view resized to 2 | TypeError |
| `new Uint8Array(0)` | no throw |
| length-tracking view resized to 0 | no throw |
| fixed view that is out of bounds after a shrink to 0 | no throw |
| detached view | no throw |
| `Object.freeze(new DataView(…))` | no throw |

After a refused freeze the array is non-extensible and not frozen
(`Object.isExtensible` false, `Object.isFrozen` false). `SetIntegrityLevel`
prevents extensions before it reaches the indices, and Node keeps that.

## 3. What changed

- `include/litebird/js/TypedArray.hpp`, `src/js/TypedArray.cpp`:
  `typed_array_has_elements(value)`. True for a typed array (not a DataView)
  that is in bounds and has a nonzero length. A detached or out-of-bounds view
  is false.
  An immutable buffer's view is excluded: its elements are already non-writable
  and non-configurable, so freezing it changes nothing, and Phase 482 freezes
  such a view on purpose.
- `src/js/BuiltinsObject.cpp`, `Object.freeze`: after the cross-origin refusal,
  if the object has elements, it is made non-extensible and the TypeError is
  thrown with Node's words. Nothing else changes.
- `tests/suites/852-object-freeze-refuses-typed-array-elements.cpp`: the table
  above, the non-extensible result of a refused freeze, and the seal,
  preventExtensions and DataView cases that must not change.

## 4. Test262

`built-ins/Object/freeze/typedarray-backed-by-resizable-buffer.js` (pinned
`2e58f87d8350`) still fails, and it fails later than it did. Its first loops now
pass. Its second and third loops assert that a zero-length typed array on a
resizable buffer throws a TypeError. Node 22.22.3 does not throw for those, and
the same file's comment above that loop says "Freezing zero-length TAs doesn't
throw". The file contradicts itself there, and Node is this repo's oracle, so the
zero-length behaviour is left as Node has it. Recorded here, not as a row: it
needs a decision about which reference is right.

## 5. Verification

- `make -j2 all`: exit 0. The engine answers every case of the table as Node does.
- `make suite SUITE=object_freeze_refuses_typed_array_elements`: PASSED.
- The first full `make -j2 test` failed in suite 482 (an immutable view is frozen
  on purpose there). The immutable exclusion above fixed it.
- test262 `built-ins/Object` and `built-ins/Reflect` (3564 tests): 3475 pass, 89
  fail, both before the change and after it. Per test, the run after the final
  change matches the run after the first change exactly (0 tests changed). The
  freeze test above still fails on its zero-length loop.
- `make -j2 test`: exit 0, all 832 engine suites pass.
- `python3 tools/ci/check_docs.py`: exit 0.
