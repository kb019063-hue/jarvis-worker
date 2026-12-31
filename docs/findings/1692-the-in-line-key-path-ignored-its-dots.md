# Finding 1692 — the in-line key path ignored its dots

A store made with an in-line key path read it with an ordinary property lookup:

```cpp
if (has_key_path) key = args[0].get_property(key_path);
```

so `{keyPath: 'a.b'}`, which the standard defines as *the `b` of the `a` of the
value*, asked the value for a property literally named `a.b`. Nothing has one.
Every `put` into such a store therefore found `undefined` for its key, and a
store with a key generator quietly minted 1, 2, 3 for records that named their
own keys — the write succeeded, the answer was a number nobody asked for, and
the value's `a.b` was stored as nothing but a field.

Found while writing `index_keys_of`, which needed the same walk and had it:
the index side would have answered correctly and the store side would not, which
is the sort of disagreement an index is supposed to make impossible.

`value_at_path` walks the dots (`'a.b.c'` is a property of a property), answers
`undefined` for a path that runs into a primitive or off the end of an object,
and is what the store's in-line key and every index key path now use.

The suite that covers both: `indexeddb_step_4_indexes` reads a store through an
index on `addr.city` and gets the two records it should.
