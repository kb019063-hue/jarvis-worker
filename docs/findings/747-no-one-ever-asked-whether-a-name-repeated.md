# Finding 747 — no one ever asked whether a name repeated

The engine's parser recorded, for every block, exactly the two lists that answer
§14.2.1's early errors — `BlockStmt::lexical_decls` and `BlockStmt::functions` —
and then never compared them with anything. Every duplicate lexical declaration
in the language was accepted and ran:

```
$ echo '{ let a; let a; }' > dup.js
$ node dup.js                      # SyntaxError: Identifier 'a' has already been declared
$ build/litebird --run-js '{ let a; let a; }'
                                   # (nothing)
```

The parser was not early-error-free. Of the failing test262 cases, exactly four
are this rule:

```
language/statements/class/static-init-invalid-lex-dup.js
language/statements/class/static-init-invalid-lex-var.js
language/statements/class/syntax/early-errors/class-definition-evaluation-block-duplicate-binding.js
language/statements/class/syntax/early-errors/class-definition-evaluation-scriptbody-duplicate-binding.js
```

and every other early-error test passed. So the parser was refusing a great deal
of illegal code and had a single hole: it never asked whether a scope had two
bindings of one name.

## Why the shape of the fix is not obvious

The rule looks like a loop over a block's names, and the first attempt was one.
Three things make it more than that.

**A scope's names are complete only when it closes.** `{ let a; { var a; } }` is
illegal because the inner `var` is in the *outer* block's `VarDeclaredNames`.
But the inner block closes before the outer `let a` has been parsed. A check
made at the inner block's close has nothing to compare against. The fix records
each `var` on every enclosing scope **on the way down** (`note_nested_var`) and
does the comparison when the outer scope closes — which is why there is a
`nested_vars` list per scope and not one flat set of open names. A flat set was
tried and popped wrong: it made a program-level function declaration clash with
a `var` of its own name, which is legal.

**A `var` belongs to its function, not to the blocks it is written in.** With
the record-everywhere rule, this rejected the test262 harness:

```
let i = 0;                          // the test's own script scope
function helper() { for (var i = 0; ...) {} }   // propertyHelper.js
```

Two tests lost, and the cause was `note_nested_var` walking out past the
function body. A `var` is hoisted to the nearest function, so the walk stops
there. `let i; function f(){ var i; }` is two bindings.

**A function declaration is lexical in a block and a `var` in a function body.**
This is Annex B, and it is the whole difference between the two call sites:

```
{ function f(){} var f; }               SyntaxError    (f is lexical in the block)
function g(){ function f(){} var f; }   legal          (f is a var in the body)
function g(){ let f; function f(){} }   SyntaxError    (let clashes with the var)
function f(){} function f(){}           legal          (one var name)
{ function f(){} function f(){} }       legal sloppy, SyntaxError strict
```

A single `function_body` flag carries this, and it is what makes the fix pass
`function g(){ function f(){} var f; }` while failing `{ function f(){} var f; }`.

## The catch parameter is not exempt wholesale

`try{}catch(e){ let e; }` is a SyntaxError and `try{}catch(e){ var e; }` is
legal — Annex B again. The tempting generalisation, "a catch parameter is not a
lexical name for the `var` comparison", is wrong: it makes
`try{}catch([a]){ var a; }` legal, and Node says that is a SyntaxError. The
exemption is for a **simple identifier** parameter only. Suite 613 had recorded
the difference from the other side — it asserted the bytecode compiler refused
`catch([a]){var a}` — and it still holds, now for the right reason.

## What this says about the tree

`BlockStmt::lexical_decls` and `functions` were built for the runtime, and the
parser has always had everything needed to answer §14.2.1. The gap was never
missing information; it was a check nobody had written. That is why the fix
touches one pair of files and adds no new parsing: it reads back what was
already there.

The cost of not having had it showed up twice, both times as stale tests. Nine
sources across five suites were asserted to be *bytecode-compiler* refusals that
are in fact parse-time SyntaxErrors; three `agree(...)` calls in a sixth suite
asserted computed *values* from code that does not parse. A test that records
the layer at which code was refused will silently become wrong when the layer
above it learns the rule — worth remembering when adding a refusal test.

Recorded as [finding 747](747-no-one-ever-asked-whether-a-name-repeated.md), and
fixed by [Phase 747](../phases/747-a-duplicate-lexical-declaration-is-a-syntax-error.md).
