# IndexedDB does not exist

`typeof indexedDB` is `undefined`. `localStorage` and `sessionStorage` are there
(`src/js/Storage.cpp`, saved to disk by the web interface); a page that keeps
more than strings, or keeps it from a worker, has nowhere to put it. One
that names `indexedDB` without a guard gets a ReferenceError. (Read on 23 December 2026, at `2fcd5e95f`.)

**Step 1 is in since Phase 1588** ([phase](../phases/1588-indexeddb-step-1.md),
[finding](../findings/1588-the-getter-swallowed-the-answer.md)): `indexedDB`
exists in a page; `open()` and `deleteDatabase()` answer on tasks, with
`upgradeneeded` before `success` when the version rises and `VersionError` when
it would fall; `createObjectStore` takes a key path and a key generator;
`transaction()` gives a store that answers `put`, `add`, `get`, `delete`,
`clear` and `count`; a request that fails carries a `DOMException` in `error`
and fires `error`; and a transaction fires `complete` after its last request.
The store is in memory, one table for the process, keyed by origin and name. A
value is kept as the engine's structured clone, so what comes back is a copy.

What step 1 does **not** do, each its own piece of work: a sequence key path
(`['a','b']`) is a `NotSupportedError`; keys are numbers, strings and arrays of
those, so a `Date`, binary key or `IDBKeyRange` is a `DataError`; the
`on*` handler is what fires — `addEventListener('success', …)` on a request
does not, since the object is not an event target the engine knows;
`upgradeneeded` arrives as an `Event` carrying `oldVersion`/`newVersion` as own
properties, so `instanceof IDBVersionChangeEvent` is false; a worker has no
`indexedDB`; and `versionchange`, `blocked` and `close()`'s pending-request
refusal are not modelled.

**Step 2 is in since Phase 1618** ([phase](../phases/1618-indexeddb-step-2.md),
[finding](../findings/1618-the-last-record-was-the-first.md)): keys in the
standard's order — number, date, string, binary (a buffer or a view over one),
array — with `IDBFactory.cmp` answering for any two of them; `IDBKeyRange` with
`only`, `lowerBound`, `upperBound`, `bound`, `contains`, `lower`, `upper`,
`lowerOpen` and `upperOpen`, and `DataError` for a key that is not one or ends
out of order; and `get`, `delete` and `count` take a range as their query,
`get` answering the first record in it. A `Date` and a buffer source are keys
now, so what step 1 refused as a `DataError` is stored.

What step 2 does **not** do: a `Date` is a key only when it is the engine's own
Date object (a subclass or a Date from another realm is not matched by class);
an array key is compared element by element but a nested array inside an
`IDBKeyRange` end is compared as a whole, which is what the standard says; and
`getAll`, `getAllKeys`, cursors and indexes are step 4, not here.

**Half of step 3 is in since Phase 1642** ([phase](../phases/1642-indexeddb-step-3.md),
[finding](../findings/1642-the-work-ran-on-after-the-transaction-was-gone.md)):
`abort()` puts back every store the transaction had written, fails the requests
still inside it with `AbortError` and fires `abort` with `error` set; a request
that fails takes its transaction with it unless the page calls
`preventDefault()` on the event; and a task that runs after the abort writes
nothing and answers nothing — which was the fault the phase was written against.
The other half is not: **transactions that run together** (two overlapping
`readwrite` scopes may not interleave) and the **active/inactive lifetime**
(`TransactionInactiveError` once the task that made the transaction has
returned). The lifetime needs the engine to tell a binding when a task ends,
which it does not do yet; step 3 is open until it does, and `put` from a
`setTimeout` still works where a browser refuses it.

**Still open:** the rest of the row, in its own order:

1. `IDBFactory.open` and `deleteDatabase`, versions and `upgradeneeded`, object
   stores with key paths and key generators, `put`, `add`, `get`, `delete`,
   `clear`, `count`, in memory: the tasks, the events and the errors as the
   standard orders them.
2. Keys: their order (number, date, string, binary, array), `IDBKeyRange`,
   `cmp`.
3. Transactions: which may run together, when one commits by itself, `abort`
   and what it puts back.
4. Indexes and cursors.
5. The disk, one file for each origin, and a limit on it (`QuotaExceededError`).

## Files

New ones for the store and the bindings; `src/js/DomWindowBindings.cpp` and
`src/js/Worker.cpp` to expose it; `src/js/Storage.cpp` is the model for the disk

## Described in

Indexed Database API 3.0; HTML's structured clone, which the engine has
(`js_write_structured_clone`)

## Note

web-platform-tests has `IndexedDB/`, mostly `.any.js`, which
`tools/conformance/run_wpt.py` runs: take the parts a step covers into a
directory of its own, as `tests/wpt-wasm` is.
