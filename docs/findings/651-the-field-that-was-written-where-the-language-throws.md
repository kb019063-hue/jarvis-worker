# Finding 651 — The field was written where the language throws, and the private name was written twice

**Severity:** two blind spots in the same eleven lines. A class that closed its
own receiver — `f = Object.freeze(this)` is the idiom, and a base class calling
`Object.preventExtensions(this)` in its constructor is the other — went on
taking fields where ECMA-262 throws, so a frozen object was silently changed
during construction. In the other direction, an object a constructor handed
back (`return o`) took a second copy of every private field and method of the
class on a second `new C(o)`, where the language throws a TypeError because
the brand is already there.

Both were found by running test262's `language/statements/class/elements`,
where the seven failures said "Expected a TypeError to be thrown but no
exception was thrown at all" — a phrase that names a missing throw and not a
missing value, which is what put the two together.

**A field is a `CreateDataProperty`, not an assignment.** §7.3.14 `DefineField`
step 9.b is `CreateDataPropertyOrThrow(receiver, fieldName, initValue)`, and
§10.1.9.2 refuses a new own property on an object that is not extensible. The
engine wrote fields with `JsValue::define_property`, a write into the property
table that asks nothing about the object's integrity level — that refusal
lives in `create_data_property` and in `set_property`, not there — so
`Object.freeze(this)` in a field initialiser left the receiver frozen and the
fields after it written anyway.

**A private name is not a property.** §7.3.14 `PrivateFieldAdd` and §7.3.16
`PrivateMethodAdd` look in `[[PrivateElements]]`, which is a table of brands
the engine keeps beside the property map, and their step 1 is that the name
must not be there. Neither asks whether the object is extensible. The engine
had no step 1: `define_private` wrote the entry whether or not one stood
there, so a receiver branded by one construction was branded again by the
next.

The two rules pull in opposite directions on the same receiver — the field a
subclass adds must be refused on a closed object, the private brand it carries
must not be — and the first patch written for this phase got that backwards,
refusing private fields on a non-extensible receiver where Node installs them.
What caught it was the smallest possible probe: the same class twice, once
with `#p;` and once with `#p = 1;`. `#p;` is a field with an `undefined`
value, not the absence of a field, and it must behave as its sibling does.

Verified on Node v22.22.3, 29 checks, both engines alike; **+6 test262 tests**
in the class-elements and Object directories and **+6 across the whole suite**,
none lost.
