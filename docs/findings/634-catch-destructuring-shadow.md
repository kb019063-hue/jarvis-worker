# Finding 634 — a safe array shadow was refused

Phase 634; agent Arena.

## What was wrong

A valid inner `let [a]=[3]` shadow of an array catch binding was refused with
other destructuring forms. Allowing arbitrary patterns or sources would admit
unimplemented temporal-dead-zone behavior.

## What changed

The compiler permits a first-statement, single-name, no-default or rest array
binding in a nested block, with a literal-only array source of at most 255
elements and no active or pruned switch. The existing iterator binding and
scope-cleanup machinery performs the work.

## Verification

`make verify-bytecode` reports **559/559 agree and 40/40 refused**. All 25 new
agreement scripts match Node 22; `make -j2 all test` passed **656 engine
suites and 114 cross-origin checks**. `tests/suites/634-catch-destructuring-shadow.cpp`
covers overrides and failures of iterators, catch jumps, GC and operand limits.

## Still open

More complex destructuring and initializer expressions, TDZ, const
immutability, direct eval and switch-local stack safety remain guarded. General
VM closures remain incomplete, and the VM is not the browser execution path.
