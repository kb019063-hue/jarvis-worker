# Accessor fields parse and desugar in the parser

**Phase 1603, finding 1603.** `accessor x;` in a class body was a
SyntaxError ("Unexpected identifier"): the parser took `accessor` for
the field name and refused the name after it. The two valid-syntax
`grammar-field-accessor` files in test262's class directories failed
there. This change accepts the modifier and gives the element its
proposal semantics by desugaring in `parse_class`
(`src/js/JsParser.cpp` only):

- `accessor` is consumed as a modifier only when a ClassElementName can
  follow it with no line terminator between (the FieldDefinition
  production's `[no LineTerminator here]`, the same guard `async`
  uses). Otherwise `accessor` remains an ordinary field or method name.
- The element becomes three ordinary members at its own position: a
  private backing field under a minted name (`#\x01accessor<n>`, a
  spelling no source identifier can produce), carrying the initializer
  expression the field tail already parsed; and synthesized `get`/`set`
  members whose bodies read and write `this.<backing>`. `static` moves
  to all three, as it does for a static field today. Decorators written
  before the element stay on the backing member (they are parsed, not
  yet evaluated — Phase 1571).
- Refused, as the grammar asks: a private name after the modifier
  (`accessor #x;`), a method shape after it (`accessor foo() {}`), and
  the names every field refuses (`accessor constructor;`,
  `static accessor prototype;`) fall out of the existing checks.

A computed key is shared between the pair, so a side-effecting key
expression evaluates twice — once per half — where the proposal
evaluates it once. Noted in the finding; no pinned test asks it.

## Measured

On base `786f5e2` at the pinned test262 commit `2e58f87d8350`: the
graded set went 15,667 → 15,669 of 15,686, the two gained tests being
`grammar-field-accessor` in both class directories, none lost. The
class directories stand at 8,511 of 8,515; the remaining four are the
`SharedArrayBuffer` pair and the non-extensible private-field pair.

## Verification

`tests/suites/1603-accessor-fields-desugar-to-a-backing-field-and-pair.cpp`
pins the pair over one private slot (prototype accessor descriptor, no
own data property, per-instance backing, no aliasing between two
accessors), initializer order against neighbouring fields, static
placement, computed keys, inheritance, decorated accessors, `accessor`
as an ordinary name in all its shapes, the line-terminator rule, and
the refused shapes.

## Out of scope

The computed-key single-evaluation (above). Evaluating decorators on
the backing member (Phase 1571's follow-up, in the class evaluator).

The task's row in AGENTS.md carries its text and waits for its file:
the file is at its 80,000-byte budget, so the row is unlinked until the
landing session splits it (`docs/tasks/1603-accessor-fields-did-not-parse.md`
is in this pull request, ready for the link).
