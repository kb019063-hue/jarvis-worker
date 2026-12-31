# Finding 1785 — a database opened without an upgrade blocked every write

The second time a page opens a database it already has, no upgrade runs: the
version matches, `open.onsuccess` answers with the database, and the page goes
on to `db.transaction('s', 'readwrite')`. Inside this engine that write never
answered, and nothing said why:

```
db = open.result            // 's', version 1, no upgradeneeded
tx = db.transaction('s', 'readwrite')
tx.objectStore('s').put({id: 4})     // no success, no error, for ever
```

`open` makes a transaction of its own, the version change transaction, and the
transaction a database keeps its `versionchange` work in is not one the ordering
in `begin_ordering` may ever wait for — it is never *finished*, because its
`complete` is the open request's. The engine knew that: it skipped such a
transaction by its `mode` (`versionchange`) or by its `upgrade` flag. It set the
flag *after* the transaction was made:

```cpp
JsValue transaction = make_transaction(database_state, store_names,
                                       upgrade ? "versionchange" : "readonly", *protos);
auto state = idb_state_of<TransactionState>(transaction);
if (state) state->upgrade = true;      // already registered by begin_ordering
```

With an upgrade, the mode is `versionchange` and `begin_ordering` skips the
transaction by that alone. **Without** an upgrade the mode is `readonly` and the
flag is not set yet, so the open's transaction joined the database's live list
and was never taken out of it. The next `readwrite` of any store overlapped it,
`conflicts` said yes, and `queue_or_hold` held its task until a transaction that
could not finish finished. A page could read; it could not write, ever again,
until the process ended.

It survived every suite before this one because a suite always opened a database
for the first time: the upgrade path was the only path any of them took. Making
the store a file is what puts a *second* open of the same database into a page's
life — the restart in `tests/suites/1785-indexeddb-step-5-the-disk.cpp` is the
first place a page opened what it had made before, and the `put` there hung with
no error until the suite's own ten-second deadline.

`make_transaction` takes the flag now, and sets it before `begin_ordering`:

```cpp
JsValue make_transaction(..., const std::string& mode, const Prototypes& protos,
                         bool upgrade = false) {
    state->upgrade = upgrade;          // before it is registered
```

The step-5 suite's second page writes in a database opened without an upgrade
(`next-key:3`, `auto:first,second,third`), which is the assertion that would
have hung before.
