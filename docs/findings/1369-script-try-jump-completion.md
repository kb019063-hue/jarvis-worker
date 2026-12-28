# Finding 1369: script-level `try`/`catch`/`finally` jumps lacked completion preservation

## What was wrong

In `src/js/BytecodeCompiler.cpp`, `can_jump_to_loop` rejected script-level `break` and `continue` jumps unwinding a `try`/`catch`/`finally` handler whenever `has_empty_script_completion` saw an expression statement anywhere in the enclosing loop or switch body. Underlying that guard, two completion-slot defects remained:

1. `emit_loop_jump` ran inlined `handler.body` finalizers without saving `m_completion_slot`, calling `emit_empty_completion()`, and restoring `m_completion_slot` on normal completion.
2. The exception-handler copy of a `finally` block in `compile_stmt` (`TryStmt`) did not call `emit_empty_completion()` before compiling `statement->finalizer`, leaking the arm's prior expression value into any `break`/`continue` in that finalizer.

## What changed

1. Added `emit_empty_completion()` before compiling the exception-handler copy of `statement->finalizer` in `compile_stmt`.
2. In `emit_loop_jump`, saved `m_completion_slot` to a hidden local slot before clearing it, running `handler.body`, and restoring `m_completion_slot` on normal completion (popping both the `OpSetLocal` result and the saved slot).
3. Removed the `script_completion_safe` rejection in `can_jump_to_loop` and removed the unused `has_empty_script_completion` helper.
4. Moved the 3 former refusals to `AGREES` with 36 new script-completion cases in `tools/conformance/verify_bytecode_agreement.py` and added `tests/suites/1369-script-try-jump-completion.cpp`.

## How it was verified

Verified against Node v22.22.3, Litebird's AST interpreter, and Litebird's bytecode VM using `make verify-bytecode` (`1007/1007 agree`, `10/10 still refused, 0 no longer refused`), `make -j2 suite SUITE=tests/suites/1369-script-try-jump-completion.cpp` (plus updated suites `592`, `623`, `637`, `692` and existing suites `259`, `601`, `908`, `936`, `958`, `1312`), and all 11 non-skipped PR CI jobs on commit `9a37b253d` (run `51258659167`). Full sanitizer jobs run in the landing lot; local `make -j2 asan-suite` was not run in the sandbox. Differential testing also surfaced an unrelated pre-existing bug in `JsEval.cpp::exec_switch` (filed separately as `docs/tasks/1369-switch-break-through-finally-loses-completion.md`).

## What is still open

- The 10 remaining `REFUSES` entries in `tools/conformance/verify_bytecode_agreement.py`.
- `docs/tasks/1369-switch-break-through-finally-loses-completion.md` (`JsEval.cpp::exec_switch` losing completion across nested `try`/`finally` when `break` exits the `switch`).
