# Finding 1571 — every `@` was an invalid token

**Finding 1571, Phase 1571.** The lexer's punctuation switch had no `@`
case, so the first character of any decorated class was "Invalid or
unexpected token" and twenty test262 files failed before the parser ever
saw a class. The whole decorators grammar — lists before classes and
elements, member chains, calls, parenthesized expressions — was
unreachable behind one missing lexeme. Adding the token was trivial; the
work was teaching `JsParser` the grammar that follows it, and the
interesting part is where that grammar's context rules live.

A decorator head is an `IdentifierReference` carrying the enclosing
`[Yield]`/`[Await]` parameters (`@yield` is a name only outside a
generator, `@await` only outside an async function), so the head is read
with the same discipline `parse_primary` applies to an ordinary
identifier, including `validate_identifier`'s strict-mode reserved
words. Member-chain tails are `IdentifierName` or `PrivateIdentifier`
only — no computed names — and a call is just the member expression
followed by `Arguments`, which kept the implementation to one restricted
expression parser shared by all three decorator forms.

The staging is deliberate and is the general point: **grammar and
evaluation are separate deliverables, and test262's tree is organized
that way** — its decorator directory at the pinned commit contains only
`syntax/` files. The decorator expressions are parsed into ordinary
`IdentifierExpr`/`MemberExpr`/`CallExpr` nodes and retained on the class
and member (`ClassNode::decorators`, `ClassMember::decorators`), so the
follow-up that evaluates them — calling each with its `(value, context)`
pair, honouring replacement returns and `addInitializer` — is purely
evaluator-side and needs no grammar change. Until then a decorated class
behaves as the undecorated one, which the suite pins rather than hides.

Measured on base `fe1c678`: the twenty syntax files gained, none lost in
the graded set (15,645 → 15,665 of 15,686 at the pinned commit).

One adjacent limit surfaced while testing and is not this change's:
direct `eval` in this engine does not inherit the caller's
generator/async context (`eval('yield 42')` inside a generator is an
identifier followed by a number), so `@yield` inside a generator is
refused when the body is parsed as a generator — through `new Function`
or an eval'd function source — but not through a bare eval'd
`@yield class {}`. That inheritance belongs to the eval implementation,
not the decorator grammar.
