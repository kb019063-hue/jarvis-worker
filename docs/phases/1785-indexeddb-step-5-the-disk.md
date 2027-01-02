# Phase 1785 — IndexedDB, step 5: the disk, and the quota

**Phase 1785, finding
[1785](../findings/1785-a-database-opened-without-an-upgrade-blocked-every-write.md).**
Task: "IndexedDB does not exist"
([task](../tasks/1368-indexeddb-does-not-exist.md)), step 5 of the five that
file lists — the last of them, after [Phase 1588](1588-indexeddb-step-1.md),
[Phase 1618](1618-indexeddb-step-2.md), [Phase 1692](1692-indexeddb-step-3-lifetime.md)
and [Phase 1772](1772-indexeddb-step-4-cursors.md).

## What was wrong

A database lived in one table for the process and went when the process did. A
page could create a store, put a thousand records in it, and find nothing at all
the next time the browser started — and the browser a person uses was the one
place the engine *did* keep things, because `localStorage` is saved to a file and
`indexedDB` was not. The task's last step had said so from the beginning: "the
disk, one file for each origin, and a limit on it (`QuotaExceededError`)".

The finding was under the second half of the same step: making a database
survive is what makes a page **open a database it already has**, and the open
that finds the database already there — no upgrade — left a transaction in the
queue of its database that nothing could ever finish. Every `readwrite` the page
made afterwards waited for it for ever. Every suite before this one had opened
every database for the first time, so the upgrade path was the only one they
took, and the fault had never been seen.

## What changed

In `src/js/IndexedDb.cpp`, `include/litebird/js/IndexedDb.hpp`, `src/main.cpp`,
`tests/test_suite.cpp` (one include) and `tests/suites/1785-indexeddb-step-5-the-disk.cpp`.

- **A database is a file.** `enable_indexeddb_persistence(dir)` gives the store
  a directory; each origin gets one of its own under it (`https___step5.test/`)
  and one `indexeddb.bin` inside, the way `CacheStorage` keeps `caches.bin`. The
  file is the databases' plain data — magic `LBI1`, the origin, then each
  database's name, version, stores (key path, key generator, `next_key`), their
  indexes (name, key path, `unique`, `multiEntry`) and their records in key
  order — with a record's key and value written as the engine's structured
  clone, node by node: primitives, objects, arrays, `Map`/`Set`, `RegExp`,
  `Date`, the errors, `DOMException`, `ArrayBuffer` and the views over one.
  Nothing in it is a `JsValue`; a value crosses the disk the way it crosses a
  `postMessage`.
- **Read once, written when it changes.** The first `open()` of an origin's
  first database reads that origin's file (`load_origin_databases`), so a page
  that opens what it made last time gets it back at the version it left and no
  `upgradeneeded` runs. A transaction that commits writes it, an abort writes
  what it put back, and `deleteDatabase()` writes the origin again — which for
  an origin with no databases left is 38 bytes: the magic, the origin, and a
  count of zero.
- **Every ask of the filesystem goes through the kernel seam**
  (`kernel().read_whole_file` / `write_whole_file`), as `Storage`'s persist file
  does since [Phase 1749](1749-storage-goes-through-the-kernel-seam.md): a test
  can answer in the seam's place and see exactly what the engine would have
  written, and step 3's broker can deny it there.
- **A quota, in the bytes the file would be.**
  `set_indexeddb_origin_limit(bytes)` — 16 MiB per origin unless set, the same
  number the cache store uses, `0` to turn it off. A `put`, an `add` or a
  cursor's `update` that would take the origin past it is refused with
  `QuotaExceededError` and the record is not in the store afterwards; `delete`
  and `clear` are always allowed, so a page can always get back under it.
- **`restart_indexeddb_storage()`** drops every in-memory database and forgets
  the origins read, so a suite can be a restart: what the next page sees came
  off the disk.
- **The browser keeps them.** `src/main.cpp` enables the persistence for the GUI
  server and the interactive shell next to `localStorage` and the service
  workers (`/tmp/litebird-indexeddb`); every other mode is one run of one page
  and starts empty.
- **The finding's fault**: the transaction an `open` makes is the version change
  transaction, and it is now marked as one *before* it is registered against the
  database's other transactions (`make_transaction(..., bool upgrade)`). A
  version change transaction is never finished — its `complete` is the open
  request's — so one that joined the queue held every later `readwrite` of its
  database for ever.

## How it was verified

`make -j2 suite SUITE=indexeddb_step_5_the_disk` — **PASSED**. A page creates
two stores (one with a key path and a `multiEntry` index, one with a key
generator), writes a `Date`, a `Uint8Array`, a nested object and two generated
keys, and commits twice; the suite restarts; a second page opens the database
with no version and reads it:

```
stores:notes,auto | written | third:3 | done
version:1:notes,auto | count:3 | one:one:86400000:1/2/3
| two:two:{"a":[7,{"b":"c"}]} | tags:2 | next-key:3 | auto:first,second,third | done
deleted | done
fresh:0->1:0 | done
small:1 | big:QuotaExceededError | after-quota:1 | done
retry:2 | quota-count:2 | done
real-written | done / real:yes | done
```

that is: no `upgradeneeded` on the second open, the same version and the same
two stores, three records, the `Date` still a `Date` (its time value 86400000),
the `Uint8Array` still `1/2/3`, the nested object still what it was, the
`multiEntry` index answering after the restart, and the key generator going on
at 3 rather than starting again — which is also the finding's proof, since that
write is a `readwrite` transaction of a database opened without an upgrade.
Then `deleteDatabase`, a restart, and the database is gone (an upgrade from 0 to
1 with no stores). On an origin of its own, with the quota at 2 KiB: a small
record takes, a 4 KiB one is a `QuotaExceededError` with the store left at one
record, and the same write after the quota is raised takes. And the same round
trip through the kernel's own file I/O on a directory that is really there:
what the first page wrote is what the second page reads.

The suite also asserts the shape of the disk: exactly two files, one for each
origin, both named `<dir>/<origin>/indexeddb.bin`, both starting `LBI1`; 961
bytes after the first page, 1045 after the restart and one more record, and 38
bytes after the delete.

The six suites of the earlier steps still pass
(`indexeddb_step_1_store_and_requests`, `indexeddb_step_2_key_order_and_ranges`,
`indexeddb_step_3_abort_and_what_it_puts_back`, `indexeddb_step_3_lifetime`,
`indexeddb_step_4_indexes`, `indexeddb_step_4_cursors`), as does
`storage_persist_goes_through_the_kernel_seam`.

## What is still open

- **The file is rewritten whole on every commit**, including a `readonly` one:
  a page that reads a 5 MB store in a loop writes 5 MB a turn. A commit that
  changed nothing has nothing to write, and a store could be written per store
  rather than per origin; that is the next thing this wants.
- **The quota is measured, not anticipated**: the write is applied, the origin's
  file measured, and the write taken back if it does not fit. It is the right
  number — the bytes a person means — and it is O(the origin) per write.
- The quota is per origin in memory; a browser also counts what the store, the
  caches and `localStorage` together may use, and answers `navigator.storage`.
- ~~A `deleteDatabase()` while another page has the database open should fire
  `versionchange` and wait; it deletes, as it has since step 1.~~ **Done in
  Phase 1801** ([phase](1801-indexeddb-close-versionchange-and-blocked.md)): it
  fires `versionchange`, answers `blocked` while a connection refuses, and runs
  when the last of them has gone.
- Files are never removed, only emptied: an origin that deletes its last
  database leaves the 38 bytes behind, because the seam has no unlink.
- The engine still does not model a sequence key path or
  `IDBVersionChangeEvent` as an interface; `close()`'s pending-request refusal
  and `versionchange`/`blocked` are in since
  [Phase 1801](1801-indexeddb-close-versionchange-and-blocked.md).
