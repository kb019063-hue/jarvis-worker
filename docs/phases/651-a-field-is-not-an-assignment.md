# Phase 651 — a field is not an assignment, and a private name is not a property

Finding 651. Two rules of the same paragraph were missing from the code that
initialises a class's fields, and they pull in opposite directions, which is
why one measurement found both.

## A field on a closed object

§7.3.14 `DefineField` step 9.b is not `[[Set]]`. For a public field it is
`CreateDataPropertyOrThrow(receiver, fieldName, initValue)`: a *new* own
property with the default attributes, and a TypeError when the receiver
refuses it (§10.1.9.2). The engine wrote every field with
`JsValue::define_property`, which writes the table entry for a frozen object
exactly as it writes one for a fresh object — the refusal lives in
`create_data_property` and in `set_property`, not in `define_property` — so
the throw the specification names was simply absent:

| case | before | Node |
| --- | --- | --- |
| `class T { f = Object.freeze(this); g = 1; }` | `g` set silently | `TypeError` |
| `class B { constructor() { Object.preventExtensions(this); } } class D extends B { g = 1; }` | `g` set silently | `TypeError` |
| `class T { f = Object.seal(this); g = 1; }` | `g` set silently | `TypeError` |

`initialize_fields` (`src/js/JsEval.cpp`) now writes a public field with
`create_data_property` and throws where it answers false. That helper is
`CreateDataProperty` itself, and it also needed the rule for an own property
already in front of it: a writable property takes the value, a non-writable
one, a frozen one and an accessor all refuse, per §10.1.9.1 step 1.a.ii —
before this it refused by `extensible` alone, which made a writable own
property on a non-extensible object refuse a write the language allows.

## A private name on a closed object

§7.3.14 `PrivateFieldAdd` and §7.3.16 `PrivateMethodAdd` look in the object's
`[[PrivateElements]]`, not in its property table. Their step 1 is *the name
must not be there*; neither asks whether the object is extensible, and neither
should — a base class that closed the object in its constructor leaves the
subclass's `#field` perfectly installable, and Node installs it. What they
refuse is a name the object already carries: a parent constructor that returns
an object of its own (`return o`) gives the class a receiver to brand, and a
second `new C(o)` with the same `o` is a TypeError, not a second brand.

The engine had no step 1 at all, so the second construction overwrote the
slot:

| case | before | Node |
| --- | --- | --- |
| `new C(o)` twice with a private field | second succeeds | `TypeError` |
| `new C(o)` twice with a private method | second succeeds | `TypeError` |
| `new C(o)` twice with a private getter | second succeeds | `TypeError` |

`JsValue::define_private` and `define_private_accessor` now refuse a name the
receiver already holds. A getter and a setter of one name are one member
written in two halves, so the pairing call passes `reinstall` and is not a
second declaration; a static private method or accessor is installed on the
constructor the engine has just made, and passes it for the same reason.

The first attempt at this half got the rule from the wrong paragraph: it was
written as "a field refuses a non-extensible receiver", which is the *public*
field's rule, and it threw where Node installs. The probe that caught it was
the same class with and without an initialiser — `#p;` and `#p = 1;` alike,
because `#p;` is a field with an `undefined` value and not the absence of one.

## Verification

- The new suite, `tests/suites/651-class-fields-on-closed-objects.cpp`, holds
  **29 checks** and **Node v22.22.3 answers all 29 alike**: the three public
  field refusals above, the field's default attributes, that a field runs no
  inherited setter and shadows an inherited non-writable property, that a
  private field and method still install on a closed and on a frozen object,
  the three double-construction refusals, a getter paired with its setter in
  either order, static private members, an inherited private name staying its
  own brand, and the `Object.assign`/spread behaviour of the same helpers so
  that a fix there is measured and not assumed.
- test262, `language/statements/class/elements built-ins/Object
  built-ins/Reflect`, measured on one tree with the change stashed and then
  applied: **5,027/5,149 → 5,033/5,149 (+6)**, none lost.
- test262, every directory: **15,402/15,686 → 15,408/15,686 (+6)**, none lost.
- `make -j2 test`: **666/666** engine suites and **114/114** cross-origin
  checks. `make js-conformance`: **1,153/1,158** and **90/90** everyday
  probes. `make dom-conformance`: **678/678**. All three unchanged.

## What this is not

The six tests test262 still fails in these directories are BigInt, `Proxy`,
`$262` and the class-field *decorator* grammar, none of which this phase
touches. A field's initialiser that reads or writes its own name — `a = (this.a = 5, 1)`
and `#p = 1; q = (this.#p = 9)` — was measured on both engines and already
agreed: a field's slot is installed before its own initialiser runs, so the
write finds it.
