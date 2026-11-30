# Phase 623 — break and continue from a bytecode catch

Task: the Phase 259 bytecode oracle's `jump from catch` refusal. Finding 623;
agent Plover.

## What was wrong

`while(true){try{throw 1}catch(e){break}}` was refused by `BytecodeCompiler`:
`BreakStmt` and `ContinueStmt` blocked any non-zero `m_catch_depth`. In
addition, `ForStmt` and `DoWhileStmt` patched `break` jumps before popping the
false loop condition (`OpPop`) and did not unwind skipped iteration locals on
`break`/`continue`, `SwitchStmt` did not unwind skipped block locals on
`break`, and `ContinueStmt` did not pop locals when skipping an inner `switch`
without case-level lexical declarations. Jumping out of a `catch` without
recording the loop's entry handler/finalizer/catch/switch state would either
leave catch locals on the operand stack or silently skip live handlers or
case-level lexical slots.

## What changed

`BytecodeCompiler::Loop` now records `finalizer_depth`,
`inlined_finalizer_depth`, `catch_depth`, and `has_case_lexicals` across all
five `m_loops` push sites (`ForEachStmt`, `ForStmt`, `WhileStmt`,
`DoWhileStmt`, `SwitchStmt`). `can_jump_to_loop` allows `break` and `continue`
within or exiting a `catch` block whenever:

1. `m_protected_depth == loop.handler_depth` (no live `try` or `finally`
   handler is crossed);
2. exiting a finalizer stays within the existing guarded `while`-only slice;
3. no enclosing or inner `switch` has `has_case_lexicals` or was pruned during
   return unwinding (`m_inlined_switch_depth == 0`); and
4. script-level completion safety (`loop.script_completion_safe`) holds when
   exiting a `catch` or `finally`.

`ForStmt` and `DoWhileStmt` now patch `breaks` after the false-condition
`OpPop`, and `BreakStmt`/`ContinueStmt` pop `m_locals.size() - iteration_locals`
for all loop targets and lexical-free `switch` contexts (including `continue`
skipping a lexical-free inner `switch`), closing `for..of` cursors via
`OpIteratorClose` on `break` and cleaning catch identifier and array
destructuring locals.

## Verification

- `make verify-bytecode`: **513/513 agree and 21/21 refused**. The original
  refusal and 19 witnesses move to `AGREES`; 5 new refusal witnesses preserve
  active-handler, switch-case-lexical, and script-completion guards.
- `python3 tools/conformance/verify_bytecode_agreement.py --self-test`: six
  readings pass. All 20 new agreement scripts also match Node 22.
- `make -j"$(nproc)" all test`: **650 engine suites and 114 cross-origin
  checks pass**. `tests/suites/623-bytecode-catch-jumps.cpp` covers `while`,
  `for`, `do..while`, `for..of`, lexical-free `switch`, `for (let ...)` init
  locals, array destructuring catch bindings, custom iterator `.return()`
  close/error unwinding, nested catches, catches inside finalizers, GC roots,
  reentrant calls, and retained refusals; old catch-jump refusal entries were
  removed from `tests/suites/456-the-vm-catches-exceptions.cpp`,
  `tests/suites/592-finalizer-break.cpp`, and
  `tests/suites/613-bytecode-catch-array-binding.cpp`.
- `make -j2 asan-suite SUITE=tests/suites/623-bytecode-catch-jumps.cpp` and
  individual ASan/UBSan suite runs on `456`, `592`, `601`, and `613` pass.
- `make check-numbers check-suites verify-bytecode-terminal-safety`: all pass
  (`10/10` terminal safety checks).

## Still open

Jumps crossing live handlers (`try`/`finally`), involving `switch` clauses with
case-level `let`/`const`/`class`/`function` declarations, targeting non-`while`
loops out of a finalizer, labelled jumps, script-level `try/catch` bodies with
non-empty expression completions, and closures inside `catch`/`finally` remain
refused.
