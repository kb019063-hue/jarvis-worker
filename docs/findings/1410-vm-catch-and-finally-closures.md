# Finding 1410: `catch`/`finally` closure refusal hid an `is_captured` clobber in inlined finalizers

## What was wrong

After Phase 1312 added upvalue cells (`OpClosure`/`OpCloseUpvalues`) and unwinding hooks in `VM.cpp` (`OpReturn` and `OpTry` catch handling) and `BytecodeCompiler.cpp` (`end_scope`, `emit_loop_jump`, `ReturnStmt`), `emit_function_value()` still unconditionally rejected every function inside `catch` or `finally` (`m_catch_depth || m_finalizer_depth`).

Enabling those functions also exposed a latent bookkeeping defect in `BytecodeCompiler.cpp`: both `ReturnStmt` and `emit_loop_jump()` saved `const auto saved_locals = m_locals;` before compiling inlined `finally` bodies and assigned `m_locals = saved_locals;` afterwards. If an inlined `finally` captured a local declared in an enclosing block or loop, `resolve_upvalue()` marked `m_locals[k].is_captured = true`, and restoring `saved_locals` silently reset that bit back to `false` so enclosing scopes skipped `OpCloseUpvalues`.

## What changed

1. Removed the `m_catch_depth || m_finalizer_depth` throw in `emit_function_value()`.
2. Merged `m_locals[k].is_captured` back into `saved_locals[k].is_captured` after compiling each inlined finalizer body in both `ReturnStmt` and `emit_loop_jump()`.
3. Moved the 3 `catch`/`finally` closure entries from `REFUSES` to `AGREES` with 35 new witnesses in `tools/conformance/verify_bytecode_agreement.py`, added `tests/suites/1410-vm-catch-and-finally-closures.cpp`, and updated suites `456`, `464`, `582`, `613`, `650`, `908`, `936`, and `1312`.

## How it was verified

Verified against Node v22.22.3, Litebird's AST interpreter, and Litebird's bytecode VM via `verify_bytecode_agreement.py` (`1045/1045 agree`, `7/7 still refused`), 67 differential cases against Node, and standalone suites `1410`, `456`, `464`, `582`, `613`, `650`, `908`, `936`, and `1312` (including disassembly verifying `OP_CLOSE_UPVALUES` emission on an outer block local captured only inside an inlined finalizer).

## What is still open

- 7 `REFUSES` entries remain in `tools/conformance/verify_bytecode_agreement.py`.
