# Decorator syntax parses on classes and class elements

**Phase 1571, finding 1571.** Every `@` was a lexer error ("Invalid or
unexpected token"), so all twenty valid-syntax decorator files in
test262's class directories failed at parse time. This change adds the
`@` token (`JsTokenType::At`, one lexer case) and the `DecoratorList`
grammar from the decorators proposal, parsed wherever the grammar puts
it: before a class declaration, before a class expression, and before
each class element.

## What changed

`parse_decorator_list`/`parse_decorator` (`src/js/JsParser.cpp`) parse
the three decorator forms:

- `@` `(` Expression `)` — a parenthesized expression, parsed whole;
- `@` IdentifierReference (`.` IdentifierName | `.` PrivateIdentifier)\*
  — a member expression (`@a.b.c`, `@a.#m`);
- the member expression followed by `Arguments` — a call (`@a.b(1, 2)`).

The head identifier follows the enclosing `[Yield]`/`[Await]` grammar
parameters exactly as an ordinary identifier reference does: `yield` is
a name only outside a generator context, `await` only outside an async
one, and `validate_identifier` still refuses strict-mode reserved
words — so `@yield class C {}` parses at the top level of a sloppy
script and is refused inside a generator body. The tails accept only
identifier and private names, never computed ones.

The four entry points: the statement dispatch and `parse_primary` each
route a leading `@` through the list and then owe a `class`;
`parse_class` takes the class's decorator list (retained on
`ClassNode::decorators`) and parses a list at the top of its member
loop, retained on `ClassMember::decorators`. Two elements the grammar
excludes are refused where they are recognised: a `static { }` block,
which has no `DecoratorList` production, and the constructor, which the
proposal does not allow to be decorated. A decorated class's source
text starts at its first `@`, the way a function's starts at its first
token, so `String(C)` shows the decorators.

## Staging

The expressions are parsed and stored; they are **not evaluated or
called yet**. Applying them — evaluation order, the `(value, context)`
arguments, replacement returns for classes and methods, field
initializers through `addInitializer` — is the class evaluator's
follow-up, and the retained nodes are shaped for it. Until then a
decorated class or member behaves exactly as the undecorated one;
`tests/suites/1571-decorators-parse-on-classes-and-members.cpp` pins
that explicitly instead of papering over it, alongside the accepted
forms (all four element shapes, accessors, privates, `@C.#m` in a static
block, escaped identifier heads) and the refusals above.

## Measured

On base `fe1c678` at the pinned test262 commit `2e58f87d8350`: the
graded set went 15,645 → 15,665 of 15,686, the twenty gained tests
being the whole `decorator/syntax/` tree in the two class directories,
none lost. The class directories stand at 8,509 of 8,515; the remaining
six are the `accessor` fields, `SharedArrayBuffer` subclassing and the
non-extensible private-field pair, all in files other pull requests
hold.

## Out of scope

Evaluation (above). `export @dec class …` — the export path does not
route a decorator list, and modules are mostly skipped here anyway.
Direct-eval `[Yield]`/`[Await]` inheritance, which the engine does not
apply to eval'd code generally (finding 1571).
