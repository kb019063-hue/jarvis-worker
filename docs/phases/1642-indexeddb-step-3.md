# Phase 1642 — IndexedDB, step 3: a transaction's own life

**Phase 1642, [finding 1642](../findings/1642-the-work-ran-on-after-the-transaction-was-gone.md).**
Task: "IndexedDB does not exist"
([task](../tasks/1368-indexeddb-does-not-exist.md)), step 3 of the five that
file lists — the half that is about one transaction by itself, after
[Phase 1588](1588-indexeddb-step-1.md) and [Phase 1618](1618-indexeddb-step-2.md).

## What was wrong

A transaction could only end one way, by committing: `complete` fired after its
last request and there was nothing else. `abort()` set a flag no code read. A
request that failed — the duplicate `add` that a page gets by accident — was
reported and then ignored, as if it had not. And the queued work of a request
ran whether or not its transaction still existed, because a task cannot see that
the thing it was queued for has gone.

So a page could not get out of a transaction half-done, and could not tell that
one of its writes had failed.

## What changed

In `src/js/IndexedDb.cpp`.

- **`abort()`** — and the transaction's own failure through
  `abort_unless_prevented` — takes the transaction apart: every store it wrote
  is put back as it was when the transaction first wrote to it (`Undo` holds one
  copy per store, taken at the first write, so a rollback is a vector copy in a
  store kept in memory), `transaction.error` becomes the `DOMException`, each
  request still inside it is failed with `AbortError` and fires `error`, and the
  transaction fires `abort`.
- **A failed request takes its transaction with it** unless the page calls
  `preventDefault()` on the event, which is the standard's "the error was not
  handled, so abort the transaction" step. The event is made cancelable for
  exactly this, and a page that never cancels now loses the whole transaction —
  which is what a browser does and what step 1's suite had wrong.
- **A task that runs after the abort does nothing**: each queued operation
  begins with `if (tx->finished) return`, and `answer()` and `refuse()` refuse to
  answer a request whose transaction is gone. This is the fault the phase was
  written against (finding 1642): before it, the writes of an aborted
  transaction landed in the store *after* the rollback that was meant to remove
  them, and a `success` could follow its own `abort`.
- **`transaction.error`**, an accessor that reads the transaction's state and not
  a property of the object — the trap of finding 1588, met again.

## How it was verified

`make -j2 suite SUITE=indexeddb_step_3_abort_and_what_it_puts_back` —
**PASSED**. Four pages, in order: `abort()` before the requests have run (both
requests answer `AbortError`, nothing is written); a duplicate `add` that is not
cancelled (its transaction aborts, the `get` queued behind it answers
`AbortError`, no `success` ever arrives); the same duplicate with
`preventDefault()` (the transaction completes and its later request succeeds);
and what the store holds at the end — two records, the seed's and the cancelled
transaction's, with both aborted transactions' writes gone. The whole log is
asserted, order included.

`tests/suites/1588-indexeddb-step-1.cpp` was corrected with it: its duplicate
`add` had no `preventDefault()` and expected the transaction to survive. It now
cancels the event and says why.

## What is still open

The other half of step 3, and it is the harder one: **transactions that run
together** — two `readwrite` scopes that overlap may not interleave, and one
`readonly` may run beside either — and the **active/inactive lifetime**, by
which a transaction is inactive outside the task that made it and outside its
own requests' handlers, so a `put` from a `setTimeout` is a
`TransactionInactiveError`. Neither is here: every transaction still runs its
requests in the order they were made, and a transaction stays usable from any
task. The lifetime needs a way for a binding to know a task has ended, which the
engine does not hand out yet — that is the design question the next phase
should answer first.
