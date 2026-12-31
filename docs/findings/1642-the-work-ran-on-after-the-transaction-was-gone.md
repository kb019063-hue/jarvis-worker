# Finding 1642 — the work ran on after the transaction was gone

A transaction's operations are tasks: `put` returns a request at once and the
write happens when the task runs. `abort()` is not a task — it takes effect
where it is called. So the two can meet in either order, and the first version
of `abort()` only did half the job: it rolled the stores back, fired `abort`, and
failed the requests still inside the transaction. The task of each of those
requests then ran anyway, wrote its record into the store the rollback had just
restored, and called `answer()` — which, being a `success` for a request that
had already fired `error`, told the page its aborted write had landed.

```
after-abort key1=undefined key2=gone     <- key 1 was deleted, key 2 was written:
                                           both after the abort that undid them
```

and in the other shape:

```
later AbortError
unexpected-later                          <- the same request, an error and then a success
```

Two lines fix it, and both are about a task not being able to see that the thing
it was queued for has gone:

- every queued operation starts with `if (tx->finished) return;`
- `answer()` and `refuse()` do nothing for a request whose transaction is gone.

The rollback itself was never wrong; it was simply undone afterwards by the work
it was meant to cancel. That is the shape of the fault worth remembering: a
rollback and a queue of pending work have to be cancelled together, or the queue
wins, because it always runs later.

**The same trap as finding 1588, met a second time.** `transaction.error` was
first written as an accessor on the prototype with the transaction setting a
property of the same name — an ordinary `[[Set]]` that finds the getter and
drops the write. It answered `undefined` for an `AbortError` that was plainly
there. The accessor now reads the state, and the two places in this file that
have a getter on a prototype say why in a comment, because the third one will be
written by someone who has not read either finding.
