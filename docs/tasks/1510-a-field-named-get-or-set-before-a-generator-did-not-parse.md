# A field named `get` or `set` before a generator did not parse

**`class A { get\n*a() {} }` was a SyntaxError ("Unexpected token '*'").**
`get` and `set` open an accessor definition only when a ClassElementName
follows them (§15.7.14, MethodDefinition); `*` cannot start one, so the
grammar reads a FieldDefinition named `get`, ended by automatic semicolon
insertion at the line break, and then a GeneratorMethod `a` as the next
element. The parser instead tested only that the token after `get` was not
`(`, `=`, `;` or `}`, consumed `get` as a getter modifier, and failed on the
`*` where the property name should be.

Two test262 grammar tests measured it, 27 December 2026 at the pinned commit
`2e58f87d8350` (graded set 15,639 of 15,686 before):
`grammar-field-named-get-followed-by-generator-asi` and its `set` twin in
`language/statements/class/elements/syntax/valid/`, covering both the
instance field and the `static` spelling (where the generator is an ordinary
instance method of the next element).

Fixed in Phase 1510 by one lookahead condition in `JsParser::parse_class`
(`src/js/JsParser.cpp`, touched by no open pull request): `get`/`set`
followed by `*` is the field name. The graded set gained the two tests and
lost none (15,639 → 15,641); on one line the text remains a SyntaxError, as
in Node, because no line terminator ends the field.
[phase](../phases/1510-a-field-named-get-or-set-before-a-generator-parses.md),
[finding](../findings/1510-get-was-an-accessor-modifier-unless-a-name-followed.md).

## Files

`src/js/JsParser.cpp` (the modifier lookahead in `parse_class`),
`tests/suites/1510-a-class-field-may-be-named-get-or-set-before-a-generator.cpp`.

## Described in

ECMA-262 §15.7.14 (ClassElement, MethodDefinition, FieldDefinition) and the
ASI rules of §12.9; test262
`language/statements/class/elements/syntax/valid/grammar-field-named-{get,set}-followed-by-generator-asi`
at the pinned commit.

**Struck in the table.** The row is struck through in `AGENTS.md` on 28 December
2026 (#1562), when the file had room under its budget again: nothing is left. Phase 1510 added the lookahead so `get`/`set` followed by `*`
is the field name, and the two grammar cases the file names pass.
