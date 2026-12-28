# Phase 675 — a typed array's brand is its slot, not a tag on a prototype

Finding 675. §23.2.3.38 puts **one** accessor on `%TypedArray%.prototype`, and
its getter is TypedArrayName(this) — the receiver's own `[[TypedArrayName]]`,
and `undefined` for a receiver that is not a view. The engine instead wrote a
data property on each of the nine constructor prototypes:

    js_define_hidden(proto, "@@toStringTag", JsValue::make_string(name));

A hidden entry is writable and enumerable, and the string was the *prototype's*
name, so the tag became the brand and the slot was never consulted:

| expression | before | Node v22.22.3 |
| --- | --- | --- |
| `toString.call(Uint8Array.prototype)` | `[object Uint8Array]` | `[object Object]` |
| `Object.create(Uint8Array.prototype)[Symbol.toStringTag]` | `"Uint8Array"` | `undefined` |
| `new Uint8Array(1)[Symbol.toStringTag] = 'x'; toString.call(v)` | `[object x]` | `[object Uint8Array]` |
| `'use strict'; new Uint8Array(1)[Symbol.toStringTag] = 'x'` | silent | `TypeError` |
| `Object.getOwnPropertyDescriptor(Uint8Array.prototype, Symbol.toStringTag)` | a data property | `undefined` — the tag is on the shared prototype |

## What changed

`src/js/TypedArray.cpp`: the per-constructor data property is gone, and
`%TypedArray%.prototype` gains the accessor — getter `TypedArrayName(this)`,
no setter, non-enumerable, configurable — written the way
`Iterator.prototype`'s tag already was, named `get [Symbol.toStringTag]` so
that `Function.prototype.toString` and the getter's own `name` read as the
standard spells them.

`src/js/BuiltinsObject.cpp`, `object_tag`: §20.1.3.6 reaches the same answer
from the other side. For a typed array, step 15's `hasTag` is
`[[TypedArrayName]] is not undefined`, the `Get(O, @@toStringTag)` is skipped,
and step 16's `builtinTag` is TypedArrayName(O). With the accessor installed
the skipped Get would read the same slot anyway — *except* where a script has
replaced the accessor with a plain value, and then that value names the view,
as it does in Node. So the slot is asked where no tag answered, at the end,
and both the brand and the accessor read one table, `element_name`, through a
new `js_typed_array_name`.

The first attempt at `object_tag` put the slot *first* and lost test262's
`built-in-function-object`, which compares the source text of every built-in
getter it can find — the getter's name had to become the symbol key too. The
second attempt asked the slot first and the tag second, and a probe caught what
that broke: a plain value a script installs on `%TypedArray%.prototype` names
the view in Node, and the slot-first order ignored it.

## Verification

- The new suite, `tests/suites/675-a-typed-array-brand-comes-from-its-slot.cpp`,
  holds **15 checks** and **Node v22.22.3 answers all 15 alike**: the accessor
  and its attributes, its getter answering for a view and `undefined` for an
  object, a primitive, `null` and a constructor prototype, no constructor
  prototype carrying a tag of its own, every one of the nine kinds branding
  itself, a subclass keeping its constructor's name, a sloppy write ignored and
  a strict one throwing, a script's replacement of the accessor naming the view,
  the getter's `name`, a detached view keeping its brand, and `DataView` and
  `ArrayBuffer` keeping their own tags.
- test262, `built-ins/TypedArray`, measured on one tree with the change stashed
  and then applied: **697/1,453 → 709/1,453 (+12)**, none lost. The two
  `Symbol.toStringTag` directories go **3/18 → 15/18** and **0/2 → 1/2**;
  `built-ins/Object`, `built-ins/Function` and `language/statements/class` are
  unchanged at 3,327, 480 and 4,366.
- `make -j2 test`: **697/697** engine suites and **114/114** cross-origin
  checks. `make js-conformance`: **1,153/1,158** and **90/90** everyday
  probes. `make dom-conformance`: **678/678**. All three unchanged.

## What this is not

The tag is still a string key — `@@toStringTag` — rather than a symbol, which
is row 39's older problem: `get [Symbol.toStringTag]` is the name the engine
gives the getter, and the property it lives under is the string
`"@@toStringTag"`, so `"@@toStringTag" in Uint8Array.prototype` is the truth
here and is not the question a script asks. Typed arrays that need BigInt
(`BigInt64Array`, `BigUint64Array`) and the `$262` passthrough tests are the
rest of what fails in that directory.
