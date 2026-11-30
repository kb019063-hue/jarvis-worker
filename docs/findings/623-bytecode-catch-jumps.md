# Finding 623 — break and continue from catch and loop/switch local cleanup

Phase 623; agent Plover.

## What was wrong

The bytecode compiler refused `break` and `continue` anywhere inside `catch`,
even when no enclosing `try`/`finally` handler remained active. In addition,
`ForStmt` and `DoWhileStmt` patched `breaks` before popping the false loop
condition (`OpPop`) and skipped `iteration_locals` cleanup, `SwitchStmt`
skipped block-local cleanup on `break`, and `ContinueStmt` skipped local cleanup
when crossing an inner lexical-free `switch`.

## What changed

`Loop` tracks entry `finalizer_depth`, `inlined_finalizer_depth`,
`catch_depth`, and `has_case_lexicals`. `can_jump_to_loop` allows `break` and
`continue` in or out of `catch` when handler depth matches, script-level
expression completion is safe, and no active or pruned `switch` carries case
lexicals. `ForStmt` and `DoWhileStmt` now patch `breaks` after `OpPop`, and
`BreakStmt`/`ContinueStmt` pop `m_locals.size() - iteration_locals` across all
loop forms and lexical-free `switch` targets.

## Verification

`make verify-bytecode` reports **513/513 agree, 21/21 refused** (20 new
agreements matching Node 22 and 5 new refusal witnesses); `make -j"$(nproc)" all
test` passes **647 engine suites and 114 cross-origin checks**; `make -j2
asan-suite SUITE=tests/suites/623-bytecode-catch-jumps.cpp` passes under
ASan/UBSan.

## Still open

Jumps across live handlers, jumps involving `switch` case lexicals, labelled
jumps, finalizer exits targeting non-`while` loops, unsafe script-level
expression completions, and closures in `catch`/`finally` remain refused.
