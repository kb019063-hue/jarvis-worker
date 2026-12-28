# Phase 1369: script-level `break`/`continue` across `try`/`catch`/`finally` preserve completion values

## What was wrong

`BytecodeCompiler::can_jump_to_loop` refused script-level `break` and `continue` jumps that unwound a `try`/`catch`/`finally` handler whenever the enclosing loop or switch body could produce an expression completion (guarded by `has_empty_script_completion` and `Loop::script_completion_safe`). Three cases stayed in `REFUSES` in `tools/conformance/verify_bytecode_agreement.py`.

Two concrete completion-slot bugs in `src/js/BytecodeCompiler.cpp` blocked removing that guard:

1. In `BytecodeCompiler::emit_loop_jump`, an inlined `finally` handler ran directly without saving, clearing, and restoring `m_completion_slot`. A finalizer completing normally (e.g. `while (true) { 1; try { 2; break } finally { 3 } }`) would have overwritten the arm's completion (`2`) with `3`.
2. In `BytecodeCompiler::compile_stmt` for `TryStmt`, the exception-handler copy of the finalizer did not call `emit_empty_completion()` before compiling the finalizer body, so a `break`/`continue` inside an exception-triggered finalizer (e.g. `while (true) { 1; try { 2; throw 9 } finally { break } }`) would have leaked `2` instead of returning `undefined`.

## What changed

- `src/js/BytecodeCompiler.cpp`:
  - In `compile_stmt` (`TryStmt`), call `emit_empty_completion()` before compiling the exception-handler copy of `statement->finalizer`.
  - In `emit_loop_jump`, when `handler.body` is inlined and `m_completion_slot >= 0`, save `m_completion_slot` into a hidden local slot, call `emit_empty_completion()`, compile `handler.body`, restore `m_completion_slot` on normal completion, and pop both the `OpSetLocal` result and the saved slot.
  - Removed the `script_completion_safe` refusal from `can_jump_to_loop` and deleted the now-unused `has_empty_script_completion` helper (leaving `BytecodeCompiler.hpp` untouched).
- `tools/conformance/verify_bytecode_agreement.py`: moved the 3 former script-jump `REFUSES` entries to `AGREES` and added 36 additional cases covering normal finalizers, exception-handler finalizers, `catch` arms, nested `try`/`catch`/`finally`, `while`/`do-while`/`for`/`for-of`/`switch`, `continue` and `break`, destructuring catches, and `gc()` inside finalizers.
- `tests/suites/1369-script-try-jump-completion.cpp`: standalone unit suite asserting tree-walker and VM agreement across those cases plus object-completion survival across `gc()`.
- `tests/suites/592-finalizer-break.cpp`, `tests/suites/623-bytecode-catch-jumps.cpp`, `tests/suites/637-bytecode-handler-jumps.cpp`, `tests/suites/692-bytecode-try-completion.cpp`: moved the 3 formerly refused script-expression-completion cases to `agree(..., "undefined")` (keeping the labelled-break refusal in suite 637).
- `docs/tasks/1369-switch-break-through-finally-loses-completion.md`: follow-up task recording a pre-existing `exec_switch` completion bug found during differential testing against Node v22.22.3.

## How it was verified

- Before the fix: `make verify-bytecode` printed `968/968 agree`, `13/13 still refused, 0 no longer refused`, `verify_bytecode_agreement: 0 failure(s)`.
- After the C++ fix (before moving the 3 `REFUSES` entries): `make verify-bytecode` flagged all 3 cases as `AGREES NOW` (`10/13 still refused, 3 no longer refused`).
- After updating `verify_bytecode_agreement.py`, suite 637, and adding suite 1369:
  - `make verify-bytecode`: `1007/1007 agree`, `10/10 still refused, 0 no longer refused`, `verify_bytecode_agreement: 0 failure(s)`.
  - `make -j2 suite SUITE=tests/suites/1369-script-try-jump-completion.cpp`: `1 suite(s) passed`.
  - `make -j2 suite SUITE=tests/suites/637-bytecode-handler-jumps.cpp`: `1 suite(s) passed` (plus suites 259, 592, 601, 623, 692, 908, 936, 958, and 1312 all passed).
  - `python3 tools/ci/check_suites.py` and `python3 tools/ci/check_docs.py --base origin/main`: `0 failure(s)`.
  - `make -j2 build/litebird`: built cleanly (zero warnings in `src/js/BytecodeCompiler.cpp`).
  - All 11 non-skipped PR CI jobs passed on commit `9a37b253d` (run `51258659167`, including `Build & unit tests`); full sanitizer jobs run in the landing lot. Local `make test` timed out at 300 s and `make -j2 asan-suite` was not run in the sandbox.

## What is still open

- The 10 remaining `REFUSES` entries in `tools/conformance/verify_bytecode_agreement.py` (4 `SUPER_REFUSES`, `rest spread source`, 2 direct-`eval` catch-local cases, and 3 `catch`/`finally` closure cases).
- The pre-existing tree-walker (`JsEval.cpp::exec_switch`) bug where `switch (1) { case 1: try { 10; break } finally { try { 20 } finally { 30 } } }` returns `undefined` instead of `10` (and `20` when the inner finalizer breaks), documented in `docs/tasks/1369-switch-break-through-finally-loses-completion.md`.
- Note: V8 / Node v22.22.3 itself returns `1` on `try { while (true) { try { 1; break } finally { throw 'X' } } } catch (e) {}` where ECMA-262 §14.15.3 specifies `undefined`; both Litebird's AST interpreter and VM return `undefined`.
