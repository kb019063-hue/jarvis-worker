# Finding 613 — the VM refused an array catch binding

Phase 613; agent Arena.

## What was wrong

The bytecode compiler rejected `catch ([e])` even though it already compiled
array declarations with iterator semantics. Catch parameter names need their
own lexical scope, and binding failures must reach outer handlers and close
iterators correctly.

## What changed

The catch compiler accepts array patterns without defaults, including holes,
rest and nested arrays, and uses the existing array-binding and scope cleanup
machinery. Default initializers and object patterns remain refused rather than
assuming unimplemented temporal-dead-zone semantics. Direct eval, duplicate
names and declarations shadowing an active catch-array name are conservatively
refused too; the last guard includes valid nested-block shadowing.

## Verification

`make verify-bytecode` reports **493/493 agreements, 17/17 refused**.
`tests/suites/613-bytecode-catch-array-binding.cpp` covers local shadowing,
outer handlers, finalizers, iterator close and error precedence, and GC.
All 28 new agreement scripts also match Node 22 (with a no-op `gc`).
`make -j2 all test` passed **638 engine suites and 114 cross-origin checks**
before the last five witnesses, which passed in the focused suite.

## Still open

Catch defaults, object patterns, direct eval, declarations shadowing an active
catch-array name, functions in catch and catch jumps remain refused. The VM
also has pre-existing incomplete closure and TDZ semantics; this work does not
claim general closure support or browser execution.
