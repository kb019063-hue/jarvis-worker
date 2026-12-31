# Phase 1588 — IndexedDB, step 1: the factory, versions, object stores and their requests

**Phase 1588, [finding 1588](../findings/1588-the-getter-swallowed-the-answer.md).**
Task: "IndexedDB does not exist"
([task](../tasks/1368-indexeddb-does-not-exist.md), row 45 of `AGENTS.md`),
step 1 of the five that file lists. Agent Stilt.

## What was wrong

`typeof indexedDB` was `undefined`, and a page that named it without a guard got
a `ReferenceError`. `localStorage` and `sessionStorage` are there
(`src/js/Storage.cpp`) and keep strings; a page that keeps an object, or asks for
anything in a worker, had nowhere to put it. The row is not a defect in a
mechanism — there was no mechanism.

## What changed

Two new files and three lines of wiring.

- **`include/litebird/js/IndexedDb.hpp`, `src/js/IndexedDb.cpp`** — the store and
  the bindings. The database is a table in memory for the process, keyed by
  origin and name, so two pages of one origin see one database and a page of
  another origin sees none. A record's key and value are kept as the engine's
  structured clone (`js_write_structured_clone`), not as a `JsValue`: the store
  then holds nothing the collector has to trace, and a value read back is a copy
  — which is what §"clone a value" asks for, and what makes `get` answer an
  object the page may change without changing what is stored.
- **The order the standard orders**, because it is the part a page can see:
  `open()` returns an `IDBOpenDBRequest` and answers on a task; a rise in
  version fires `upgradeneeded` — with `request.result` already the database —
  before `success`; a fall fires `error` with a `VersionError`; every store
  operation answers on a task of its own; and a transaction fires `complete`
  after the last of its requests, once.
- **Keys** are compared in this file (`compare_keys`: number < string < array,
  arrays element by element) because `get`, `put` and `add` need an order, and
  `add` needs to find the key that is already there to refuse it with
  `ConstraintError`.
- **`src/js/JsInterpreter.cpp`** installs `indexedDB` and the seven interfaces
  beside `caches`; **`Makefile`** compiles the file.

What is deliberately not here, and is the rest of the row: `IDBKeyRange` and
`cmp`, a sequence key path, binary and `Date` keys, indexes and cursors,
overlapping transactions, `versionchange`/`blocked`, a worker's `indexedDB`, and
the disk.

## How it was verified

- `make -j2 all`, then
  `make -j2 suite SUITE=indexeddb_step_1_store_and_requests` —
  **PASSED**. The suite is one page doing the ordinary first-run thing: open
  `shop` at version 1, create two stores inside `upgradeneeded`, write three
  records through one readwrite transaction (one of them a duplicate key), count
  them, read one back, read a key that is not there, clear the store and count
  again, reopen at the same version, raise the version to 3, then ask for 2 and
  be refused. Its log is asserted whole:

  ```
  typeof:object|illegal:TypeError|pending:pending|upgrade:0->1:pending
  |store:items:id:false|opened:shop:v1:items,codes|put1:1|put2:2
  |add-dup:ConstraintError|count1:2|write-complete|get:two|missing:undefined
  |read-complete|cleared:undefined|count2:0|clear-complete|again:v1|raise
  |version-error:VersionError
  ```

  The order is the assertion's point: a request's answer is a task, so nothing
  after the `put` has happened when the script returns, and `complete` comes
  after the last answer and not before it.
- `./build/litebird --run-script` on the same page, run by hand, prints the same
  lines.

## What is still open

The row's steps 2 to 5, and inside step 1 the gaps its own file now lists: a
sequence key path, keys other than number/string/array, `addEventListener` on a
request or a database (the `on*` handler works; the objects are not event
targets the engine's dispatcher knows), `IDBVersionChangeEvent` as an interface,
a worker's `indexeddb`, and `close()`'s refusal of a pending version change.
