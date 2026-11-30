# Phase 650 — switch case lexicals, TDZ/const enforcement, and jump unwinding

Task: Row 71 (`The bytecode VM has a differential oracle since Phase 259`), clearing
the six remaining `switch` case lexical jump refusals in `tools/conformance/verify_bytecode_agreement.py`.
Finding 650; agent Plover.

## What was wrong

`BytecodeCompiler::compile_switch` previously left `let`, `const`, and `function`
declarations inside `case`/`default` clauses to execute only if their clause was
entered at runtime. Skipping a clause omitted stack local slots (`m_locals`),
broke jump unwinding when `break`/`continue`/`return` exited or bypassed a
`switch` with skipped locals (forcing `Loop::has_case_lexicals` and
`m_inlined_lexical_switch_depth` guards), failed to hoist clause `function`
declarations ahead of clause tests and statements, and left skipped `let`/`const`
bindings out of TDZ (either resolving to outer globals/locals or allowing reads,
`typeof`, and writes without `ReferenceError`). Local `const` bindings (including
`switch` `const`, block/function `const`, destructured `const`, and `for (const ...)`)
also lacked `TypeError` enforcement on reassignment.

## What changed

- **VM & bytecode opcodes (`OpCode.hpp`, `VM.hpp`, `Bytecode.cpp`, `VM.cpp`)**:
  - Added `OpMarkTDZ` (marks a local slot uninitialized and mutable),
    `OpInitLocal` (clears TDZ and marks mutable), `OpInitConstLocal` (clears TDZ
    and marks immutable), `OpGetLocalChecked`, and `OpSetLocalChecked` (enforces
    TDZ `ReferenceError` before `const` `TypeError`, carrying the constant-table
    identifier name and sanitizing it in `Chunk::disassemble_instruction`).
  - Added per-frame `uint64_t tdz_bits[4]` and `uint64_t const_bits[4]` on
    `CallFrame` (matching the 256-local ceiling without changing `JsType` or GC).
- **Switch instantiation & checked bindings (`BytecodeCompiler.hpp`, `BytecodeCompiler.cpp`)**:
  - Updated `Local` with `is_predeclared` and `is_const`, added
    `add_predeclared_local`, `emit_local_get`, `emit_local_set`, and shared
    `emit_function_value` (with chunk constant `>255` bounds checks).
  - Updated `compile_switch`: when `stmt->lexical_decls` or `stmt->functions` is
    non-empty, moves the discriminant into a hidden `disc_slot` at switch scope
    depth, deduplicates and pre-allocates all `stmt->lexical_decls` with
    `OpMarkTDZ`, and hoists `stmt->functions` via `m_hoisted_switch_functions`
    before evaluating `case` test expressions. Duplicate `let`/`const` + `function`
    names resolve consistently with `JsEnvironment::define`.
  - Updated `compile_binding` to initialize predeclared `switch` slots via
    `OpSetLocal` + `OpInitLocal`/`OpInitConstLocal` and mark regular local
    `const` declarations with `OpInitConstLocal`; routed `IdentifierExpr`,
    compound/simple `AssignExpr`, and `UpdateExpr` local reads/writes through
    `emit_local_get`/`emit_local_set`.
  - Removed `Loop::has_case_lexicals` and `m_inlined_lexical_switch_depth` across
    `compile_switch`, `ReturnStmt`, `can_jump_to_loop`, and `emit_loop_jump`, while
    preserving `m_inlined_switch_depth` and `VarDeclStmt`'s `no_switch` guard for
    catch-array shadows.

## Verification

- `make verify-bytecode`: **624/624 agree and 32/32 still refused**. All 6
  switch-lexical jump refusals (`switch removed before inlined finalizer`,
  `finalizer while jump inside switch with skipped local`, `continue from
  finalizer past switch with skipped local`, `switch break from catch with
  skipped case local`, `continue from catch past switch with skipped case local`,
  and `try/finally break inside switch with skipped case local`) plus 33 new
  switch TDZ/`const`/hoisting/unwinding witnesses (`+39` agreements) pass and
  match Node 22.
- `python3 tools/conformance/verify_bytecode_agreement.py --self-test`: 6
  readings pass. `make verify-bytecode-terminal-safety`: 10/10 checks pass.
- `make -j"$(nproc)" all test`: **669 engine suites and 114 cross-origin checks
  pass**. `tests/suites/650-bytecode-switch-lexicals.cpp` covers switch TDZ
  (`typeof`, reads, writes, destructuring defaults, `case` tests, loop re-entry),
  `const` reassignment (`switch`, local/block, destructuring, `for (const ...)`),
  switch `function` hoisting, jump unwinding across lexical switches, checked
  disassembly sanitization, and retained refusals. Obsolete refusal assertions
  were updated in `tests/suites/592-finalizer-break.cpp`,
  `tests/suites/601-inlined-finalizer-jumps.cpp`,
  `tests/suites/623-bytecode-catch-jumps.cpp`, and
  `tests/suites/637-bytecode-handler-jumps.cpp`.
- ASan/UBSan (`build-asan/test_suite` on `650`, `592`, `601`, `623`, `637`, and
  `build-asan/bytecode_probe` across all 624+32 oracle cases): all pass.
- `make check-numbers check-suites`, `python3 tools/ci/check_docs.py`, and
  `python3 tools/ci/check_rows.py`: all pass.

## Still open

Non-switch block TDZ, script-level top-level `const`/`let` bindings in
`m_globals`, closures in `catch`/`finally`, catch-array shadows inside switches
or inlined switch finalizers, labelled jumps, and script-level loop/switch jumps
with non-empty expression completions remain refused or out of scope.
