# Phase 1692 — IndexedDB, step 3, second half: how long a transaction lives

**Phase 1692, findings 1692 — [the transaction outlived the task that made
it](../findings/1692-the-transaction-outlived-the-task-that-made-it.md) and [the
event a request fired had no target](../findings/1692-the-event-a-request-fired-had-no-target.md).**
Task: "IndexedDB does not exist"
([task](../tasks/1368-indexeddb-does-not-exist.md)), step 3 of the five that
file lists — the half left open by [Phase 1642](1642-indexeddb-step-3.md), after
[Phase 1588](1588-indexeddb-step-1.md) and [Phase 1618](1618-indexeddb-step-2.md).
The design it is built from is in that task file, written for #1663 and measured
against the engine before any of this was coded.

**This is a re-land.** The work was written and merged once — as #1690, in a lot
of seventeen pull requests — and the landing session reverted that whole lot
(`3cd387b4`, "the watch pull request was merged after its lot failed the
Sanitizers heap-use-after-free in suite 1516, which carried the unlanded control
lot tree into main"), which restored the tree of `74a938c` and took this work
out of `main` with it. It is here again under this pull request's own number,
which the landing gate requires of every file a pull request adds, together with
step 4's index half — those indexes are built on this lifetime and cannot land
before it.

## What was wrong

A transaction could be used from anywhere, for ever. The standard makes one
*active* only in the task that made it and in the tasks its own requests are
answered in; outside those it is inactive and every request made of it is a
`TransactionInactiveError`. The engine had no idea what a task was, so a `put`
from a `setTimeout` a second later worked, a transaction that nothing was asked
of never committed at all, and two `readwrite` transactions on one store ran
interleaved — the second answered before the first had committed, so a page
could read half of what it had just written.

## What changed

In `src/js/EventLoop.cpp`, `include/litebird/js/EventLoop.hpp` and
`src/js/IndexedDb.cpp`.

- **The loop counts tasks.** `EventLoop::begin_task()` takes the next number and
  makes it current, remembering the enclosing one for `end_task()`;
  `current_task()` reads it. It is called at the two places a *task* begins —
  the task queue and a timer's callback — and **not** in `run_microtasks`, which
  is the trap the design named: a microtask is not a task, and a counter
  incremented there would make every `.then()` its own task and refuse the
  `put` the standard allows. `run_callback` counts its own depth instead, so it
  can tell whether a script entry is a task or a callback.
- **A script the host starts is a task.** `enter_script()` takes a number when
  the script depth rises from 0 to 1 with no callback running — an `eval` from a
  suite, a deferred script — and `leave_script()` gives it back. Without this a
  transaction made by a test's `eval` would be stamped with whatever task ran
  last, and every test of the lifetime would be testing the wrong thing.
- **A transaction knows its own task.** `TransactionState` keeps
  `creation_task`, stamped when it is made, and `active_task`, stamped when one
  of its requests is served — the handler that answers it runs in that same
  task. `may_be_used()` is the standard's flag: the current task must be one of
  the two. `put`, `add`, `get`, `getKey`, `delete`, `count` and `clear` all ask
  it, and answer `TransactionInactiveError` when it says no.
- **A transaction that is asked for nothing commits.** A task queued when the
  transaction is made fires `complete` if nothing has been asked of it by then —
  which is what a browser does at the end of the task that made it.
- **Overlapping scopes wait their turn.** Every database keeps the transactions
  live on it (weak pointers). A transaction whose scope overlaps an earlier live
  one, where either writes, waits for it: its request tasks are held and released
  when the earlier one's `complete` has been queued, so a later transaction never
  answers before the earlier one is complete. Two `readonly` transactions do not
  wait for each other.
- **The event a request fires names the request.** `call_handler` dispatched the
  event at its target, which is what makes `e.target.result` — how every
  IndexedDB sample reaches the answer — work at all (the second finding).

## How it was verified

`make -j2 suite SUITE=indexeddb_step_3_lifetime` — **PASSED**. One page, five
parts, the whole log asserted in order:

```
creating:ok | microtask:ok | target:true | read:a | answer:ok | complete
| later:TransactionInactiveError | again:TransactionInactiveError
| second-made | first-complete | second-read:one | second-complete
| empty-complete | count:5 | four:undefined | ten:one | done
```

that is: a `put` in the task that made the transaction, in a microtask of it and
in the handler of one of its own requests all succeed, and the handler's event
names the request; a `put` from a `setTimeout` after `complete` is a
`TransactionInactiveError`, and so is a request asked of the transaction again;
the second `readwrite` reads what the first wrote **after** the first's
`complete`; a transaction nothing was asked of fires `complete` before the timer
set beside it; and the store ends with the five records the successful writes
made and none of the refused one's.

The three suites of the earlier steps still pass
(`indexeddb_step_1_store_and_requests`, `indexeddb_step_2_key_order_and_ranges`,
`indexeddb_step_3_abort_and_what_it_puts_back`), and the engine's whole suite was
run with this change: every suite passed except the worker-message tests, which
time out intermittently in this sandbox — a stretch from `worker_mime_policy…`
to the end of the run fails on the base commit too, twice, with `done === 8` and
`arrived`, so the flakiness is the machine and not this change (4 cores' worth of
builds and a 2 GB test binary against 3.9 GB of memory, swap at 6%).

## What is still open

Step 4 (indexes, cursors, `getAll`, `getAllKeys`) and step 5 (the disk, one file
per origin, and a limit that answers `QuotaExceededError`) — both in since
[Phase 1772](1772-indexeddb-step-4-cursors.md) and
[Phase 1785](1785-indexeddb-step-5-the-disk.md). Within step 3: `versionchange`
and `blocked`, and a `close()` that refuses the requests still pending — in
since [Phase 1801](1801-indexeddb-close-versionchange-and-blocked.md), which
also made a connection belong to the page that opened it. The ordering is per
database *connection* only in the sense the engine has, since a transaction
belongs to the `IDBDatabase` that made it and the live list is keyed by the
database's origin and name, so two connections to one database in one realm do
wait for each other.
