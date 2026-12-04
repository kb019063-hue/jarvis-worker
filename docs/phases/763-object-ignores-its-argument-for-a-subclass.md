# `Object` ignores its argument when something else is being made

**Phase 763, finding 763.** §20.1.1.1, `Object ( [ value ] )`:

```
1. If NewTarget is neither undefined nor the active function, then
   a. Return ? OrdinaryCreateFromConstructor(NewTarget, "%ObjectPrototype%").
2. If value is either undefined or null, return OrdinaryObjectCreate(%Object.prototype%).
3. Return ! ToObject(value).
```

Step 1 is a **return**. When `Object` runs because a subclass (or a
`Reflect.construct` naming another NewTarget) is what is being made, the
argument is not read, not coerced, and its own properties are not copied.
The engine's constructor was one expression and answered step 3 every time:

```cpp
JsValue object_ctor = js_make_native("Object", 1, [](Args args) {
    const JsValue& value = js_arg(args, 0);
    if (value.is_nullish()) return JsValue::make_object();
    return js_to_object(value);     // Object("a") is a String object
});
```

so a subclass of `Object` inherited its argument's own properties:

```
class O extends Object {}
new O({a: 1}).a                          // Node undefined, engine 1
Reflect.construct(Object, [{b: 2}], O).b // Node undefined, engine 2
```

The damage is not the copied value itself but its *shape*: a subclass of
`Object` is usually a wrapper with its own idea of what its fields are, and
every own property of whatever was passed to `super(...)` appeared on it as if
the subclass had set it. `Object.getOwnPropertyNames` on such an instance
listed the argument's keys; after this phase it lists the subclass's own.

## The two questions, and why one of them is not enough

The obvious fix — `if (JsValue::current_new_target()) return JsValue::make_object();` —
is right for the subclass but wrong for `Object(x)`, which also has no
NewTarget because no object is made at all:

```
Object({x: 1}).x     // 1 — step 3, `x` itself is the answer
new Object({y: 2}).y // 2 — NewTarget is Object, so step 1 does not apply
```

`current_new_target()` answers "a function other than this native is what
`new` named", which covers the subclass and `Reflect.construct`. What it does
not cover is the difference between *called* and *constructed* when the
function is `Object` itself; `current_is_construct()` does, and the
constructor asks both. The three paths are then:

| call | NewTarget | object made | answer |
| :--- | :--- | :--- | :--- |
| `new O(x)` | `O` | yes, prototype `O.prototype` | empty, step 1 |
| `Reflect.construct(Object, [x], F)` | `F` | yes, prototype `F.prototype` | empty, step 1; `F`'s body is not run |
| `new Object(x)` | `Object` | yes | `x`'s own properties, step 3 |
| `Object(x)` | none | no | `x` itself, step 3 |

## How it was verified

```
python3 tools/conformance/run_test262.py --suite build/test262/t262 built-ins/Object
  litebird   3334 pass (97.7%)     # 3333 before the change
python3 tools/conformance/run_js_conformance.py
  JS conformance, full corpus: 1154/1158 (99.7%)   # same on main's tree, run side by side
python3 tools/conformance/run_dom_conformance.py
  DOM conformance, full corpus: 678/678 (100.0%)
python3 tools/conformance/run_test262.py --suite build/test262/t262 built-ins language annexB
  litebird   37830 pass (78.9%)    # 37,829 on main's tree; the one case above
make test
  All 766 engine test suites passed successfully!
```

`tests/suites/763-object-ignores-its-argument-for-a-subclass.cpp` holds the
seven shapes: the two failures, the two that must keep the argument, a
NewTarget that is not this constructor at all, the argument-less subclass,
and a symbol argument (wrapped on step 3, never reached on step 1). Every
expected string was produced by Node v22.22.3 first, and one of them was
wrong on the first try — `join()` prints `undefined` as an empty string, so
the answer is `,,0,0,true,true` and not `undefined,undefined,...`.

The whole of test262 `built-ins/Object` was triaged in this phase, and it is
the reason the task was this one:

| cause | failures |
| :--- | ---: |
| `Proxy` does not exist | 58 |
| `BigInt` literals do not exist | 12 |
| resizable `ArrayBuffer` semantics (`defineProperty`, `freeze`) | 2 |
| `$262`, `WeakRef`, `FinalizationRegistry`, `SharedArrayBuffer`, `BigUint64Array` | 5 |
| **this phase** | **1** |

## What is still open

The 76 others are unchanged and each needs a feature, not a fix. `Proxy` alone
is 58 of the 78 and is the largest gap in the language this engine has; it is
not a phase's work and no row of the task table claims it yet. The two
resizable-`ArrayBuffer` cases belong to the typed-array family: the first
wants a converted key re-checked against a view's length after the conversion
ran script, the second wants `Object.freeze` on a resizable-backed view to
throw rather than succeed on a snapshot.
