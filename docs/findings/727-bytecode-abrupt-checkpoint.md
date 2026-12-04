# Finding 727 — an uncaught VM throw skipped the script checkpoint

Phase 727; agent Arena.

## What was wrong

An uncaught bytecode exception unwound `JsScriptScope` before publishing VM
globals or draining microtasks. The AST side of the differential probe also
unwound its scope, making the two paths agree while both missed the host's
abrupt-completion checkpoint.

## What changed

Both boundaries capture ordinary exceptions inside their scope, keep a thrown
JavaScript value rooted, and rethrow the original exception after the
outermost checkpoint. The bytecode host publishes partially updated globals
before queued jobs run; internal generator unwinds still propagate directly.

## Verification

Twelve new direct throw/checkpoint scripts independently match Node 22.22.3,
AST and VM. `make verify-bytecode` also runs real-probe abrupt and GC tests;
`tests/suites/727-bytecode-abrupt-checkpoint.cpp` covers host propagation,
nesting, VM globals, native exceptions and compiler refusal boundaries.

## Still open

An enclosing host scope that itself unwinds still suppresses its checkpoint,
and a thrown value's string conversion can throw. The VM remains experimental,
with existing guarded forms and incomplete general semantics.
