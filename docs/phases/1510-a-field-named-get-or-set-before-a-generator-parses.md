# A field named `get` or `set` before a generator parses, by ASI

**Phase 1510, finding 1510.** The class-element parser decided whether
`get`/`set` was an accessor modifier by looking at one token: not `(`, `=`,
`;` or `}` (`can_follow_modifier` in `JsParser::parse_class`,
`src/js/JsParser.cpp`). A generator's `*` passes that test, so

```js
class A {
  get
  *a() {}
}
```

was read as a getter named... the parser reached for a property name at `*`
and reported "Unexpected token '*'". The grammar gives the source a
different reading: `get` cannot be a MethodDefinition here because no
ClassElementName follows it, so it is a FieldDefinition, the line break
inserts the semicolon that ends the field, and `*a() {}` is the next element
— a generator method. The `static` spelling splits the same way, leaving
`*a` an instance method while the field `get` is static.

## What changed

One condition at the modifier site: `get`/`set` is taken as a modifier only
when the following token is not `*` either. Everything downstream was
already right — the field branch ends the element through
`consume_semicolon`, which accepts a line terminator, so the newline shape
parses as field-then-generator, and the one-line shape (`get *a() {}`) still
fails there for want of a terminator, matching Node v22.22.3. The shared
`can_follow_modifier` is deliberately not widened with `*`: it also guards
`static` and `async`, where a following `*` is a genuine generator modifier
(`static *a() {}`, `async *a() {}`) and must stay one.

Measured on base `7ecdc91` at the pinned test262 commit `2e58f87d8350`: the
graded set went 15,639 → 15,641 of 15,686, the two gained tests being the
`grammar-field-named-{get,set}-followed-by-generator-asi` pair, none lost.
A nine-shape probe (getter, setter pair, method named `get`, initialised
`get` field, generator named `get`, the ASI shapes, the one-line rejection)
answers identically in this engine and in Node.

## Verification

`tests/suites/1510-a-class-field-may-be-named-get-or-set-before-a-generator.cpp`
holds both test262 shapes with their own assertions (field on the instance,
generator on the prototype; static field on the class), the installed
field's value, the same-line SyntaxError, and the neighbouring shapes that
must not move.

## Out of scope

The `accessor` auto-accessor field (`grammar-field-accessor`, two tests)
needs field machinery in `src/js/JsEval.cpp`, which an open pull request
holds; it is a separate phase. The decorator-syntax valid tests (19) need
the decorator grammar and evaluation, also separate.
