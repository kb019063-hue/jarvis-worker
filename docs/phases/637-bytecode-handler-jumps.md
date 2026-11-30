# Phase 637 — break and continue across live handlers and nested inlined finalizers

Task: the Phase 259 bytecode oracle's `jump through live outer finalizer`,
`nested inlined finalizer jump`, `jump from catch through live outer catch`, and
`jump from catch through live outer finalizer` refusals. Finding 637; agent Plover.

## What was wrong

`can_jump_to_loop` previously required `m_protected_depth == loop.handler_depth`
and restricted finalizer exits to non-nested (`m_inlined_finalizer_depth <= 1`)
`while` loops without active or pruned `switch` contexts. As a result, `break`
and `continue` directly out of `try`, out of `catch` through enclosing
`try`/`catch`/`finally` handlers, out of `finally` through enclosing handlers or
to `for`/`do..while`/`for..of`/lexical-free `switch` targets, and out of nested
inlined return finalizers were all refused.

## What changed

`BytecodeCompiler::ReturnHandler` now captures the enclosing `finalizer_depth`,
`inlined_finalizer_depth`, `catch_depth`, `array_catch_depth`,
`array_catch_names`, and `array_catch_body_depths` when a `try` handler is
pushed. `can_jump_to_loop` allows `break` and `continue` to unwind live handlers
and exit nested or non-nested finalizers targeting any enclosing loop or
lexical-free `switch`, keeping the guards against `switch` case lexicals
(`has_case_lexicals` or pruned inlined switches carrying case lexicals), unsafe
script-level expression completions (`script_completion_safe`), labels, and
closures in `catch`/`finally`.

`BreakStmt` and `ContinueStmt` now share `BytecodeCompiler::emit_loop_jump`,
which:

1. extracts the target loop's `handler_depth`, `iteration_locals`, and
   `continue_is_forward` by value so inner loops compiled inside unwound
   finalizers cannot invalidate references when `m_loops` grows;
2. unwinds active `m_return_handlers` from innermost to `loop.handler_depth`
   inside-out, propagating break/continue fixups before popping loops exited
   above `handler.loop_depth`, closing inner `for..of` iterators with
   `OpIteratorClose`, popping stack locals down to `handler.locals`, emitting
   `OpEndTry`, restoring the handler's enclosing catch/array-catch/finalizer
   depths, and compiling each unwound `finally` body without carrying an
   abandoned return or throw slot;
3. pops remaining locals down to `loop.iteration_locals`, emits the loop
   `OpJump`/`OpLoop`, and preserves all outer loop/switch break and continue
   fixups when restoring compiler state; and
4. keeps `ReturnStmt` unwinding consistent by saving/restoring catch and
   finalizer depths across `ReturnHandler` transitions and saving fixups before
   inner loop/switch contexts pop.

## Verification

- `make verify-bytecode`: **585/585 agree and 38/38 still refused**. Four
  previously refused cases (`jump through live outer finalizer`,
  `nested inlined finalizer jump`, `jump from catch through live outer catch`,
  and `jump from catch through live outer finalizer`) plus 22 witnesses now
  agree (`+26` agreements); 2 new boundary refusals preserve script live-handler
  expression-completion and switch-case-lexical `try/finally` guards.
- `python3 tools/conformance/verify_bytecode_agreement.py --self-test`: six
  readings pass. All 26 new agreement scripts also match Node 22.
- `make -j"$(nproc)" all test`: **663 engine suites and 114 cross-origin
  checks pass**. `tests/suites/637-bytecode-handler-jumps.cpp` covers direct
  `try` jumps, normal and throwing `finally` jumps across outer handlers and all
  loop/switch targets, 2-deep and 3-deep nested inlined finalizers, catch-array
  shadowing across handler unwinds, interleaved iterators/switches/nested loops,
  unwound-finalizer throws/returns, GC roots, and retained refusals; obsolete
  refusal assertions were updated in `tests/suites/464-the-vm-runs-finally.cpp`,
  `tests/suites/592-finalizer-break.cpp`,
  `tests/suites/601-inlined-finalizer-jumps.cpp`, and
  `tests/suites/623-bytecode-catch-jumps.cpp`.
- `make -j2 asan-suite SUITE=tests/suites/637-bytecode-handler-jumps.cpp` and
  individual ASan/UBSan suite runs on `464`, `592`, `601`, and `623` pass.
- `make check-numbers check-suites verify-bytecode-terminal-safety`,
  `python3 tools/ci/check_docs.py`, and `python3 tools/ci/check_rows.py`: all pass.

## Still open

Jumps involving `switch` clauses with case-level lexical or function
declarations, labelled `break`/`continue`, script-level loops/switches whose
bodies have non-empty expression completions across catch/finally/handler jumps,
and closures in `catch`/`finally` remain refused.
