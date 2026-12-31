# Finding 1772 — a read-only transaction was not read-only

`db.transaction('s')` is a `readonly` transaction — the mode the standard
defaults to, and the one a page that only reads is supposed to be unsafe in
neither direction. The engine has kept the mode since step 1 (`TransactionState`
carries it, and `conflicts` uses it to decide which transactions may run
together), and no write ever asked it:

```
var tx = db.transaction('s');                     // readonly
tx.objectStore('s').put({ id: 5, name: 'E' });    // a browser: ReadOnlyError
tx.objectStore('s').delete(3);                    // a browser: ReadOnlyError
tx.objectStore('s').clear();                      // a browser: ReadOnlyError
```

Each of those wrote. The third emptied the store from a transaction that had
asked only to read it, and the records were gone — measured while writing the
cursor suite, where the read-only step ran `put`, `delete` and `clear` and then
found the store empty for the cursor it opened next.

It matters most for cursors, which is where it was found: `cursor.update()` and
`cursor.delete()` are the two writes a page reaches for while reading, and
neither can tell by itself that the transaction it is in was never allowed to
write. A page that used one inside a `readonly` transaction got a write where a
browser gives a `ReadOnlyError`, and the difference is silent.

`refuse_readonly` asks the mode in the five places a write begins: `put` and
`add`, `delete` and `clear` on a store, and `update` and `delete` on a cursor.
Only `readonly` is refused; `readwrite` and the version change transaction both
write, and the version change transaction is the one that also makes and drops
stores. The five suites of the earlier steps still pass — each of them writes
only in a `readwrite` transaction, which is what a page that knows the rule
does.
