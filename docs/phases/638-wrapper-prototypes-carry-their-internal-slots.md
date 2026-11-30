# Phase 638 — the wrapper prototypes carry their internal slots

Finding 638. `Number.prototype`, `Boolean.prototype`, `String.prototype` and
`Symbol.prototype` are not plain objects in ECMA-262, and the engine created
them as though they were. Realm initialisation made all four with

    string_proto = make(object_proto);
    number_proto = make(object_proto);
    boolean_proto = make(object_proto);
    symbol_proto = make(object_proto);

— no `klass`, no `internal` slot. Every wrapper *instance* built by
`js_to_object` does get both (§20.1.3.7 and its siblings), which is why
`new Number(5)` always behaved; only the four prototypes were bare. Measured
on the previous engine against Node v22.22.3:

| expression | previous engine | Node |
| --- | --- | --- |
| `Number.prototype + 0` | `TypeError` | `0` |
| `Boolean.prototype + ''` | `TypeError` | `"false"` |
| `String.prototype + ''` | `TypeError` | `""` |
| `Number.prototype.valueOf()` | `TypeError` | `0` |
| `Number.prototype.toFixed(2)` | `TypeError` | `"0.00"` |
| `String.prototype.toString()` | `TypeError` | `""` |
| `Boolean.prototype.toString()` | `TypeError` | `"false"` |
| `String.prototype.length` | `undefined` | `0` |
| `String.prototype.charAt(0)` | `TypeError` | `""` |
| `Object.prototype.toString.call(Number.prototype)` | `[object Object]` | `[object Number]` |
| … `Boolean`, `String`, `Symbol` | `[object Object]` | `[object Boolean\|String\|Symbol]` |
| `JSON.stringify(Number.prototype)` | `{}` | `0` |

The cause of every row is the one missing slot. `js_wrapped_primitive`
(`src/js/JsOps.cpp:446`) is the single place a wrapper's internal value is
read, and it finds it by class:

    switch (value.object_val->klass) {
        case ObjectClass::String:
        case ObjectClass::Number:
        case ObjectClass::Boolean:
        case ObjectClass::Symbol:
            return static_cast<const JsValue*>(value.object_val->internal.get());
        default:
            return nullptr;         // and the caller throws a TypeError
    }

A prototype with `klass == Plain` and `internal == nullptr` therefore made
every caller throw: `this_number` (`BuiltinsNumber.cpp:20`), `this_string_value`
(`BuiltinsString.cpp:1528`) and the Boolean accessors — four of the twelve rows
— and the brand table answered `[object Object]`, because it switches on
`cell->klass` too (`BuiltinsObject.cpp:1067`).

## What changed

`src/js/JsOps.cpp`, at the four lines the realm builds the prototypes with:

- `number_proto` gets `ObjectClass::Number` and a `[[NumberData]]` of `+0`
  (§20.1.3.7: "an ordinary object that has a [[NumberData]] internal slot
  whose value is +0") — `+0`, not `0`, so a caller can tell it from `-0`;
- `boolean_proto` gets `ObjectClass::Boolean` and `[[BooleanData]]` `false`
  (§20.3.3);
- `string_proto` gets `ObjectClass::String` and `[[StringData]]` `""`, plus
  the own `length` property every String object has (§22.1.3): value `0`,
  non-writable, non-enumerable, non-configurable. `length` is the one
  character-derived property a String object stores; the indices are computed
  from the slot by `JsValue::own_keys`, so they follow from the slot and
  there is nothing to add for them — and since the slot is `""` there are
  none, which is why `String.prototype[0]` is `undefined` and `0 in
  String.prototype` is `false`;
- `symbol_proto` gets `ObjectClass::Symbol` and **no** slot, which is
  §20.5.1.2 exactly: `Symbol.prototype` "is not a Symbol value, and does not
  have a [[SymbolData]] internal slot". It also gains
  `Symbol.toStringTag` = `"Symbol"`, non-writable, non-enumerable,
  configurable, per that section's table — without it the brand would need a
  fourth case in the brand switch, and the tag is what the standard uses.

The `symbol_proto` brand needed the tag because `js_primitive_class` reads
the class switch, and there is no `ObjectClass::Symbol` case there. Adding one
would have been a change to a table that `Symbol` values never reach
(`Object.prototype.toString.call(Symbol())` answers `[object Symbol]` from
the primitive path already).

Nothing else changed. In particular `js_to_object`, the wrapper constructors,
and each wrapper's `valueOf`/`toString` are untouched: they all read through
`js_wrapped_primitive` and the slot, so filling the slot in at creation fixed
every caller at once rather than adding a special case to each.

## Verification

- The new suite, `tests/suites/638-wrapper-prototypes-carry-their-internal-slots.cpp`,
  holds **62 checks**, and **Node v22.22.3 answers all 62 alike**. It covers
  the brand of all four prototypes, the `+`/`Number()`/`String()`/`Boolean()`
  conversions, the methods the slot feeds (`valueOf`, `toString`, `toFixed`,
  `charAt`, `toUpperCase`), `String.prototype.length` and its descriptor,
  the absence of index properties on `String.prototype` (both `[0]` and
  `Object.getOwnPropertyNames`), `Symbol.prototype`'s throwing `valueOf` and
  `toString` and its tag's descriptor, own-key order, `JSON.stringify` of each
  prototype, the prototype chains and constructor links, and the neighbouring
  prototypes that must *not* change: `Date.prototype` and `RegExp.prototype`
  stay `[object Object]`, `Array.prototype` stays an array of length 0.
  Every expectation in it was taken from Node.
- test262, `built-ins/Boolean built-ins/Number built-ins/String`, measured
  both ways: **1,536/1,614 → 1,593/1,614 (+57)**, 21 failures left, all of
  them BigInt literals (16) or the `$262` harness object (5) — neither is a
  wrapper-prototype defect, and both are named gaps in `AGENTS.md` already.
  The two `S9.3.1_A2/A3` failures are `Number("…")` of exotic white space.
- test262, `built-ins/Object built-ins/Date built-ins/RegExp built-ins/Array
  built-ins/JSON built-ins/Symbol` — the suites that read the class of an
  object and that a mis-set `klass` would damage — measured both ways:
  **8,921/9,247 → 8,922/9,247**, one gained and none lost.
- `make -j2 test`: **656/656** engine suites and **114/114** cross-origin
  checks.
- `make js-conformance`: **1,153/1,158** and **90/90** everyday probes,
  unchanged; `make dom-conformance`: **678/678**, unchanged. `check_docs.py`,
  `check_numbers.py` and `check_suites.py` are clean.

## What this is not

`Symbol.prototype` earns its brand from the tag, not from a class, and that is
what Node does too: with the tag deleted, both engines answer `[object
Object]` for `Symbol.prototype`, and `Number.prototype` keeps `[object
Number]` from its class either way. The one measured difference is a step
further into that same destructive script — `Object.prototype.toString.call
(Symbol())` is `[object Object]` in Node, because the primitive's lookup goes
through the now-tagless prototype, and `[object Symbol]` here, from the
primitive path. Only a script that first deletes the tag can see it, so it is
recorded rather than changed. Nor is this BigInt or `$262`, which between
them are the whole of what is left failing in these four directories.
