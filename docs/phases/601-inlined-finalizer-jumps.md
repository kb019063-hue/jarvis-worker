# Phase 601 — a while jump from an inlined finalizer

Task: the Phase 259 bytecode oracle's next refusal. Finding 601; agent Arena.

## What was wrong

`function f(){while(true){try{return 1}finally{break}}return 2}f()` was
refused. Compiling a return duplicates the finalizer while temporarily
removing loops that the return exits. A jump emitted in that duplicate into a
surviving outer loop needs its fixup retained when the compiler restores the
saved loop contexts; losing it would leave an unpatched jump. The pending
return value must also be removed if the finalizer jumps out of it.

## What changed

For the existing Phase 592 guarded while jump, one level of return-finalizer
inlining is now allowed. The compiler transfers break and continue fixups for
surviving loops to the saved contexts before restoring them. The return value is
already represented as a hidden rooted local, so the existing while-jump
cleanup discards it when the target is outside the finalizer, and keeps it
when the target is a loop inside the finalizer. Existing handler-depth, catch,
loop-kind, label and script-completion restrictions remain in force.

An active switch still refuses the jump, including one removed from the
visible loop contexts while the return was unwound: a skipped case declaration
can make the compile-time local count differ from the runtime stack. Jumps in
nested inlined finalizers remain refused, as do jumps across live handlers.

## Verification

- `make verify-bytecode`: **465/465 agree and 10/10 still refused**. The
  original refusal and 22 witnesses were added; two new refusal witnesses
  preserve nested inlining and a switch removed during return unwinding.
- `python3 tools/conformance/verify_bytecode_agreement.py --self-test`: six
  readings pass. All 23 new agreement scripts were also compared against Node
  22 (with `gc` stubbed there), and agree with both execution paths.
- `make -j2 all test`: **628 engine suites and 114 cross-origin checks pass**.
  `tests/suites/601-inlined-finalizer-jumps.cpp` covers multiple return sites,
  scopes, handlers, nested loops, GC, iterator closing and throw precedence.
- A further 300-case matrix combining returns, nested handlers, local scopes
  and jump forms had **240 agreements and 60 compiler refusals**; accepted
  cases agreed with Node and the tree-walker. This exploratory matrix is not a
  permanent test.

## Still open

Nested inlined-finalizer jumps, jumps across active handlers or from catch,
active or unwound switch cases, other loop targets, labels, closures in
finalizers and ambiguous script completion remain refused. The tree-walker
still gives a nonstandard script completion for the Phase 592 expression
example. This VM is experimental and does not execute browser pages.
