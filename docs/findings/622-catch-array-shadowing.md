# Finding 622 — a valid nested catch shadow was refused

Phase 622; agent Arena.

## What was wrong

A valid nested block that shadowed an array catch binding, such as
`catch([a]){{let a=3;a}}`, was refused along with invalid same-body
redeclarations. Removing that guard indiscriminately would admit TDZ and
const cases the VM cannot implement correctly.

## What changed

The compiler tracks each active catch-array name's body depth and a block's
first direct declaration. It permits a single `let` shadow only as the first
statement of a deeper block, with a literal or no initializer and no active or
pruned switch. Normal scope cleanup restores the outer name.

## Verification

`make verify-bytecode` reports **514/514 agree and 26/26 refused**. All 21 new
agreement scripts match Node 22 as well; `make -j2 all test` passed **647 engine
suites and 114 cross-origin checks**. `tests/suites/622-catch-array-shadowing.cpp`
covers nested scopes, handlers, GC, loops and the guarded refusals; it also
passes alone under ASan/UBSan with `make -j2 asan-suite SUITE=tests/suites/622-catch-array-shadowing.cpp`.

## Still open

TDZ, const immutability, more flexible inner declarations, switch-local stack
safety, and the VM's other catch and closure restrictions remain open. This
experimental VM does not run browser pages.
