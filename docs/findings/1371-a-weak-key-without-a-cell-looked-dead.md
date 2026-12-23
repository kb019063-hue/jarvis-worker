# Finding 1371: a weak key without a cell looked dead

Found while adding `WeakRef` and `FinalizationRegistry`, which did not exist and
which stand on the weak-entry pass of Phase 931. Measured on `2fcd5e95f`, against
Node v22.22.3 with `--expose-gc`:

```js
wm.set(Math.max, 1); wm.set(Map, 2); wm.set(f.bind({}), 3);  gc();
wm.has(Math.max)          // false; Node: true. The same for the other two and for WeakSet
wm.set(key, (function () { return JSON.stringify(this) }).bind({ x: [5] }));  gc();
wm.get(key)()             // {}; Node: {"x":[5]}
```

Both are the collector losing what a page can still reach, with no error said.

1. **The key.** The pass asks "was this key reached?" of a cell. A native or a
   bound function has none until something needs one (`JsValue::function_cell`),
   and `is_marked_reachable` looked at the cell of a script function only, so
   its answer for every other function was no. A weak target is now given its
   cell when it is stored (`ensure_weak_identity`), and the pass asks any
   function's cell.
2. **The value.** `mark_value_reporting` stopped at a value with no unmarked
   cell unless it was a script function. A bound function's target and `this`
   live in its payload, so they were never marked and were swept. It now marks
   any function's payload.

`WeakRef` would have had the first as `deref()` answering `undefined` for a
live function, and a registry as a callback for a target that is not dead.

The general form: a question the collector asks of a *cell* has a third answer,
"it has none", and that must not read as "dead".
