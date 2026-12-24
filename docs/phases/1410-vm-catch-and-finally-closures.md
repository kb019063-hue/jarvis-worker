# Phase 1410: functions and closures inside `catch` and `finally`

## What changed

`src/js/BytecodeCompiler.cpp`:

1. Removed the leftover `if (m_catch_depth || m_finalizer_depth)` guard in `emit_function_value()`. Phase 1312 already added `OpClosure`, `OpCloseUpvalues`, and upvalue unwinding on `OpReturn` (`VM.cpp`), `OpTry` exception unwinding (`VM.cpp`), `end_scope()`, `emit_loop_jump()`, and `ReturnStmt`.
2. Preserved `is_captured` flags when restoring `saved_locals` after compiling inlined finalizers in both `ReturnStmt` and `emit_loop_jump()`. Without this, a variable declared in an enclosing block or loop that was captured *only* inside an inlined `finally` had its `is_captured` bit cleared when `m_locals = saved_locals` ran, causing the enclosing `end_scope()` to skip `OpCloseUpvalues`.

## Oracle and tests

- `tools/conformance/verify_bytecode_agreement.py`: moved the 3 `catch`/`finally` closure entries from `REFUSES` to `AGREES` and added 35 regression cases covering simple/array/object/default/rest `catch` captures, shared mutations, escapes across `throw`/`return`/`break`/`continue`, exception-path finalizers, nested `try`/`catch`/`finally`, TDZ, Annex B hoisting, named function expressions, GC rooting, and outer `is_captured` preservation across inlined finalizers.
- `tests/suites/1410-vm-catch-and-finally-closures.cpp`: standalone regression suite including disassembly check verifying `OP_CLOSE_UPVALUES` is emitted when an inlined finalizer captures an outer block local.
- Updated refusal assertions in existing suites `456`, `464`, `582`, `613`, `650`, `908`, `936`, and `1312` to assert AST/VM agreement on the newly supported cases while retaining the still-refused cases (`eval` in destructuring `catch`, per-iteration `for (let)`, strict NFE self-write).

## Verification

- `python3 tools/conformance/verify_bytecode_agreement.py build/bytecode_probe`: `1045/1045 agree`, `7/7 still refused, 0 no longer refused, 0 failure(s)`.
- Differential torture checks against Node v22.22.3: 67/67 valid cases agree across Node, AST tree-walker, and bytecode VM.
- Standalone suites `1410`, `456`, `464`, `582`, `613`, `650`, `908`, `936`, and `1312` verified locally.
- `python3 tools/ci/check_suites.py` and `python3 tools/ci/check_docs.py --base origin/main`: `0 failure(s)`.

## What is still open

- The 7 remaining `REFUSES` entries in `tools/conformance/verify_bytecode_agreement.py` (4 `SUPER_REFUSES`, `rest spread source`, and 2 direct-`eval` destructuring-`catch` cases).
