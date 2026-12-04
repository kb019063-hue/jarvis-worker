# `Object.fromEntries`: an entry is read in order, and its pair is defined

**Phase 740, finding 740.** On `f29b3d4`, `built-ins/Object/fromEntries` of
test262 passed **23 of 25**. The two that failed were one line of
`src/js/BuiltinsObject.cpp`:

```cpp
result.set_property(js_to_property_key(entry.get_property("0")),
                    entry.get_property("1"));
```

The line looks like the standard and is not, in three ways that compound.

## 1. `[[Set]]` where the standard says `[[DefineOwnProperty]]`

§24.1.1.2 steps 4–6 make the adder `CreateDataPropertyOnObject`, whose step 2
is `CreateDataProperty` — a **new own data property**. `JsValue::set_property`
is `[[Set]]`, which walks the prototype chain first, so a page that had put a
setter on `Object.prototype` had it run by `Object.fromEntries`:

```
Object.defineProperty(Object.prototype, 'property', { set() { throw new Error('should not trigger setter'); } });
Object.fromEntries([['property', 'value']]);   // engine: Uncaught Error
```

test262's `uses-define-semantics.js` is exactly that test. The engine already
had the right helper two hundred lines above — `js_create_data_property`,
which `Object.defineProperty` and the array-index path go through.

## 2. The entry's fields are read from the right

`Get(nextItem, "0")` and `Get(nextItem, "1")` are two statements in §7.3.14
step 3, and written as one C++ argument list they are evaluated in the ABI's
order, which is right to left. On `f29b3d4` the effects were

```
next 0, get '1', get '0', toString
```

and the test's expectation is

```
next 0, get '0', get '1', toString
```

`get_property` runs a script-visible getter, so this is not an internal detail:
an entry whose `'0'` getter depends on `'1'` having been read behaves
differently in this engine than in every other.

## 3. `ToPropertyKey` before the value

Even read left to right, one conversion was still early. The adder is called
with the **value** of `"0"`; `ToPropertyKey` is the adder's own first step:

```
§7.3.14 step 3.f  Let status be Completion(Call(adder, obj, « k, v »)).
CreateDataPropertyOnObject step 1  Let key be ? ToPropertyKey(P.[[Key]]).
```

so the conversion's effects come **after** `"1"` has been read, not between
the two reads. With the reads in order and the conversion hoisted, the effects
read `get '0', get '1', toString` — still not the recorded list. The fix is
three statements whose order is the specification's:

```cpp
const JsValue key = entry.get_property("0");
const JsValue value = entry.get_property("1");
(void)js_create_data_property(result, js_to_property_key(key), value);
```

## What was not wrong, and was checked

- `new Map(iterable)` and `new WeakMap(iterable)` read `'0'` before `'1'`
  already, because they keep the two reads as separate statements
  (`BuiltinsCollections.cpp`). Both were run and both are in order.
- A symbol key still stays a symbol: `js_to_property_key` is what turns it
  into the engine's key for it, which `define_property` turns back.
- The own property written is `writable`, `enumerable`, `configurable` — what
  `CreateDataProperty` asks for, and what `set_property` happened to give too.

## How it was verified

```
python3 tools/conformance/run_test262.py --suite build/test262/t262 built-ins/Object/fromEntries
  litebird   25 pass (100.0%)     # 23 before the change

python3 tools/conformance/run_test262.py --suite build/test262/t262 built-ins language annexB
  litebird   37829 pass (78.9%)   # 37,819 on 3 December at Phase 722

make test
  All 759 engine test suites passed successfully!
```

The whole suite is ten more than the previous figure and nothing fewer: the
two cases above, and eight that phases landing on `main` after #732 fixed.
Two of the other three figures are the same, and were run to be sure:
js-conformance 1153/1158 and dom-conformance 678/678 (and the everyday probe
90/90).

`tests/suites/740-fromentries-define-semantics-and-entry-order.cpp` holds the
five statements of the standard this is about: the order of the effects, that
`Object.prototype` is never consulted, that `ToPropertyKey` is asked once and
a symbol key stays one, that a later entry replaces an earlier one, and that a
non-object entry is still a `TypeError`. Every expectation was produced by
running the same statement in Node v22.22.3 first.

The corpus figures that must not move did not: js-conformance 1153/1158,
dom-conformance 678/678, the everyday probe 90/90, and `built-ins/Object`
3332/3411 either side of the change.

## What is still open

`Object.fromEntries` is complete now. The family it came from is not:
`Object.keys` still fails five test262 cases that need `Proxy` (row 41 of the
task table), and `%TypedArray%`-shaped entry reads were not audited. Nothing
in this phase found a new task.
