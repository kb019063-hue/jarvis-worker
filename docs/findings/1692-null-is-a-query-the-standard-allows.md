# Finding 1692 — `null` is a query the standard allows

`get`, `delete`, `count`, and now `getAll` and `getAllKeys`, take a *query*: an
`IDBKeyRange?` in the standard's own writing, which admits `null` and means
there is no query — every record, for the ones that can answer with more than
one. The engine accepted only `undefined`:

```
store.count(null)      DataError: The parameter is not a valid key   (a browser: every record)
store.getAll(null, 2)  DataError                                      (a browser: the first two)
```

It is a small thing that pages do, because `getAll(null)` reads better than
`getAll()`, and it cost a `DataError` in the middle of a transaction — which,
since a refused request aborts its transaction, could take a whole
`readwrite` with it.

`absent(value)` is `undefined` or `null`, and the three query paths — a store's
`get`/`delete`/`count`, its two `getAll`s, and an index's five — ask it. The two
that need exactly one record (`get` and `delete`; `get` and `getKey` on an
index) still refuse a query they were not given, with `DataError`, which is what
a browser does.
