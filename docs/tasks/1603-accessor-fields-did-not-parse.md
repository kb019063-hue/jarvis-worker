# Accessor fields did not parse

**`accessor x;` in a class body was "Unexpected identifier".** The
parser read `accessor` as the field name and refused the real name that
followed, so an auto-accessor field — the proposal's
`accessor ClassElementName Initializer?` FieldDefinition — could not be
written at all. Two test262 files measured it, 29 December 2026 at the
pinned commit `2e58f87d8350` (graded set 15,667 of 15,686 before):
`language/{statements,expressions}/class/elements/syntax/valid/grammar-field-accessor`.

Fixed in Phase 1603 by desugaring in the parser: the modifier (no line
terminator before the name, as for `async`) becomes a private backing
field carrying the initializer plus a synthesized get/set pair over a
minted private name, at the element's own position — both evaluators
then see ordinary members (finding 1603). `accessor` remains an ordinary
name where nothing follows it (`accessor;`, `accessor = 5;`,
`accessor() {}`), and a line terminator after it ends a field of that
name by ASI. The graded set gained the pair and lost none
(15,667 → 15,669).
[phase](../phases/1603-accessor-fields-desugar-in-the-parser.md),
[finding](../findings/1603-desugaring-in-the-parser-serves-both-evaluators.md).

## Files

`src/js/JsParser.cpp` (the modifier, the refusals, the desugar),
`tests/suites/1603-accessor-fields-desugar-to-a-backing-field-and-pair.cpp`.

## Described in

The accessor-fields proposal's FieldDefinition production
(`accessor [no LineTerminator here] ClassElementName`); test262
`language/{statements,expressions}/class/elements/syntax/valid/grammar-field-accessor`
at the pinned commit.
