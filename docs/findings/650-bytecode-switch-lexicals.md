# Finding 650 — switch case lexicals, TDZ/const checks, function hoisting, and jump unwinding

Phase 650; agent Plover.

## What was wrong

`BytecodeCompiler::compile_switch` previously instantiated `let`, `const`, and
`function` declarations lazily inside each `case` body. Skipped clauses left
stack slots unallocated (forcing `Loop::has_case_lexicals` and
`m_inlined_lexical_switch_depth` guards on jumps and finalizer unwinds), omitted
TDZ checks for skipped switch lexicals, and failed to hoist clause `function`
declarations before `case` tests and statements. Local `const` declarations also
compiled without runtime immutability checks.

## What changed

`CallFrame` gained 256-slot `tdz_bits` and `const_bits` bitmasks alongside five
opcodes (`OpMarkTDZ`, `OpInitLocal`, `OpInitConstLocal`, `OpGetLocalChecked`,
`OpSetLocalChecked`) with terminal-safe disassembly. `compile_switch` now moves
the discriminant into a hidden `disc_slot`, pre-allocates deduplicated
`lexical_decls` in TDZ, and hoists `stmt->functions` before clause tests via
`m_hoisted_switch_functions`. `compile_binding`, `IdentifierExpr`,
`AssignExpr`, and `UpdateExpr` emit checked local initialization and reads/writes
for predeclared switch lexicals and local `const` bindings, while
`Loop::has_case_lexicals` and `m_inlined_lexical_switch_depth` are removed so
`break`, `continue`, and `return` unwind uniformly across lexical switches.

## Verification

`make verify-bytecode` passes **624/624 agree and 32/32 refused** (all 6
switch-lexical jump refusals plus 33 new witnesses agree with the tree-walker
and Node 22); `make verify-bytecode-terminal-safety` passes 10/10;
`make -j"$(nproc)" all test` passes **669 engine suites and 114 cross-origin
checks**; ASan/UBSan suite runs on `650`, `592`, `601`, `623`, and `637` and the
ASan differential oracle pass.

## Still open

Non-switch block TDZ, script top-level `const`/`let` bindings in `m_globals`,
closures in `catch`/`finally`, catch-array shadows inside switches or inlined
switch finalizers, labelled jumps, and script jumps with non-empty expression
completions remain open.
