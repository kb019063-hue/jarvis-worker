# Phase 678 — guarded const shadows of array catch bindings

Task: the Phase 259 bytecode oracle's const catch-shadow refusals.
Finding 678; agent Arena.

## What was wrong

The compiler refused nested first-statement `const` shadows of array catch
bindings, such as `try{throw [1]}catch([a]){{const a=3;a=4}}`. Phase 622 made
that refusal because the VM could not enforce const immutability. Phase 650
added checked local const writes, but the guard remained. Removing it for all
const declarations would still be unsafe: ordinary block lexical bindings are
not predeclared in the VM's TDZ.

The oracle's tree-walker path uses `JsInterpreter::eval`, which reports an
uncaught exception and returns `undefined` to its host; the VM entry point
throws it to the host. Therefore the four original *uncaught* const-write
refusals cannot simply be moved to the agreement list: the probe reports the
AST value as `undefined` while the VM reports a TypeError. This is an oracle
interface limitation, not evidence that the raw tree-walker and VM disagree.

## What changed

The existing first-statement, nested-block, no-switch single-name shadow
rules accept `const` as well as `let`, with a required initializer. Plain
bindings accept only literal initializers; array bindings retain the earlier
literal-only source and single-name/elision/rest restrictions. Existing
`OpInitConstLocal` and checked local stores enforce immutability. Everything
else, including self-references, prior reads, defaults, complex sources,
multiple names, same-scope declarations and active switches, remains guarded.

The four no-longer-refused uncaught scripts were removed from `REFUSES`. The
new suite calls the raw tree-walker `run` and `eval_bytecode` directly and
asserts that both throw TypeError; Node does too. Caught equivalents are in
`AGREES`, where all three paths can actually observe the error. No oracle
comparison is claimed for the original uncaught forms through `eval_ast`.

## Verification

- `make verify-bytecode`: **697/697 agree and 56/56 refused**. Four refusals
  were removed, 24 caught/value witnesses added, and 12 TDZ, syntax-shape and
  scope guard witnesses retained. The six-reading self-test passes.
- The 24 added scripts, and an exploratory 432-case matrix covering catch
  shapes, scalar/array/elided/rest shadows, blocks, loops, finalizers and
  writes, agree across Node 22, tree-walker and VM. All four original uncaught
  scripts throw TypeError in Node, raw tree-walker and VM.
- `make -j2 all test`: **699 engine suites and 114 cross-origin checks pass**.
  `tests/suites/678-const-catch-shadow.cpp` checks reads, assignment/update
  errors and RHS order, shadow restoration, slot reuse, control flow,
  overridden iterators, failures and GC.
- Focused `make -j2 asan-suite SUITE=tests/suites/678-const-catch-shadow.cpp`
  passes ASan/UBSan. General, JS, DOM, URL and XML conformance, WPT and
  tree/XML differential checks pass. WPT: 9570/9824 pass, 254 failures
  listed; XML: 4000 documents and 3000 round trips, no unexpected differences.

## Still open

Ordinary block TDZ, more complex const shadows, nested and multiple patterns,
nonliteral initializers, switch shadows and direct eval remain guarded. The
probe's uncaught-error interface distinction remains; the VM is experimental
and is not the browser execution path.
