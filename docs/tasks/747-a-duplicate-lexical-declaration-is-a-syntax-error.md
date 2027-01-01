# A duplicate lexical declaration is a SyntaxError the parser never made

**A duplicate lexical declaration is a SyntaxError, since Phase 747** ([`docs/phases/747-a-duplicate-lexical-declaration-is-a-syntax-error.md`](docs/phases/747-a-duplicate-lexical-declaration-is-a-syntax-error.md), [finding 747](docs/findings/747-no-one-ever-asked-whether-a-name-repeated.md)): §14.2.1 gives a `StatementList` two early errors — its `LexicallyDeclaredNames` may not repeat, and its `VarDeclaredNames` may not contain any of them — and §14.1.2 and §16.1.1 say the same for a function body and a script. The engine's parser recorded every block's `lexical_decls` and `functions` for the runtime and never read them back, so every duplicate form was accepted and ran:

```
{ let a; let a; }                 // Node SyntaxError, engine ran
{ let a; var a; }                 // Node SyntaxError, engine ran
{ let a; { var a; } }             // Node SyntaxError, engine ran
switch (1) { case 1: let s; break; case 2: let s; break; }
                                  // Node SyntaxError, engine ran
try {} catch (e) { let e; }       // Node SyntaxError, engine ran
for (const x of []) { var x; }    // Node SyntaxError, engine ran
```

A scope's own names are known only when it closes, so `check_scope_bindings` runs at five places — the program, a function body, every block, a switch body, and a `for` head — and asks §14.2.1's two questions. The nested case needs `nested_vars`: a `var` is recorded on every enclosing scope on the way **down**, because `{ let a; { var a; } }` closes the inner block before the outer `let` is parsed. The walk stops at the enclosing function body, so a `var` never escapes its function (`let i; function f(){ var i; }` is two bindings) — without that stop the test262 harness's own `for (var i = …)` inside a function collided with a test's outer `let i` and two passing tests were lost. A `function_body` flag is what makes a function declaration lexical in a block (`{ function f(){} var f; }` an error) and a `var` in a function body (`function g(){ function f(){} var f; }` legal), and a catch clause's Annex B exemption is for a **simple identifier** parameter only, so `try{}catch(e){ var e; }` is legal and `try{}catch([a]){ var a; }` is not.

**Still open:** nothing in this rule that the 39-case probe and test262 reach. Nine sources across six suites had encoded the old behaviour — five suites asserted a *bytecode-compiler* refusal for code that is a parse-time SyntaxError, and one asserted computed values from code that does not parse — and each was moved to a list that looks for `Identifier '…' has already been declared`, or to an assertion that the source is refused, with a comment saying why.

## Files

`src/js/JsParser.cpp` (`check_scope_bindings`, `note_nested_var`, `is_block_function`, the scope hooks, the `for` head scope, the `parse_var_declaration` duplicate check), `include/litebird/js/JsParser.hpp` (`ScopeNames`, `m_scope_names`, `parse_block`'s `catch_param`), `tests/suites/747-a-duplicate-lexical-declaration-is-a-syntax-error.cpp`

## Described in

ECMA-262 §14.2.1 (`LexicallyDeclaredNames`, `VarDeclaredNames`), §14.1.2, §16.1.1, §14.12 (switch cases share one scope), §14.7.5 (`for`-head scope), §14.3.1.1 (a lexical declaration's own names), Annex B.3.2 and B.3.3 (block function declarations); `tests/suites/747-a-duplicate-lexical-declaration-is-a-syntax-error.cpp`

## Note

**The information was there; the question was not.** The parser had everything §14.2.1 needs and no check that used it, which is why the fix adds no parsing — it reads back what was already recorded. The cost surfaced as stale tests: a test that records *which layer* refused something becomes wrong the moment the layer above learns the rule.

## Struck in Phase 1225

`make verify-done-rows` asks this row's question of the engine — `THROW SyntaxError` — and that is
Node v22.22.3's answer. The row of `AGENTS.md` is struck through ([phase](../phases/1225-rows-done-again.md), [finding](../findings/1225-rows-done-again.md)).
