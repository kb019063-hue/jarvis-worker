# Phase 1772 — IndexedDB, step 4, second half: cursors

**Phase 1772, finding [1772](../findings/1772-a-read-only-transaction-was-not-read-only.md).**
Task: "IndexedDB does not exist"
([task](../tasks/1368-indexeddb-does-not-exist.md)), step 4 of the five that
file lists — the cursor half of it, after [Phase 1588](1588-indexeddb-step-1.md),
[Phase 1618](1618-indexeddb-step-2.md) and the [index
half](1692-indexeddb-step-4-indexes.md) of step 4 in Phase 1692.

## What was wrong

There were no cursors. `store.openCursor` and `store.openKeyCursor` were not
functions, and neither was `index.openCursor`: a page that wanted to walk a
store, or to walk it through an index, had to ask for every key with
`getAllKeys` and then `get` each record — one request per record, and a
snapshot rather than a position it could move. `IDBCursor` and
`IDBCursorWithValue` were not interfaces the engine knew, so `cursor.key`,
`cursor.primaryKey`, `cursor.value`, `cursor.source`, `cursor.direction` and
`cursor.request` had nothing to be, and `continue`, `advance`,
`continuePrimaryKey`, `update` and `delete` had nothing to do.

The fault found under the work is the finding: a `readonly` transaction was not
read-only. The engine has recorded the mode since step 1 — it orders
overlapping transactions by it — but no write ever asked it, so `put`, `add`,
`delete` and `clear` wrote in a `readonly` transaction, and a cursor would have
done the same.

## What changed

In `src/js/IndexedDb.cpp` and `include/litebird/js/IndexedDb.hpp`.

- **A cursor is a position and a query, not a copy of the store.** `CursorState`
  keeps the transaction, the store, the index (or nothing), the query, the
  direction, and the position it has reached; `cursor_hits` re-walks the store's
  records — which are already in primary-key order — and `stable_sort`s them on
  the cursor's key, so an index's cursor is ordered by the index key and, within
  one key, by primary key. `prev` is the same list reversed, and
  `nextunique`/`prevunique` keep the first record of each key. Nothing is
  cached, so a cursor sees what its transaction has already written.
- **The request is answered again on every step.** `openCursor` makes one
  request of the transaction; the first answer is the first record, and each
  `continue` re-asks the same request, which is what a cursor is in the
  standard. `step_cursor` re-reads the store under the registry lock, walks from
  the position the cursor has reached — `hit_after_position`, which is the
  standard's "iterate a cursor" for the four directions — and answers `null`
  when there is nothing left, which also sets `exhausted`.
- **`IDBCursor` and `IDBCursorWithValue`** with `direction`, `key`,
  `primaryKey`, `request` and `source` (`IDBCursorWithValue` is an `IDBCursor`:
  the two prototypes are chained), and the six methods:
  - `continue()` steps one record; `continue(key)` moves to the first record
    with that key and refuses, with `DataError`, a key that is not past the
    cursor in its direction;
  - `advance(n)` steps `n`, and is a `TypeError` for `0`;
  - `continuePrimaryKey(key, primaryKey)` names both halves of the position —
    the way a cursor over an index whose key repeats walks the records behind
    the key — and is a `DataError` unless the pair is past the cursor;
  - `update(value)` re-clones the value, refuses with `DataError` where the
    in-line key path of the value is not the cursor's key, and writes it over
    the record on a task of the transaction;
  - `delete()` removes that record the same way.
- **`openCursor` and `openKeyCursor` on the store and on the index**, each
  taking a query — nothing, a range, or a key, which is the range of that one
  key — and a direction. A direction the standard does not name is a
  `TypeError` where it is asked. `openKeyCursor` answers an `IDBCursor` with no
  value: `typeof cursor.value === 'undefined'`, and `update`/`delete` on it are
  an `InvalidStateError`, as they are on any cursor whose position is a key
  alone.
- **A `readonly` transaction is read-only** — the finding: `put`, `add`,
  `delete` and `clear` on a store, and `update`/`delete` on a cursor, are a
  `ReadOnlyError` in one. Every other mode still writes: `readwrite`, and the
  version change transaction, which makes and drops stores.

What a cursor refuses, and says so in the suite: a direction it does not name,
a `continue` that would not move, `advance(0)`, `continue`/`advance`/`update` on
a cursor that has answered `null` (`InvalidStateError`), any of them on a
transaction that has completed (`TransactionInactiveError`), and a write in a
`readonly` transaction (`ReadOnlyError`).

## How it was verified

`make -j2 suite SUITE=indexeddb_step_4_cursors` — **PASSED**, the whole log
asserted in order:

```
same-request:true | store-next:1:A:next,2:B:next,3:C:next,4:D:next
| each:true,true,true,true | ended-null:true | store-prev:4,3,2,1
| bounded:2,3 | one:2 | jumps:1,3,4
| index-next:A/1/byName,B/2/byName,C/3/byName,D/4/byName | index-prev:C/3,B/2
| unique:x/2,y/1 | back:y/1,x/4 | pair-back:DataError | pairs:x/2,x/4
| group-x:x/2 | group-x:x/3 | group-x:x/4
| key-prev:4/4/undefined,3/3/undefined,2/2/undefined,1/1/undefined
| key-update:InvalidStateError | key-delete:InvalidStateError
| bad-update:DataError | updated:2 | deleted:undefined | after-delete:undefined
| kept:A | readonly-put:ReadOnlyError | readonly-delete:ReadOnlyError
| readonly-clear:ReadOnlyError | readonly-on:3 | readonly-update:ReadOnlyError
| readonly-cursor-delete:ReadOnlyError | direction:TypeError
| backwards:DataError | zero:TypeError | forwards:DataError | only:1
| only-ended:true | after-end:InvalidStateError | ended-update:InvalidStateError
| nothing:InvalidStateError | count:3 | later:TransactionInactiveError | done
```

that is: three records added out of order and walked **by primary key**, each
answer the cursor itself (`key === primaryKey`, `request === req`), `null` at
the end; `prev` the other way; a range, and a key as the range of that one key;
`continue(3)` landing on 3 and `advance(1)` on 4; an index's cursor answering in
**index** order — `A/1, B/2, C/3, D/4` — and the same index over a range with
`prev` answering `C/3, B/2`; `nextunique` and `prevunique` over a key three
records share, one record each; `continuePrimaryKey('x', 3)` moving from `x/2`
to `x/4`, and the same pair given backwards a `DataError`; a key cursor whose
`value` is `undefined` and whose `update`/`delete` are `InvalidStateError`;
`update` answering its own request with the key, a value whose in-line key is
not the cursor's a `DataError`, and `delete` leaving the record gone and the
rest of the store intact; the three writes in a `readonly` transaction and the
two cursor writes in one, all `ReadOnlyError`; a direction it does not name, a
`continue` that would not move, `advance(0)`, and the four moves of a cursor
that has ended or whose transaction has completed.

The five suites of the earlier steps still pass
(`indexeddb_step_1_store_and_requests`, `indexeddb_step_2_key_order_and_ranges`,
`indexeddb_step_3_abort_and_what_it_puts_back`, `indexeddb_step_3_lifetime`,
`indexeddb_step_4_indexes`), which the `readonly` refusal is the one to watch:
each of them writes only in a `readwrite` transaction, and still passes.

## What is still open

- **Step 5, the disk** — in since [Phase 1785](1785-indexeddb-step-5-the-disk.md):
  a database is a file for each origin, read back when its origin's first
  database is opened, with a per-origin quota that answers
  `QuotaExceededError`.
- A cursor has no "iterating" flag: the standard's `InvalidStateError` for
  `continue()` while the previous step's request is still unanswered is not
  raised, and a second `continue` before the first runs simply queues.
- `cursor.update()` writes over the record on a task, so a refused one is an
  `error` event on the request — except the in-line key path mismatch, which is
  the one check the standard does before the request is made and which throws
  where it is called. A record that went out from under the cursor is an
  `InvalidStateError` on the request, which is where the engine can see it.
- `IDBCursor` is not on the realm's globals as a constructor with a `length`;
  like `IDBIndex` before it, `new IDBCursor()` is the interface's illegal
  constructor, and `instanceof` answers only through the prototype.
- `addEventListener('success', …)` on a cursor's request still does not fire
  (the `on*` handler is what fires), the same as every request since step 1.
