# Phase 1312 — the bytecode VM captures enclosing locals in closures

## What changed

The bytecode compiler and VM now support lexical closures over enclosing
locals (including block `let`/`const`, function parameters, function `var`,
hoisted sibling/self functions, and multi-level nested capture) and named
function expression self-references, without modifying `Heap.cpp` or
`JsValue.cpp`:

- **Opcodes** (`include/litebird/js/OpCode.hpp`, `src/js/Bytecode.cpp`):
  added `OpClosure`, `OpGetUpvalue`, `OpGetUpvalueChecked`, `OpSetUpvalue`,
  `OpSetUpvalueChecked`, and `OpCloseUpvalues`, plus disassembly formatting.
  Non-capturing functions keep emitting `OpConstant`.
- **Upvalue cells and GC rooting** (`include/litebird/js/VM.hpp`,
  `src/js/VM.cpp`):
  each closure created by `OpClosure` is a fresh `JsValue` with an own
  non-enumerable `"__upvalues__"` array of GC-managed `JsValue::make_object()`
  cells. `VM::m_open_upvalues` tracks open cells sorted ascending by
  `stack_slot` (storing index-based `frame_idx`, `stack_slot`, and
  `local_slot` so vector reallocation never invalidates entries) and is
  deduplicated on `capture_upvalue`. Open reads/writes access the live stack
  slot and frame TDZ/const bits; `close_upvalues(from_slot)` snapshots
  `"__v__"`, `"__tdz__"`, and `"__const__"` onto each cell with
  `PropertyMap::Writable`. An RAII `VmRootGuard` in `VM::interpret()` registers
  `m_stack`, `m_object_patterns`, and `m_open_upvalues` as GC roots so
  automatic collection inside `run()` cannot collect open cells.
  `close_upvalues` runs on `OpCloseUpvalues`, `OpReturn`, `catch` handler
  unwinding, `call_compiled()` exception unwinding, and `interpret()` exit.
- **Compiler** (`include/litebird/js/BytecodeCompiler.hpp`,
  `src/js/BytecodeCompiler.cpp`):
  added `Local::is_captured`, `UpvalueDesc`, `m_parent`, `m_is_strict`,
  `m_upvalues`, `add_upvalue`, `resolve_upvalue`, `emit_upvalue_get`,
  `emit_upvalue_set`, `is_self_name`, `has_captured_local_from`, and
  `emit_close_upvalues_from`. Removed `reject_enclosing_local` and
  `m_pending_locals`, pre-allocating slots for all hoisted functions in
  `instantiate_scope_lexicals` before compiling any body so sibling and self
  references capture real slots. Identifier reads, plain/compound assignments,
  update expressions, and non-declaring `for-of` targets resolve as
  `local -> upvalue -> self (slot 0) -> global`. Checked upvalue reads enforce
  TDZ even under `typeof x`. Sloppy writes to a named function expression's
  `self` binding leave the RHS value on the stack without mutating slot 0;
  strict-mode `self` writes remain refused. `OpCloseUpvalues` is emitted in
  `end_scope()`, `emit_loop_jump()`, and `ReturnStmt` unwinding (before
  `OpSetLocal` overwrites `target.locals`).

## Kept out of scope

- Functions inside `catch` or `finally` remain guarded by
  `m_catch_depth || m_finalizer_depth` (covered by existing refusal checks in
  suites `456`, `464`, `908`, and `936`).
- Per-iteration `for (let ...)` loop bindings and strict-mode assignment to a
  named function expression's own name remain refused.

## Verification

- `make verify-bytecode` moves all 18 Phase-958 closure and named-function-
  expression cases from `REFUSES` to `AGREE` (**968/968 agree, 13 refused**).
- `tests/suites/958-vm-refuses-closures-and-block-functions-hoist.cpp` flips
  its 20 closure/NFE assertions from `refused_with_ast` to `agree` and keeps
  the strict-mode self-assignment check.
- `tests/suites/1312-vm-captures-closures-in-upvalues.cpp` verifies open and
  closed upvalues, shared mutable state, multi-level forwarding, TDZ/`const`
  (including `typeof` and RHS evaluation order), `for-of` writes, loop/return/
  finally/exception closing, recursive distinct frames, GC rooting, native
  callback capture, hoisted mutual recursion, named function expression
  self-references, disassembly, and retained refusals.

Described alongside [finding 1312](../findings/1312-vm-closures-and-upvalues.md).
