# Phase 1692 — IndexedDB, step 4, first half: indexes, and the two `getAll`s

**Phase 1692, findings [1692](../findings/1692-the-in-line-key-path-ignored-its-dots.md)
and [1692](../findings/1692-null-is-a-query-the-standard-allows.md).**
Task: "IndexedDB does not exist"
([task](../tasks/1368-indexeddb-does-not-exist.md)), step 4 of the five that
file lists — the index half of it, after [Phase 1588](1588-indexeddb-step-1.md)
and [Phase 1618](1618-indexeddb-step-2.md), and beside [step 3's
lifetime](1692-indexeddb-step-3-lifetime.md), which is in this same pull request
because a reverted merge took it out of `main` and an index query asks it
whether the transaction may still be used.

## What was wrong

There were no indexes at all. `store.createIndex` was not a function, so a page
that wanted its records by anything other than their primary key had to walk
them all with `count` and `get`, and there was no `getAll` to walk them with
either: `store.getAll` was not a function. `indexNames` did not exist, and
`index.objectStore` had nothing to be.

Two faults were found under the work and are the two findings: a store's own
in-line key path read `value.get_property("a.b")`, so `{keyPath: 'a.b'}` asked
for a property named `a.b` and got `undefined` — every record keyless, silently;
and a query of `null`, which the standard's `IDBKeyRange?` allows and which
means "no query", was a `DataError`.

## What changed

In `src/js/IndexedDb.cpp`.

- **An index is a key path, not a copy.** `IndexData` is a name, a key path,
  `unique` and `multiEntry`, kept on the store. There is no second table of
  entries: an index query walks the store's records — which are already in
  primary-key order — asks each for the keys its key path names, and sorts by
  the index key. So an index cannot disagree with what it indexes, a `put`
  needs no index maintenance, and the rollback of an abort puts the indexes
  back by putting the records back.
- **`value_at_path` reads a key path with dots** — the second finding's fault,
  fixed where both the store's in-line key and every index read their keys.
- **`index_keys_of`** is the standard's "extract a key from a value using a key
  path": nothing when the path names a non-key, one key when it names a key, and
  for a `multiEntry` index over an array one entry per element that is a key,
  each at most once.
- **`IDBIndex`** with `name`, `objectStore` (the very object the index was made
  from), `keyPath`, `unique`, `multiEntry`, and `get`, `getKey`, `count`,
  `getAll`, `getAllKeys` over a key, a range or nothing.
- **`IDBObjectStore.index()`, `indexNames`, `createIndex()`, `deleteIndex()`** —
  the last two only in the version change transaction (`InvalidStateError`
  otherwise), a second index of the same name a `ConstraintError`, a missing one
  a `NotFoundError`, and a `unique` index refused over records that already
  clash. An index made in the upgrade is usable at once and the store object
  that made it is the one `index.objectStore` answers.
- **`getAll` and `getAllKeys` on the store**, in key order, with a range, a key
  or nothing, and at most `count` of them.
- **A unique index is a constraint on the write**: `put`/`add` refuse a record
  whose key path gives a key another record already has, with `ConstraintError`
  — which, like every refused request, aborts the transaction unless the page
  cancels the event.
- **A `null` query is no query** — the second finding.

## How it was verified

`make -j2 suite SUITE=indexeddb_step_4_indexes` — **PASSED**, the whole log
asserted in order:

```
indexNames:byName,byCity,byEmail,byTag | keyPath:addr.city | flags:true,false,true
| same-store:true | london:2 | in-london:Ada,Alan | index-order:1,2,3
| tagged-y:1,2 | by-email:Alan | missing:undefined | all:3,Ada | two-keys:1,2
| duplicate:ConstraintError | after-duplicate:3 | createIndex:InvalidStateError
| deleteIndex:InvalidStateError | index:NotFoundError | clashing:ConstraintError
| made:byGroup | deleted: | uncommitted:3 | ranged:3 | done
```

that is: five indexes made in an upgrade, read back with their key paths and
flags, `index.objectStore === store`; a query by a key, by a range, through a
**dotted** key path (`addr.city`), through a `multiEntry` index (two records
tagged `y`, one of them twice), with `getKey` finding nothing where nothing
matches, and the answers in **index** order rather than record order; the two
`getAll`s with a count; a unique index refusing a duplicate while the page that
cancels the event keeps its store at three records; `createIndex`/`deleteIndex`
refused outside a version change; a unique index refused over clashing records
and made over distinct ones, then deleted, then made again; and an index
answering a record its own transaction has written and not yet committed.

The four suites of the earlier steps still pass
(`indexeddb_step_1_store_and_requests`, `indexeddb_step_2_key_order_and_ranges`,
`indexeddb_step_3_abort_and_what_it_puts_back`, `indexeddb_step_3_lifetime`).

## What is still open

- **Cursors**, the other half of step 4 — in since
  [Phase 1772](1772-indexeddb-step-4-cursors.md): `openCursor` and
  `openKeyCursor` on a store and an index, `continue`, `continuePrimaryKey`,
  `advance`, `update`, `delete`, and the four directions (`next`,
  `nextunique`, `prev`, `prevunique`).
- A `unique` index refused over clashing records throws where it was asked.
  A browser aborts the version change transaction with the same error instead,
  which needs the upgrade's abort to fail its open request — the piece of the
  version-change machinery that is not here yet.
- `indexNames` is an Array of names, not a `DOMStringList`: `join`, `length`
  and indexing answer, and `contains` does not (the same shape
  `objectStoreNames` has had since step 1).
- A sequence key path (`['a', 'b']`) is still a `NotSupportedError`, for a store
  and for an index alike.
- Step 5, the disk, still open.
