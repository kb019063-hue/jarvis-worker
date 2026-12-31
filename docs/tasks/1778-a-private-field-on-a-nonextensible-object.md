# A private field on a non-extensible object is a `TypeError` in test262 and not in V8

**Still open.** Found by Phase 1778 while reading the seventeen remaining
failures of test262's default directories, two of which are this and neither of
which is the algorithm that phase mended.

`language/statements/class/elements/private-class-field-on-nonextensible-objects.js`
and its twin `language/statements/class/subclass/private-class-field-on-nonextensible-return-override.js`
construct a subclass whose base closes the object in its constructor:

```js
class NonExtensibleBase { constructor(seal) { if (seal) Object.preventExtensions(this); } }
class ClassWithPrivateField extends NonExtensibleBase {
  #val;
  constructor(seal) { super(seal); this.#val = 42; }
}
new ClassWithPrivateField(true);   // test262: a TypeError; Node v22.22.3: the object
```

**V8 does not throw.** Measured in Node v22.22.3 on 31 December 2026, and the
engine agrees with Node: `JsValue::define_private`
(`src/js/JsValue.cpp`) appends to `[[PrivateElements]]` and asks nothing about
`[[Extensible]]`, which is what §7.3.14 `PrivateFieldAdd` says to do — its
step 1 refuses only a *name* the object already carries. The corpus's feature
`nonextensible-applies-to-private` says otherwise, and the two files are
counted as failures because of it.

**What a phase here would decide, before writing code:** which witness wins.
The tree's rule is to measure against a reference implementation, and the
engine's private-slot design already names Node as the witness in a comment at
that function. Following test262 means a documented divergence from V8 on a
question V8 answers differently, and it should be a finding that says so — not
a quiet mend. It is also worth checking whether the two cases still fail at a
newer test262 pin, since the feature's name suggests the proposal decided this
once and might have decided it again.

## Files

`src/js/JsValue.cpp` (`define_private`, `define_private_accessor`),
`docs/findings/1778-the-traps-were-never-asked.md`

## Described in

ECMA-262 §7.3.14 (`PrivateFieldAdd`), §7.3.16 (`PrivateMethodAdd`); test262
commit `2e58f87d8350`; [phase 1512](../phases/1512-public-class-fields-are-defined-through-a-proxy.md),
which puts the class-fields work's public half on the proxy and leaves the
private slots to `[[PrivateElements]]`.

## Note

Both the field and the **method** cases are in the same two files: a private
method is a `[[PrivateElements]]` entry too, so a phase that mends one mends
the other, and one that does not must say why Node does not.
