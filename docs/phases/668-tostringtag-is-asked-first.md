# Phase 668 — `Object.prototype.toString` asks the tag first

Finding 668. §20.1.3.6 `Object.prototype.toString` answers two receivers by
type — `null` is `"[object Null]"`, `undefined` is `"[object Undefined]"`, and
neither has a property to ask — and then, for **every** other receiver, reads
`@@toStringTag` and uses it when it is a String. The built-in brands are the
fallback for what the tag did not name.

The engine answered a primitive's own type before it asked anything:

    switch (value.type) {
        case JsType::Boolean: return "Boolean";
        case JsType::Number:  return "Number";
        case JsType::String:  return "String";
        case JsType::Symbol:  return "Symbol";
        …

so a tag on the prototype a primitive inherits from was never reached. A
Symbol is the sharpest case, because §20.5.1.2 puts its brand on
`Symbol.prototype` as `@@toStringTag` and there is no `[[SymbolTag]]` in
§20.1.3.6 at all: deleting the tag must change the answer, and here it
changed nothing.

| expression | before | Node v22.22.3 |
| --- | --- | --- |
| `Boolean.prototype[Symbol.toStringTag]='test262'; toString.call(true)` | `[object Boolean]` | `[object test262]` |
| the same for `Number.prototype` and `0` | `[object Number]` | `[object test262]` |
| the same for `String.prototype` and `''` | `[object String]` | `[object test262]` |
| `delete Symbol.prototype[Symbol.toStringTag]; toString.call(Symbol())` | `[object Symbol]` | `[object Object]` |

Three class brands went with it. A `Map`, a `Set` and a `Promise` are named by
their `@@toStringTag` and by nothing else (§24.1.3.6, §24.2.3.5, §25.6.5.4) —
§20.1.3.6's step 15 has cases for an Array, an Error, an Arguments object, a
Date, a RegExp and the three wrappers, and none for these — so the class
switch's `Map`/`Set`/`WeakMap`/`WeakSet`/`Promise`/`Generator` cases answered
even after a script deleted the tag:

| expression | before | Node v22.22.3 |
| --- | --- | --- |
| `delete Map.prototype[Symbol.toStringTag]; toString.call(new Map())` | `[object Map]` | `[object Object]` |
| the same for `Set`, `WeakMap`, `WeakSet` | `[object Set]`… | `[object Object]` |
| `delete Promise.prototype[Symbol.toStringTag]; toString.call(Promise.resolve())` | `[object Promise]` | `[object Object]` |

## What changed

`src/js/BuiltinsObject.cpp`, `object_tag` only — it is the one caller of the
whole `@@toStringTag` question, and `Object.prototype.toString` is its one
caller. `null` and `undefined` answer first, then the tag is read with an
ordinary `[[Get]]` for every receiver, primitives included, so a getter runs,
an inherited tag is found and a getter that throws propagates. The primitive
brands and `"Function"` follow where no tag answered. `"Symbol"` is gone from
the class switch, since the tag is the whole of that brand, and so are the
collection, Promise and Generator cases.

Three related things were measured and **deliberately left alone**, because
they are what Node v22.22.3 does and this phase is about the order of the
question, not the shape of the answers:

- `Map.prototype[Symbol.toStringTag]` and its siblings are data properties
  here, and so they are in Node 22 — the accessor form is a later revision of
  those sections, and test262's snapshot still asserts the value.
- `%TypedArray%.prototype` carries an own tag here where Node 22 has none, and
  a typed-array *instance* brands itself from its internal slot rather than
  from the tag. That is a different defect — a slot beneath a property table —
  and the suite says so instead of asserting either answer.
- An `arguments` object, an Array, an Error, a Date and a RegExp still answer
  from the class switch, which is §20.1.3.6's own list; all five were
  measured on both engines and agree.

## Verification

- The new suite, `tests/suites/668-tostringtag-is-asked-first.cpp`, holds
  **25 checks** and **Node v22.22.3 answers all 25 alike**: the two type
  answers, an own tag, an inherited tag, a getter tag and one that throws, a
  non-string tag ignored, a boxed String not unwrapped, a tag over an array
  brand, an `arguments` object, the three wrapper prototypes' tags reaching
  their primitives, a Symbol with and without its tag, a Map with and without
  its, the collection tags' values and attributes, and the function kinds —
  plain, class, generator function, async function, generator object, and a
  function with a tag of its own.
- test262, `built-ins/Object/prototype/toString built-ins/Symbol`, measured on
  one tree with the change stashed and then applied: **100/139 → 108/139
  (+8)**, none lost. The 31 that remain are `Proxy` (9), BigInt (3) and
  defects this phase does not touch.
- test262, every directory: **15,408/15,686 → 15,416/15,686 (+8)**, none lost.
- `make -j2 test`: **683/683** engine suites and **114/114** cross-origin
  checks. `make js-conformance`: **1,153/1,158** and **90/90** everyday
  probes. `make dom-conformance`: **678/678**. All three unchanged.

## What this is not

The tag is still a string key — `@@toStringTag` — rather than a symbol, which
is the iterator row's older problem and the reason
`"@@toStringTag" in {}` is not the question a script asks. That row, BigInt
and `Proxy` are where the rest of this directory's failures live.
