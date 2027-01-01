# Phase 1801 — IndexedDB: `close()`, `versionchange` and `blocked`

**Phase 1801, finding
[1801](../findings/1801-a-connection-outlived-the-page-that-opened-it.md).**
Task: "IndexedDB does not exist" ([task](../tasks/1368-indexeddb-does-not-exist.md)).
The three things its steps named as not modelled and left for later:
`close()`, `versionchange` and `blocked` — step 1's list of what it did not do,
step 3's "What is still open"
([Phase 1692](1692-indexeddb-step-3-lifetime.md)), and step 5's, which had a
`deleteDatabase()` deleting a database another page had open
([Phase 1785](1785-indexeddb-step-5-the-disk.md)).

## What was wrong

`close()` existed and did nothing:

```cpp
js_define_method(proto, "close", 0, [](Args) -> JsValue { return JsValue::make_undefined(); });
```

A page that closed its connection went on making transactions on it, and
nothing anywhere was told that it had closed. Nothing was told anything about a
connection, because the engine had no idea one existed: `open()` answered with
an `IDBDatabase` and forgot it. So a second `open()` at a higher version ran its
upgrade into a database that a page still had open — the stores and indexes that
page was using could go out from under it — and `deleteDatabase()` erased a
database another page had open, which step 5's write-up had recorded as the way
it was.

The standard asks a version change to *ask*: fire `versionchange` on every
connection that is in the way, fire `blocked` on the request if one refuses to
go, and run the change when the last of them has closed. And a connection that
has been closed takes no transaction: `transaction()`, `createObjectStore()` and
`deleteObjectStore()` answer `InvalidStateError`.

## What changed

In `src/js/IndexedDb.cpp` and `include/litebird/js/IndexedDb.hpp`.

- **A connection is a thing the engine knows.** `register_connection` puts a
  database in `connections()`, keyed by origin and name, when an `open()`
  answers — after the version change transaction is finished, so a page is never
  told about a connection that is still opening. `live_connections(key)` answers
  the ones that are still open: not closed by `close()`, not collected, and not
  belonging to a page that has gone (the finding).
- **`close()` closes.** It marks the connection closed, lets go of the request
  that was waiting for it, and releases a version change that was waiting
  (`release_pending_change`). Everything after it on that connection is an
  `InvalidStateError`: `transaction()`, `createObjectStore()`,
  `deleteObjectStore()`. A second `close()` is nothing at all, as the standard
  says.
- **`when_connections_close(key, request, new_version, proceed)`** is the one
  place both callers go through. With no connection in the way, the change runs
  now, as it always did. With one, each gets `versionchange` — an `Event`
  carrying `oldVersion` (the version in the registry) and `newVersion`, which is
  `null` for a delete — and then the connections are looked at *again*, because
  a page that does what it is told closes in that handler and must not be made
  to wait for a `blocked` it does not deserve. Only if one is still open is the
  change stored and `blocked` fired on the request.
- **The change runs on a task of its own.** `release_pending_change` queues
  `proceed` rather than calling it, so a `close()` inside a handler — including
  the `versionchange` handler it was just given — does not run an upgrade inside
  that handler.
- **`open()` and `deleteDatabase()` both use it.** An `open()` at a version
  higher than the database's (the target read under the registry's lock; no
  version asked and none on disk is 1, which is a rise from nothing) and every
  `deleteDatabase()` that finds a connection. What an `open()` does once it may —
  the upgrade, `upgradeneeded`, the transaction, the answer — moved into a
  `finish` lambda, captured by value because it may run later, from another
  connection's `close()`.
- **A connection belongs to the realm that opened it** (`DatabaseState::realm_id`,
  `dom::find_realm` and `Realm::alive`). That is the finding: a page that has
  gone takes its connections with it, at the moment `shutdown_realm` runs,
  rather than at the next collection.

## How it was verified

`make -j2 suite SUITE=indexeddb_close_versionchange_and_blocked` — **PASSED**.
One page closes its own connection and finds it makes no transaction; the same
database is opened again, and a version 2 is asked for while that connection is
open; the page closes it from a timer, once it has been told; a version 3 is
asked for while the page closes *in the handler*; and the database is deleted
while the third connection is open. The assertion is the whole log, because
order is all of it:

```
closed:InvalidStateError | twice:ok | reopen:1
vc:1>2:true | blocked | closing | upgrade:1>2 | second:2
vc2:2>3 | ordering:before-close | ordering:after-close | upgrade:2>3 | third:3
vc-del:3:true | blocked-del | deleted:true
again-upgrade:0>1 | again:1 | stores:none | done
```

that is: `close()` really closes (`InvalidStateError` for the next
`transaction()`), twice is harmless, and the database opens again at once;
`versionchange` arrives on the *connection* with the version it has and the one
asked for, and `e.target` is that connection; `blocked` arrives on the open
request only because the page did not close in the handler, and the upgrade runs
after the timer closed it and not inside the handler; a page that closes in the
handler gets no `blocked` — `vc2` is followed by the upgrade, and
`ordering:after-close` comes before it; a `deleteDatabase()` asks with
`newVersion === null`, and `blocked-del` then `deleted`; and what is left after
the delete is a database that was never made, upgrading from 0 to 1 with no
stores.

The suites of the five steps still pass — `indexeddb_step_1_store_and_requests`,
`indexeddb_step_2_key_order_and_ranges`,
`indexeddb_step_3_abort_and_what_it_puts_back`, `indexeddb_step_3_lifetime`,
`indexeddb_step_4_indexes`, `indexeddb_step_4_cursors`,
`indexeddb_step_5_the_disk` — and the whole unit sweep gets past every one of
them. Step 1's suite changed by a line: it opens `shop` three times and then asks
for version 3, and a browser blocks that too, so it closes what it opened, as a
page must. (The whole sweep stops later, at
`getcomputedstyle_with_many_container_rules`, the container-rule timing budget
that `AGENTS.md`'s open tasks name; nothing of this phase is in that suite.)

## What is still open

- **`IDBVersionChangeEvent` is still not an interface.** `versionchange` and
  `blocked` are `Event`s with `oldVersion` and `newVersion` as own properties,
  as `upgradeneeded` has been since step 1: `instanceof` answers false.
- Every IndexedDB event still fires only through the `on*` slot:
  `addEventListener('versionchange', …)` on a database sees nothing.
- **`close()` closes at once**, where the standard closes a connection when the
  transactions it has made have finished (`closePending`). The requests already
  in flight still answer, but a version change waiting for that connection goes
  as soon as `close()` is called rather than at that connection's last
  `complete`.
- **A connection made while a version change is already waiting is not told.**
  `register_connection` does not look at the queue: a page that opens the
  database at the version it has while a higher one is blocked is counted as
  being in the way when the older connections go, and was never given a
  `versionchange` to act on.
- **A page that dies while a version change is waiting** is noticed at the next
  look at that database's connections — another `open()` or `close()` — and not
  before: nothing re-checks the queue by itself.
- The file is still rewritten whole on every commit, the quota is measured
  rather than anticipated, and files are emptied rather than removed, as step 5
  left them.
