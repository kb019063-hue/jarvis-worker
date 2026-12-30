# Finding 1690a — the transaction outlived the task that made it

IndexedDB's transactions are the one web API whose permissions expire: a
transaction is active in the task that made it and in the tasks its own requests
are answered in, and nowhere else. The engine had no notion of a task at all — a
binding could ask that *some* script was running (`JsScriptScope`), never which
turn of the event loop it was in — so `IndexedDb.cpp` could not ask the question
the standard makes it ask.

What that cost, measured before any of this was written, on a page that opens a
store, writes once, and writes again from a `setTimeout`:

```
creating-task: ok
microtask: allowed
setTimeout: wrote 2 (a browser throws TransactionInactiveError)
```

Three faults in those three lines' worth of behaviour:

- a `put` from a timer a second later succeeded, where a browser refuses it —
  so a page could loop over a transaction from outside it and never learn;
- a transaction was never released, so the `complete` above it was a line in a
  log and not the end of anything: the object went on answering;
- two `readwrite` transactions on one store ran interleaved, and the later one's
  `get` answered **before** the earlier one's `complete`, having read what the
  earlier one had not yet committed. A page that writes and then reads in a
  second transaction could see half of its own write.

The fix is a number. `EventLoop::begin_task()` counts tasks at the two places a
task begins, a transaction stamps the number it was made in and the number of
the task each of its requests is answered in, and a request is refused when the
current number is neither. The trap, and the reason the design was written into
the task file before it was coded: `run_microtasks` sends every job through the
same `EventLoop::run_callback` as a task does, so a counter in `run_callback`
would make each `.then()` a task of its own and refuse the `put` inside it that
the standard allows. The counter is at the task call sites; `run_callback`
counts depth instead, and a script the host starts with no callback on the stack
is a task too — otherwise a transaction made by a suite's `eval` would belong to
whatever task ran last, and the tests would be testing the wrong thing.

The same number is what the ordering needed. A database keeps the transactions
live on it; a transaction whose scope overlaps an earlier one, where either
writes, holds its request tasks until the earlier one's `complete` has been
queued. Which is why the two halves of step 3 could not be separated: the
lifetime is what a transaction knows, and the ordering is what a database knows
about the lifetimes in it.
