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
`indexedDB`; and `versionchange`, `blocked` and a `close()` that closes were not
modelled then — they are since [Phase 1801](../phases/1801-indexeddb-close-versionchange-and-blocked.md).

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
**The other half is in since Phase 1692** ([phase](../phases/1692-indexeddb-step-3-lifetime.md),
finding [1692](../findings/1692-the-transaction-outlived-the-task-that-made-it.md) and
[again](../findings/1692-the-event-a-request-fired-had-no-target.md)):
the **active/inactive lifetime** — `TransactionInactiveError` outside the task
that made the transaction and outside its own requests' answers, while a
microtask of that task is still inside it — and **transactions that run
together**, an overlapping `readwrite` answering only after the one before it is
complete. The engine counts tasks now (`EventLoop::begin_task` /
`current_task`), which is what both needed; step 3 is done.

**Step 4's index half is in since Phase 1692** ([phase](../phases/1692-indexeddb-step-4-indexes.md),
finding [1692](../findings/1692-the-in-line-key-path-ignored-its-dots.md) and
[1692](../findings/1692-null-is-a-query-the-standard-allows.md)): `createIndex`,
`deleteIndex`, `index`, `indexNames` and the `IDBIndex` object with `get`,
`getKey`, `count`, `getAll` and `getAllKeys` over a key, a range or nothing;
`unique` enforced on the write and refused over records that already clash;
`multiEntry` and dotted key paths (the second finding was that a store's in-line
key path ignored its dots); and `getAll`/`getAllKeys` on the store itself. An
index keeps no second copy of anything — a query walks the records and asks each
for its keys — so it cannot disagree with what it indexes.

**Step 4's cursor half is in since Phase 1772** ([phase](../phases/1772-indexeddb-step-4-cursors.md),
[finding](../findings/1772-a-read-only-transaction-was-not-read-only.md)):
`openCursor` and `openKeyCursor` on a store and on an index, with `continue`,
`continue(key)`, `advance`, `continuePrimaryKey`, `update` and `delete`, and the
four directions (`next`, `nextunique`, `prev`, `prevunique`); a cursor is one
request answered again, so `null` at the end is the request's answer and not a
second request. Two things of the standard are still not here: a direction the
engine does not name is a `TypeError` where it is asked, but a `continue()`
while the previous step's request is still unanswered is not an
`InvalidStateError`. And the finding is worth a line of its own — **a `readonly`
transaction was not read-only**: `put`, `add`, `delete` and `clear` on a store,
and `update`/`delete` on a cursor, wrote in one, where a browser throws
`ReadOnlyError`. They are refused now. **Step 4 is done.**

What step 4 does not do, in its own words: a cursor has no "iterating" flag
(above); `cursor.update()` writes over the record on a task, so a record that
went out from under the cursor is an `error` event on the request rather than an
exception; and `IDBCursor` is an illegal constructor whose `instanceof` answers
only through the prototype, the same shape `IDBIndex` has.

## The other half of step 3, worked out before it is written

Investigated on 29 December 2026, at `21b231ce`, because the lifetime is the one
part of step 3 that cannot be written without deciding what the engine is to
tell a binding. **Nothing is changed by this section**: it is the plan, and the
next phase is the code. Written for #1663, a document-only pull request, which
takes no phase and no finding.

**What the standard asks.** A transaction is *active* during the task that made
it and during the task of each of its requests' handlers, and *inactive* at every
other time: a `put` from a `setTimeout`, from a promise that resolves later, or
from another transaction's handler is a `TransactionInactiveError`. Microtasks
belong to the task that queued them, so they are still active.

**What the engine has.** `EventLoop::run_callback` (`src/js/EventLoop.cpp:243`)
is the one place a queued callback runs: `run_callback(task)` at `:344` (the task
queue), `run_callback(callback)` at `:442` (a timer, wrapped into a
`QueuedCallback` at `:430`), and `run_callback(job)` at `:302`, inside
`run_microtasks`. `JsScriptScope` (`JsOps.hpp:201`) brackets a host→script call
and counts script depth, but it carries no identity and announces no end.
Nothing else knows what a task is: `run_until_idle` drives the loop, and a
binding sees only "some script is running".

The third call site is the trap, and it is why this was written down before it
was coded: **a microtask is not a task**. `run_microtasks` sends every job
through `run_callback`, so a counter incremented in `run_callback` would make
each `.then()` its own task, a transaction made inside one inactive in the next,
and `put` inside a `.then()` that the standard allows a `TransactionInactiveError`
that no browser gives. The counter belongs at the two task call sites — or
`run_callback` grows a `bool is_task` and only `:344` and `:442` pass true.

**What it does today**, measured on 29 December 2026 at `21b231ce` with
`./build/litebird --run-script` on a page that opens a store, writes once and
then writes again from a `setTimeout` 20 ms later:

```
creating-task: ok
microtask: allowed
setTimeout: wrote 2 (a browser throws TransactionInactiveError)
```

The first two lines are right and must stay right; the third is the fault. It
also shows that a transaction survives the `complete` it should have fired after
its first request — so the lifetime and the auto-commit are one piece of work,
not two.

**The smallest thing that gives a binding what it needs** — two integers and one
accessor:

1. `EventLoop` counts tasks: `uint64_t m_task_counter`, incremented where a
   *task* begins — `:344` and `:442`, never the microtask drain — and
   `uint64_t current_task() const`. One increment per task, no allocation.
2. A script entry with no task running — an `eval` from the host, a suite, a
   deferred script at load — is a task of its own: increment when the script
   depth rises from 0 to 1 and no callback is running. Without this a transaction
   made from a suite's `js.eval` would look like it was made in whatever task ran
   last, and every test of the lifetime would be testing the wrong thing.
3. A transaction keeps `creation_task = current_task()`. When one of its requests
   is served, it sets `active_task = current_task()` for the length of that
   callback. A new request is allowed when `current_task()` is either of those
   and refused otherwise — which is the standard's flag, exactly, and microtasks
   stay inside the task that queued them for free.

**Overlapping scopes** are the other half of the same step and want the same
bookkeeping plus a queue: one ordered list per database of the transactions that
are live, a `readwrite` whose scope overlaps an earlier live `readwrite` created
inactive with its request tasks held, and those tasks released when the earlier
one commits or aborts. `readonly` never waits on another `readonly`.

**Built in Phase 1692** exactly as above, and the three probes it ends with are
the three parts of `tests/suites/1692-indexeddb-step-3-lifetime.cpp`. The one
thing this section did not foresee is that the empty transaction — nothing asked
of it — never committed either, so it needed the loop's new task number to have
a "when the task that made it is over" at all.

**What it costs, and what could go wrong.** One integer per callback and two per
transaction, which is nothing; the risk is in the second half of a test suite
that drives the loop by hand (`EventLoop::tick()` in a `while`), where a task
boundary must be counted exactly once per turn or a whole test's transactions go
inactive mid-handler. The probes to write first, in this order: a `put` from a
`setTimeout` throws `TransactionInactiveError`; a `put` inside `onsuccess` does
not; two overlapping `readwrite` transactions see each other's order and the
earlier one's `complete` comes first.

## The other half of step 3, worked out before it is written

Investigated on 29 December 2026, at `21b231ce`, because the lifetime is the one
part of step 3 that cannot be written without deciding what the engine is to
tell a binding. **Nothing is changed by this section**: it is the plan, and the
next phase is the code. Written for #1663, a document-only pull request, which
takes no phase and no finding.

**What the standard asks.** A transaction is *active* during the task that made
it and during the task of each of its requests' handlers, and *inactive* at every
other time: a `put` from a `setTimeout`, from a promise that resolves later, or
from another transaction's handler is a `TransactionInactiveError`. Microtasks
belong to the task that queued them, so they are still active.

**What the engine has.** `EventLoop::run_callback` (`src/js/EventLoop.cpp:243`)
is the one place a queued callback runs: `run_callback(task)` at `:344` (the task
queue), `run_callback(callback)` at `:442` (a timer, wrapped into a
`QueuedCallback` at `:430`), and `run_callback(job)` at `:302`, inside
`run_microtasks`. `JsScriptScope` (`JsOps.hpp:201`) brackets a host→script call
and counts script depth, but it carries no identity and announces no end.
Nothing else knows what a task is: `run_until_idle` drives the loop, and a
binding sees only "some script is running".

The third call site is the trap, and it is why this was written down before it
was coded: **a microtask is not a task**. `run_microtasks` sends every job
through `run_callback`, so a counter incremented in `run_callback` would make
each `.then()` its own task, a transaction made inside one inactive in the next,
and `put` inside a `.then()` that the standard allows a `TransactionInactiveError`
that no browser gives. The counter belongs at the two task call sites — or
`run_callback` grows a `bool is_task` and only `:344` and `:442` pass true.

**What it does today**, measured on 29 December 2026 at `21b231ce` with
`./build/litebird --run-script` on a page that opens a store, writes once and
then writes again from a `setTimeout` 20 ms later:

```
creating-task: ok
microtask: allowed
setTimeout: wrote 2 (a browser throws TransactionInactiveError)
```

The first two lines are right and must stay right; the third is the fault. It
also shows that a transaction survives the `complete` it should have fired after
its first request — so the lifetime and the auto-commit are one piece of work,
not two.

**The smallest thing that gives a binding what it needs** — two integers and one
accessor:

1. `EventLoop` counts tasks: `uint64_t m_task_counter`, incremented where a
   *task* begins — `:344` and `:442`, never the microtask drain — and
   `uint64_t current_task() const`. One increment per task, no allocation.
2. A script entry with no task running — an `eval` from the host, a suite, a
   deferred script at load — is a task of its own: increment when the script
   depth rises from 0 to 1 and no callback is running. Without this a transaction
   made from a suite's `js.eval` would look like it was made in whatever task ran
   last, and every test of the lifetime would be testing the wrong thing.
3. A transaction keeps `creation_task = current_task()`. When one of its requests
   is served, it sets `active_task = current_task()` for the length of that
   callback. A new request is allowed when `current_task()` is either of those
   and refused otherwise — which is the standard's flag, exactly, and microtasks
   stay inside the task that queued them for free.

**Overlapping scopes** are the other half of the same step and want the same
bookkeeping plus a queue: one ordered list per database of the transactions that
are live, a `readwrite` whose scope overlaps an earlier live `readwrite` created
inactive with its request tasks held, and those tasks released when the earlier
one commits or aborts. `readonly` never waits on another `readonly`.

**What it costs, and what could go wrong.** One integer per callback and two per
transaction, which is nothing; the risk is in the second half of a test suite
that drives the loop by hand (`EventLoop::tick()` in a `while`), where a task
boundary must be counted exactly once per turn or a whole test's transactions go
inactive mid-handler. The probes to write first, in this order: a `put` from a
`setTimeout` throws `TransactionInactiveError`; a `put` inside `onsuccess` does
not; two overlapping `readwrite` transactions see each other's order and the
earlier one's `complete` comes first.

**The row's five steps, in its own order** — all five are in now, the last of
them in this phase's pull request:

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

**Step 5 is in since Phase 1785** ([phase](../phases/1785-indexeddb-step-5-the-disk.md),
[finding](../findings/1785-a-database-opened-without-an-upgrade-blocked-every-write.md)):
one directory for each origin and one `indexeddb.bin` in it, read the first time
that origin's first database is opened and written whenever a transaction of it
commits, aborts or is deleted; the values cross the file as the engine's
structured clone, node by node; every ask of the filesystem goes through the
kernel seam; and a per-origin quota — 16 MiB unless set — refuses a write that
would pass it with `QuotaExceededError` and takes the write back. The browser
keeps them (`src/main.cpp`, next to `localStorage` and the service workers). The
finding is what the second open of a database found: **a database opened without
an upgrade left a transaction in its database's queue that nothing could ever
finish, and every later `readwrite` of that database waited for it for ever** —
the open's transaction was marked as the version change transaction *after* it
had been registered. **Step 5 is done, and with it the five steps of this row.**

What step 5 does not do, in its own words: the file is rewritten whole on every
commit (a `readonly` one included); the quota is measured after the write and
the write taken back rather than anticipated; and the files are emptied, never
removed, because the seam has no unlink. Its fourth item —
"a `deleteDatabase()` with the database open elsewhere still deletes rather than
asking" — is done: since
[Phase 1801](../phases/1801-indexeddb-close-versionchange-and-blocked.md) a
delete, and an `open()` at a higher version, fire `versionchange` on the
connections in the way, `blocked` on the request, and run when the last of them
has closed.

**`close()`, `versionchange` and `blocked` are in since Phase 1801** ([phase](../phases/1801-indexeddb-close-versionchange-and-blocked.md),
[finding](../findings/1801-a-connection-outlived-the-page-that-opened-it.md)):
`close()` closes — a closed connection makes no transaction and no store — and a
version change asks the connections that are in its way, says `blocked` on its
request while one refuses, and runs when the last of them has gone, on a task of
its own. A connection belongs to the page that opened it, so a page that goes
away takes its connections with it; the finding is what their not doing so cost.
Still not modelled: `IDBVersionChangeEvent` as an interface, the other events
through `addEventListener`, `closePending` (`close()` closes at once rather than
at the connection's last `complete`), and a connection made while a change is
already waiting, which is counted in the way but is never told.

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
