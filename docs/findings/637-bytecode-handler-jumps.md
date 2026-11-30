# Finding 637 — unwinding live handlers and nested inlined finalizers on break/continue

Phase 637; agent Plover.

## What was wrong

`BytecodeCompiler::can_jump_to_loop` blocked any `break` or `continue` that
crossed active `m_return_handlers` or exited nested inlined finalizers, and
restricted finalizer exits to `while` loops without `switch` contexts in scope.
`ReturnHandler` also lacked the enclosing catch and finalizer metadata needed to
restore lexical catch-shadow guards and handler depths when a jump or return
exits a `catch` block into an enclosing `finally`.

## What changed

`ReturnHandler` now records `finalizer_depth`, `inlined_finalizer_depth`,
`catch_depth`, and catch-array binding state when registered.
`can_jump_to_loop` allows handler unwinding, nested inlined finalizers, and all
loop/lexical-free `switch` targets whenever no `switch` carries case-level
lexicals and script-level expression completion is safe. `emit_loop_jump`
unwinds handlers inside-out (popping locals, emitting `OpEndTry`, restoring
enclosing catch/finalizer state, compiling each `finally` body, closing
intervening `for..of` cursors, and preserving fixups across nested loops and
switches by copying target metadata by value). `ReturnStmt` shares the same
handler metadata restoration and pre-pop loop fixup preservation.

## Verification

`make verify-bytecode` reports **585/585 agree, 38/38 refused** (all 4 named
live-handler/nested-inlined refusals plus 22 witnesses agree with the
tree-walker and Node 22; 2 new boundary guards preserve script expression
completions and switch case lexicals); `make -j"$(nproc)" all test` passes
**662 engine suites and 114 cross-origin checks**; `make -j2 asan-suite
SUITE=tests/suites/637-bytecode-handler-jumps.cpp` passes under ASan/UBSan.

## Still open

Jumps crossing `switch` case lexicals, labelled jumps, unsafe script-level
expression completions, and closures in `catch`/`finally` remain refused.
