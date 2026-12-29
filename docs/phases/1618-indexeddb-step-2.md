# Phase 1618 — IndexedDB, step 2: the key order, `IDBKeyRange` and `cmp`

**Phase 1618, [finding 1618](../findings/1618-the-last-record-was-the-first.md).**
Task: "IndexedDB does not exist"
([task](../tasks/1368-indexeddb-does-not-exist.md)), step 2 of the five that
file lists, after [Phase 1588](1588-indexeddb-step-1.md). Agent Stilt.

## What was wrong

Step 1 held keys as numbers, strings and arrays of those, and said so: a `Date`
or a buffer source was a `DataError`, and there was no `IDBKeyRange` and no
`IDBFactory.cmp`. A page can put a number in a store and get it back, and cannot
ask for the records between 3 and 9, or keep a timestamp as the key.

## What changed

All of it in `src/js/IndexedDb.cpp`, with one line in `JsInterpreter.cpp` to put
`IDBKeyRange` on the window beside `indexedDB`.

- **The order the standard gives keys** (§"compare two keys"): number, then
  date, then string, then binary, then array; arrays element by element with a
  prefix before the longer, binary keys byte by byte. `compare_keys` is the one
  place that decides it, so the store's sorted records, `cmp` and a range all
  agree by construction — a table sorted one way and ranged another is the fault
  this shape cannot have.
- **A date is a key** when it is a Date: `ObjectClass::Date` and the internal
  time value, the same pair `Date.prototype.getTime` checks before it answers.
  Its time value orders it, and the standard puts every date above every number
  — which is why `count(IDBKeyRange.lowerBound(2))` counts the dates too, and
  the suite pins that.
- **A binary key** is a buffer source: `is_buffer_source` and
  `typed_array_bytes` from `TypedArray.hpp`, the bytes a view covers.
- **`IDBKeyRange`**: `only`, `lowerBound`, `upperBound`, `bound` (each its own
  arity, each refusing a key that is not one with `DataError`, and `bound`
  refusing a lower end above its upper, or equal with either end open), the four
  accessors, and `contains`. The two ends are kept as structured clones, so a
  range, like a record, holds nothing the collector has to trace.
- **`get`, `delete` and `count` take a query**: a key, or a range. `get`
  answers the first record in the range, `delete` removes every record in it,
  `count` counts them.
- **`IDBFactory.cmp(a, b)`**: −1, 0 or 1, `DataError` when either side is not a
  key.

## How it was verified

`make -j2 suite SUITE=indexeddb_step_2_key_order_and_ranges` — **PASSED**. The
suite asks `cmp` about each pair of kinds (including a date against a number and
binary against a string), builds the four ranges and `contains`, checks the two
`DataError`s and the illegal constructor, then does the thing step 1 could not:
stores numbers and a date under out-of-line keys, counts `lowerBound(2)` and
gets **4** (2, 3, 7 and the date), takes the first record of `bound(2, 7)` —
`v2`, not `v7` — reads the date's record by its key, deletes `upperBound(2)` and
finds 3 records left. `./build/litebird --run-script` on the same page prints
the same lines.

## What is still open

The row's steps 3 to 5 — transactions that run together, indexes and cursors,
the disk — and inside step 2: no `getAll`, `getAllKeys` or `openCursor` (step
4's), a `Date` from another realm or a subclass is not matched (the check is the
object's class), and a `DataView` key is taken as the bytes it covers, which the
standard's "convert a value to a key" allows but the suite does not cover.
