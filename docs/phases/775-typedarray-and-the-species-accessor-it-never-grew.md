# `%TypedArray%` and the species accessor it never grew

**Phase 775, finding 775.** ECMA-262 §23.2.2.3 is one sentence long:

> **get %TypedArray% [ @@species ]**
> 1. Return the **this** value.

Array has it (§23.1.2.5), Map and Set have it (§24.1.2.7, §24.2.2.7), Promise
has it, RegExp has it. `%TypedArray%` did not: in this engine

```
Object.getOwnPropertyDescriptor(Object.getPrototypeOf(Int8Array), Symbol.species)
// Node: an accessor   engine: undefined
```

and the visible consequence was on every concrete constructor, because a
typed-array constructor inherits from `%TypedArray%`:

```
Int8Array[Symbol.species]   // Node: Int8Array   engine: undefined
[1,2,3][Symbol.species]     // Node: Array      engine: Array   (this one was right)
```

`Symbol.species` is what §7.3.20 SpeciesConstructor reads when a built-in has
to make "a new object of the same kind" as its receiver, and its first branch
is `C[Symbol.species]`. With `undefined` there, that branch cannot be taken by
any caller handed a typed-array constructor, and four test262 cases in
`built-ins/TypedArray/Symbol.species` fail on the absence alone — `length.js`,
`name.js`, `prop-desc.js` and `result.js`, the last of which asks for the one
thing §23.2.2.3 says the getter does: `getter.call(value)` must be `value`.

The fix is the accessor Array already uses, installed on the abstract class
where the spec puts it:

```cpp
// src/js/TypedArray.cpp, beside the constructor it belongs to
JsValue species_getter = js_make_native("get [Symbol.species]", 0, [](Args) {
    return JsValue::current_this();
});
species_getter.function_cell()->not_constructor = true;
constructor.define_accessor(kSymbolSpeciesKey, species_getter,
                            JsValue::make_undefined(), PropertyMap::Configurable);
```

Two things it does **not** do, and the phase's code comments say so rather than
leaving a reader to assume otherwise:

- It does not change any typed-array method. §23.2.3's iterating methods
  (`map`, `filter`, `subarray`, …) have no species step at all: they build
  their result with the receiver's own prototype, which is why
  `class Sub extends Uint8Array { }` already got a `Sub` back from
  `Sub.prototype.map` before this phase. The comment in `TypedArray.cpp` that
  used to say "there is no `Symbol.species` in the engine yet" is now false and
  was rewritten; the receiver's-prototype behaviour it described is not a
  stand-in for a missing species lookup, it is what the standard says.

  Checking that claim rather than asserting it turned up that it is not quite
  true, in both directions. On `class Sub extends Uint8Array {}`, this engine
  and Node v22.22.3 disagree about four methods, and none of them is about
  species:

  | method | Node | engine | what §23.2.3 says |
  | :--- | :---: | :---: | :--- |
  | `slice` | `Sub` | `Uint8Array` | the receiver's prototype |
  | `toSorted`, `toReversed`, `with` | `Uint8Array` | `Sub` | `%TypedArray%`'s intrinsic for the element type |

  All four behaviours are older than this phase — the same on Phase 767's
  binary — and both are rows of their own rather than fixes in passing here.
  `map`, `filter` and `subarray` agree with Node.
- It does not repair the one duplicated intrinsic it sits next to. See finding
  775: `Object.getPrototypeOf(Int8Array).prototype ===
  Object.getPrototypeOf(Int8Array.prototype)` is true, but the second object's
  own `constructor` is a **different** function object on the same property
  table, so `Object.getPrototypeOf(Int8Array) !==
  Object.getPrototypeOf(Int8Array.prototype).constructor` where Node says they
  are the same object. That is older than this phase and is a row of its own;
  both functions carry the new accessor, so nothing here depends on the
  duplicate.

## How it was verified

```
python3 tools/conformance/run_test262.py --binary build/litebird built-ins/TypedArray/Symbol.species
  litebird   4 pass (100.0%)          # 0 of 4 before
python3 tools/conformance/run_test262.py --binary build/litebird built-ins/TypedArray
  litebird   713 pass (49.1%)         # 709 of 1,453 before; the 740 left are BigInt, $262 and the rest
python3 tools/conformance/run_js_conformance.py
  JS conformance, full corpus: 1154/1158 (99.7%)   # unchanged
python3 tools/conformance/run_dom_conformance.py
  DOM conformance, full corpus: 678/678 (100.0%)   # unchanged
make test
  All 784 engine test suites passed successfully!
python3 tools/conformance/run_test262.py --binary build/litebird built-ins language annexB
  litebird   37880 pass (79.0%)   # after merging main (#772's four super-delete cases are 4 of the 8)
```

The whole-suite delta was taken as a per-test diff, which is why the phase
claims four and not eight: against the 37,872 the merged tree measured before
this change, the eight passes are the four `Symbol.species` cases and main's
four `language/expressions/delete` cases from #772, with nothing lost. The
ledger stores 37,880 because that is what the tree now reaches.

The whole-suite figure, and the corpus check, are in the ledger note and in
finding 775; they are the part of this phase that needed a baseline diff rather
than an assertion.

`tests/suites/775-typedarray-symbol-species.cpp` asserts the accessor's six
required properties (an accessor with `get` a function and `set` undefined,
`enumerable: false`, `configurable: true`), the getter's own `name` and
`length` and their attributes, that the getter returns its receiver and has no
`[[Construct]]`, that every concrete constructor inherits species as itself,
that a species-less subclass is its own species, and — beside them — that
`%TypedArray%` is still not a global, still refuses construction, and that a
view still reports its own constructor. Every expectation was produced in Node
v22.22.3 first.

## What is still open

`built-ins/TypedArray` is 713 of 1,453, and that fraction is a BigInt
denominator as much as a conformance one: 278 of the remaining 740 name
`BigInt64Array`, 20 + 16 + 15 more use BigInt literals, and 53 need the `$262`
harness object. The real remainder is led by `prototype/set` (71 of 110),
`slice`, `filter`, `map` and `subarray`, and by `from`'s iterator-error
propagation — the next tractable cluster, untouched here.
