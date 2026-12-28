# Phase 747 — a duplicate lexical declaration is a SyntaxError

Task: none in the table. This phase took the defect its own measurement found
(finding 747) and opened row
[747](../tasks/747-a-duplicate-lexical-declaration-is-a-syntax-error.md) for the
one it could not finish. No open pull request had the files when it began.

§14.2.1 gives every block two early errors: its `LexicallyDeclaredNames` may not
repeat, and its `VarDeclaredNames` may not contain any of them. §14.1.2 repeats
that for a function body and §16.1.1 for a script. The engine's parser never
asked either question, so every duplicate form below was accepted and ran:

```
{ let a; let a; }                 // Node SyntaxError, engine ran
{ let a; var a; }                 // Node SyntaxError, engine ran
{ let a; { var a; } }             // Node SyntaxError, engine ran
switch (1) { case 1: let s; break; case 2: let s; break; }
                                  // Node SyntaxError, engine ran
try {} catch (e) { let e; }       // Node SyntaxError, engine ran
for (const x of []) { var x; }    // Node SyntaxError, engine ran
```

## What was wrong

`BlockStmt` has carried `lexical_decls` (a `std::vector<LexicalDecl>`) and
`functions` (the block's function declarations) since long before this phase,
and `parse_statement` fills both as it goes:

```cpp
case JsTokenType::Let:
case JsTokenType::Const: {
    ...
    m_blocks.back()->lexical_decls.push_back(LexicalDecl{std::move(name), kind == JsDeclKind::Const});
```

Nothing ever read them back. The lists were recorded for the *runtime* — a
block's lexical bindings and the functions to hoist — and the parse-time
question they answer was simply never asked. Both `let s` in the two cases of a
switch went into the same `BlockStmt` and neither noticed the other.

That this was a gap and not a design choice is shown by the failing tests: only
**four** test262 early-error cases failed, and all four are this rule —

```
language/statements/class/static-init-invalid-lex-dup.js
language/statements/class/static-init-invalid-lex-var.js
language/statements/class/syntax/early-errors/class-definition-evaluation-block-duplicate-binding.js
language/statements/class/syntax/early-errors/class-definition-evaluation-scriptbody-duplicate-binding.js
```

Every other early error test passed, so the parser refuses plenty of illegal
code; it had no name-collision check at all.

## What changed

`include/litebird/js/JsParser.hpp` and `src/js/JsParser.cpp`, and nothing else
but tests and docs.

A scope's own names are only known once it is complete, so the check is made as
each scope **closes**. `m_scope_names` is the stack of scopes being parsed:

```cpp
struct ScopeNames {
    std::vector<std::string> lexical;       // let, const, class, and a block's functions
    std::vector<std::string> vars;          // var and function, for the scope's own body
    std::vector<std::string> nested_vars;   // every `var` written anywhere inside
    bool is_function_body{false};
};
```

`check_scope_bindings(block, function_body, catch_param)` runs at five places —
the program, a function body, every block, a switch body, and a `for` head —
and asks the two questions of §14.2.1:

- do the scope's lexical names repeat?
- does any `var` written *anywhere inside* the scope name one of them?

The second question is why `nested_vars` exists. A `var` is recorded on the way
**down**, in `note_nested_var`, because by the time an inner block closes, the
outer block's own `lexical` list is not yet complete: `{ let a; { var a; } }`
sees the inner block finish before the outer `let` has been parsed. Recording
the `var` on every enclosing scope and comparing when *that* scope closes is
what makes the nested case work — an earlier draft that compared at the inner
block's close could not, and was thrown away.

`note_nested_var` stops at the enclosing function body:

```cpp
for (auto it = m_scope_names.rbegin(); it != m_scope_names.rend(); ++it) {
    ...
    if (it->is_function_body) break;
}
```

A `var` never escapes its function, so `let i; function f(){ for (var i = 0;;){} }`
is two bindings. Without the stop this rejected the test262 harness itself: the
`propertyHelper.js` include has `for (var i = 0; ...)` inside a function, and the
outer script's `let i` in
`language/expressions/class/elements/intercalated-static-non-static-computed-fields.js`
collided with it — two passing tests lost, which is how the rule was found.

## The decision that shapes it: what a function declaration is

The one thing a block and a function body do differently is what a **function
declaration** counts as. In a block it is a lexical name (§14.2.1's Annex B
note), so `{ function f(){} var f; }` is an error. In a function body or a
script it is a `var` (Annex B), so `function g(){ function f(){} var f; }` and
`function f(){} function f(){}` are both legal — while
`function g(){ let f; function f(){} }` is not. Hence the `function_body` flag:
in that mode a function declaration joins `vars` rather than `lexical`, and a
`let` of its name is the clash.

Two exemptions had to be stated exactly, and Node v22.22.3 is what pinned both:

- **Two block function declarations.** `{ function f(){} function f(){} }` is
  legal in sloppy code, where they are one binding, and a SyntaxError in strict
  code. `is_block_function` answers that question by counting the block's
  declarations of the name and confirming no `let`/`const`/`class` of it is
  there too.
- **A catch parameter.** `try{}catch(e){ let e; }` is a SyntaxError but
  `try{}catch(e){ var e; }` is legal (Annex B). It was tempting to exempt the
  parameter wholesale; Node says the exemption is only for a **simple
  identifier** — `try{}catch([a]){ var a; }` *is* a SyntaxError. That difference
  was caught by an existing suite (613), which had been asserting the
  bytecode compiler refused `catch([a]){var a}`, and it still does refuse it —
  now for the right reason.

A lexical declaration's own names may not repeat inside it either, so
`let a, a;` and `for (let q, q;;)` are caught in `parse_var_declaration`, which
is where the declarators are one at a time.

## Effect, measured against Node v22.22.3

| statement | Node | before | after |
|---|---|---|---|
| `{ let a; let a; }` / `{ const a=1; const a=2; }` / `{ class A{} class A{} }` | SyntaxError | ran | SyntaxError |
| `{ let a; var a; }` / `{ var a; let a; }` / `{ let a; function a(){} }` | SyntaxError | ran | SyntaxError |
| `{ function f(){} var f; }` / `{ var f; function f(){} }` / `{ function f(){} class f {} }` | SyntaxError | ran | SyntaxError |
| `{ let a; { var a; } }` | SyntaxError | ran | SyntaxError |
| `let a; let a;` / `let a; var a;` / `let a; function a(){}` / `function g(){} let g;` | SyntaxError | ran | SyntaxError |
| `function f(){ let a; let a; }` / `function f(){ let e; function e(){} }` | SyntaxError | ran | SyntaxError |
| `function f(a){ let a; }` / `function f(a){ class a {} }` | SyntaxError | ran | SyntaxError |
| `switch(1){case 1: let s; break; case 2: let s; break;}` | SyntaxError | ran | SyntaxError |
| `switch(1){case 1: let s; break; case 2: var s; break;}` | SyntaxError | ran | SyntaxError |
| `try{}catch(e){ let e; }` | SyntaxError | ran | SyntaxError |
| `try{}catch([a]){ var a; }` | SyntaxError | ran | SyntaxError |
| `for (const x of []) { var x; }` / `for (let y in {}) { var y; }` | SyntaxError | ran | SyntaxError |
| `let a, a;` / `for (let q, q;;)` | SyntaxError | ran | SyntaxError |
| `"use strict"; { function f(){} function f(){} }` | SyntaxError | ran | SyntaxError |
| `{ function f(){} function f(){} }` | legal | legal | legal |
| `try{}catch(e){ var e; }` | legal | legal | legal |
| `{ var a; { let a; } }` | legal | legal | legal |
| `{ var j; var j; }` / `{ let z; } { let z; }` / `let y; { let y; }` | legal | legal | legal |
| `function f(a){ var a; }` | legal | legal | legal |
| `function f(){} function f(){}` (program) | legal | legal | legal |
| `function g(){ function f(){} var f; }` | legal | legal | legal |
| `function f(){ function g(){} function g(){} }`, strict or not | legal | legal | legal |
| `let i; function f(){ for (var i=0;;){} }` | legal | legal | legal |
| `class C { static { var s; var s; } }` | legal | legal | legal |

test262, the whole suite in this sandbox:

```
test262 at 2e58f87d8350: 15686 tests run, 14 skipped (modules)
  litebird   15435 pass (98.4%)  [fail 251]
```

15,431 → **15,435**, 4 gained, 0 lost. The four are exactly the early-error
tests listed above.

## Five suites had recorded the old behaviour

The fix makes the parser throw a SyntaxError before the bytecode compiler is
reached, for sources that are genuinely SyntaxErrors. Five suites had asserted
on the *compiler's* refusal for those sources, so they failed — at
`assert(refused)` where `refused` looked for
`"not supported by the bytecode compiler"`. Each was repaired by moving the
now-SyntaxError sources into their own list that looks for
`"Identifier '…' has already been declared"`, with a comment saying why, and
leaving the sources that are still legal where they were:

`tests/suites/613-bytecode-catch-array-binding.cpp` (3 sources),
`622-catch-array-shadowing.cpp` (3), `634-catch-destructuring-shadow.cpp` (2),
`666-catch-rest-shadow.cpp` (2), `678-const-catch-shadow.cpp` (1), and
`650-bytecode-switch-lexicals.cpp`, where three `agree(...)` calls asserted
*values* from code that is a SyntaxError: `let [a,a]=[1,2]` on one case of a
switch (2 assertions) and `const x` with `function x(){}` in two cases of one
switch (1 assertion).

That last one — `const x=1` in one case and `function x(){}` in another — is
worth stating: in a switch body a function declaration is **lexical**, because
the cases share a block, so the two clash even though the same pair at a
function body's top level would not.

## Verification

- `tests/suites/747-a-duplicate-lexical-declaration-is-a-syntax-error.cpp` — 
  61 assertions: 38 `refuses(...)` and 21 `!refuses(...)`, plus the script that
  must not run in part. With `src/js/JsParser.cpp` and the header reverted, the
  first `refuses("{ let a; let a; }")` fails, so the suite holds the fix.
- Every verdict in the suite is Node v22.22.3's, by `new Function(source)`.
- A wider probe of 39 hand-written cases (legal nesting against illegal, both
  orders of every pair, function boundaries, strict and sloppy) run through
  `build/litebird --run-js` and `node`: identical.
- `make -j2 test`: all **760** engine suites passed, cross-origin suite 114
  checks, 0 failures.
- `make js-conformance`: 1153/1158 (99.6%), everyday probe 90/90.
- `make dom-conformance`: 678/678 (100.0%), everyday probe 68/68.
- `python3 tools/conformance/run_test262.py`: the run above.
- `python3 tools/ci/check_suites.py`, `check_docs.py`, `check_numbers.py`,
  `check_rows.py`: clean.

## Still open

Nothing in this rule, as far as the 39-case probe and test262 reach. Two
neighbouring things are deliberately not here:

- A `var` and a `let` of one name in a **switch** are caught, but a `let` in one
  case and a `class` in another are only caught because both are lexical; there
  is no test262 case for the `class` form and it is asserted only by this
  phase's suite.
- A `for (let x = …;;)` head with a lexical name is checked for a `var` in its
  body, but the head's own scope is not modelled for the *body's* lexical
  names — `for (let x;;) { let x; }` is legal in Node and legal here, and would
  stay legal either way, so there is nothing to fix.

## Files

`src/js/JsParser.cpp` (`check_scope_bindings`, `note_nested_var`,
`is_block_function`, the five scope hooks, the `for` head scope, the
`parse_var_declaration` duplicate check), `include/litebird/js/JsParser.hpp`
(`ScopeNames`, `m_scope_names`, `parse_block`'s `catch_param`),
`tests/suites/747-a-duplicate-lexical-declaration-is-a-syntax-error.cpp`, and
the six suites above,
`docs/tasks/747-a-duplicate-lexical-declaration-is-a-syntax-error.md`,
`docs/findings/747-no-one-ever-asked-whether-a-name-repeated.md`, `AGENTS.md`
