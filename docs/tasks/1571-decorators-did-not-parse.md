# Decorators did not parse at all

**Every `@` was "Invalid or unexpected token".** The lexer had no `@`
token, so any decorated class — declaration, expression, or a single
decorated method — failed to parse, and test262's twenty valid-syntax
decorator files (`language/{statements,expressions}/class/decorator/syntax/`)
all failed at the first `@` (28 December 2026 at the pinned commit
`2e58f87d8350`, graded set 15,645 of 15,686 before).

Fixed in Phase 1571: the `@` token and the `DecoratorList` grammar —
member expressions (`@a.b.c`, `@a.#m`), calls of them (`@a.b()`), and
parenthesized expressions (`@(e)`) — before class declarations, class
expressions and class elements, with the head identifier read under the
enclosing `[Yield]`/`[Await]` context. The expressions are retained on
the class and member nodes; calling them is the class evaluator's
follow-up (finding 1571). The graded set gained the twenty syntax files
and lost none (15,645 → 15,665).
[phase](../phases/1571-decorator-syntax-parses.md),
[finding](../findings/1571-every-at-sign-was-an-invalid-token.md).

## Files

`include/litebird/js/JsLexer.hpp`, `src/js/JsLexer.cpp` (the `@` token),
`include/litebird/js/JsParser.hpp` (the retained decorator lists on
`ClassNode`/`ClassMember`), `src/js/JsParser.cpp` (the grammar),
`tests/suites/1571-decorators-parse-on-classes-and-members.cpp`.

## Described in

The decorators proposal's grammar (`DecoratorList`, `DecoratorMemberExpression`,
`DecoratorCallExpression`, `DecoratorParenthesizedExpression`); test262
`language/statements/class/decorator/syntax/` and
`language/expressions/class/decorator/syntax/` at the pinned commit.
