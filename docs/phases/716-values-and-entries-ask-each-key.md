# Phase 716 — `Object.values` and `Object.entries` ask each key's descriptor

Task: none in the table. This phase took a defect its own measurement found
(finding 716) and opened row
[716](../tasks/716-object-values-and-entries-are-told-a-key-is-still-there.md)
for what it did not do. No open pull request had the files when it began.

`Object.values` and `Object.entries` took the `[[OwnPropertyKeys]]` list and
then read every key of it. §7.3.24 (the spec's Note calls it
`EnumerableOwnProperties`) re-asks `[[GetOwnProperty]]` about each key **as it
reaches it**, because reading one can run a getter that changes the rest of the
list:

```
Object.entries({ a: 'A', get b() { delete this.c; return 'B'; }, c: 'C' })
// Node:   [["a","A"],["b","B"]]
// before: [["a","A"],["b","B"],["c",null]]
```

## What was wrong

`src/js/BuiltinsObject.cpp`:

```cpp
js_define_method(object_ctor, "values", 1, [](Args args) {
    std::vector<JsValue> values;
    for (const auto& key : reflected_own_keys(object, false)) values.push_back(object.get_property(key));
    return JsValue::make_array(values);
});
```

and the same shape in `entries`. Two things were missing from that loop. The
descriptor was never asked, so a key deleted by a getter was still read — and a
key made non-enumerable by one was still reported. And nothing said so: the read
of a property that is gone answers `undefined`, which `JSON` writes as `null`,
which is why the wrong answer looked like a plausible value rather than an
error.

## What changed

- A new `enumerable_own_properties(object)` beside `reflected_own_keys`, in
  `src/js/BuiltinsObject.cpp`. For each key of the full `[[OwnPropertyKeys]]`
  list it skips a symbol key (§7.3.24 answers strings only), asks
  `descriptor_for` about the key **now**, skips it if the descriptor is gone or
  not enumerable, and only then reads the value. It answers the key/value pairs.
- `Object.values` and `Object.entries` both go through it; `entries` builds
  `[key, value]` from the pair.
- `descriptor_for` is forward-declared above the helper, since it is defined
  further down the file.

And one thing the change broke, found by `make dom-conformance` going 678 → 677:

- `element.dataset` is a `DOMStringMap` (§3.2.6.6). Its names are data
  attributes, reported through a `keys` hook, and there is no property table
  behind them — so `descriptor_for` answered `undefined` for every one of them.
  It did not matter while `Object.entries` read the key list and never asked;
  with the descriptor asked, `Object.entries(dataset)` came back `[]` while
  `Object.keys(dataset)` still listed the names. `DatasetState` now implements
  `computed_property` (writable, enumerable, configurable — the same three
  `data()` writes), which is how `classList`, `NamedNodeMap` and the collections
  already answer. The suite holds this half too: reverting only that hunk fails
  it at line 138.

`Object.keys` is unchanged on purpose: §20.1.2.17 filters the key list and reads
no value, so no getter can run during it. `Object.assign` was already right — it
asks `has_own_property` before each copy — and was not touched.

## Effect, measured against Node v22.22.3

| statement | Node | before | after |
|---|---|---|---|
| `Object.entries` with a getter that deletes `c` | two entries | three, the third `["c",null]` | two entries |
| the same with `Object.values` | `["A","B"]` | `["A","B",null]` | `["A","B"]` |
| getter makes `c` non-enumerable | two entries | three | two |
| getter makes `c` non-configurable | three entries | three | three |
| array getter at `0` sets `length = 1` | `[["0","z"]]` | three, two of them `null` | `[["0","z"]]` |
| getter adds `this.z` | two entries | two | two |
| getter changes a later value | `[1,2,9]` | `[1,2,9]` | `[1,2,9]` |
| `Object.keys` of the deleting object | three keys | three keys | three keys |
| a symbol key | not a pair | not a pair | not a pair |
| a string receiver | `[["0","a"],["1","b"]]` | same | same |
| a throwing getter | `RangeError` | `RangeError` | `RangeError` |

test262, the whole suite in this sandbox:

```
test262 at 2e58f87d8350: 15686 tests run, 14 skipped (modules)
  litebird   15423 pass (98.3%)  [fail 263]
```

15,419 → **15,423**: `built-ins/Object/entries` 19 → **20** of 21,
`built-ins/Object/values` 16 → **18** of 20 — exactly the four tests named
`getter-removing-future-key.js` and `getter-making-future-key-nonenumerable.js`
in both directories — and 0 lost. The failures left in each are
`observable-operations.js` and, for `values`, `order-after-define-property.js`:
all three need `Proxy`.

## Verification

- `tests/suites/716-object-values-and-entries-ask-each-keys-descriptor.cpp`, 19
  assertions. With `src/js/BuiltinsObject.cpp` reverted it fails at line 39, the
  first `Object.entries` assertion, so it holds the fix.
- `make -j2 test`: all **731** engine suites passed; cross-origin suite 114
  checks, 0 failures.
- `make js-conformance`: 1153/1158 (99.6%), everyday probe 90/90.
- `make dom-conformance`: 678/678 (100.0%), everyday probe 68/68.
- `python3 tools/conformance/run_test262.py`: the runs above.
- `python3 tools/ci/check_suites.py`, `check_docs.py`, `check_numbers.py`,
  `check_rows.py`: clean.

## Still open

- `Object.fromEntries` — `evaluation-order.js` and `uses-define-semantics.js`
  — fails for its own reasons (the order of iterator steps, and `CreateDataProperty`
  where `Set` was used, which trips an `Object.prototype` setter) and is not
  this phase's.
- A `Proxy` receiver would let `[[GetOwnProperty]]` answer differently on two
  asks; with no `Proxy` in the engine that invariant cannot be tested here.
- The same snapshot-then-read shape should be checked in `for...in`, spread and
  `Object.getOwnPropertyDescriptors` before any of them is trusted; this phase
  measured only the two methods above.

## Files

`src/js/BuiltinsObject.cpp` (`enumerable_own_properties`, `Object.values`,
`Object.entries`), `src/js/DomCollectionBindings.cpp` (`DatasetState::computed_property`),
`tests/suites/716-object-values-and-entries-ask-each-keys-descriptor.cpp`,
`docs/tasks/716-object-values-and-entries-are-told-a-key-is-still-there.md`,
`docs/findings/716-the-key-list-was-a-snapshot-and-so-was-the-answer.md`,
`AGENTS.md`
