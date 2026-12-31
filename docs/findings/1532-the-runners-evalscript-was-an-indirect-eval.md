# Finding 1532: The runner's evalScript was an indirect eval

**The runner's `$262.evalScript` ran its argument as an indirect `eval` where
the harness contract says "run source as a script"** — and the eight
`language/global-code` tests that measure the difference between the two
doors failed on the substitution, not on the engine.

ECMA-262 gives the two doors different global instantiation. A script
(§16.1.7) makes its `var` and function declarations **non-configurable**
properties of the global object (§9.1.1.4), leaves an existing own property
of the same name alone — configurable or not, extensible or not — and refuses
a lexical declaration colliding with a `var`, a function, a previous script's
lexical binding, or a restricted global, **before creating anything** (step 3
before step 5). An `eval` (§19.2.1.2) makes its `var` bindings **configurable
and deletable** (CreateGlobalVarBinding with D = true), and refuses only the
collisions §16.1.7 does not know about. The runner's comment claimed indirect
eval answers the contract; the test262 harness section says "Run source as a
script", and Node's own harness uses `vm.runInThisContext`, not `eval`.

Measured both ways on 28 December 2026 at the pinned commit `2e58f87d8350`:
Node v22.22.3 with `vm.runInThisContext` as `evalScript` passes all eight
failing tests; the same Node with `evalScript` swapped for `(0, eval)` fails
all eight — the substitution, not the engine, was the defect. The engine's
script path needed one check it lacked: a lexical declaration of a second
script against a lexical binding of the first (`let lexOnce = 2` after
`let lexOnce = 1` in the previous script) was accepted and **re-initialised**
the binding, where §16.1.7 step 3 refuses it before the script's `var`s are
created — Node refuses with `SyntaxError: Identifier 'lexOnce' has already
been declared`, and the refused script's `var` never appears. The engine's
own comment recorded why the check was missing: unit suites reused names
like `class C {}` across `js.eval` calls, so the check "stayed REPL-like".
The suites are scoped now (one block each, with a comment), which is what
Phase 747's precedent did for the parser-level form of the same rule.

Two refusals a *fresh* binding on a non-extensible global makes were worded
`Cannot define property N, object is not extensible` where Node v22.22.3
words the creation `Cannot add property N, object is not extensible` — the
defineProperty sentence, not the store's. Both sites are the global
instantiation's own; `script-decl-func-err-non-configurable` and
`…-non-extensible` stay the TypeErrors the standard and test262 ask for
(Node answers `SyntaxError` for the non-configurable shapes there, which
makes it fail those two tests with its own harness — the engine follows the
standard and test262, not Node, at that one fork).
