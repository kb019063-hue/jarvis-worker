# IndexedDB does not exist

`typeof indexedDB` is `undefined`. `localStorage` and `sessionStorage` are there
(`src/js/Storage.cpp`, saved to disk by the web interface); a page that keeps
more than strings, or keeps it from a worker, has nowhere to put it. One
that names `indexedDB` without a guard gets a ReferenceError. (Read on 23 December 2026, at `2fcd5e95f`.)

**Still open:** all of it. In an order where each can land alone:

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
