# Phase 936 — the VM enforces block and catch TDZ

Task: Row 100 (`The bytecode VM has a differential oracle since Phase 259`), removing
`43` lexical-TDZ and catch-default/computed-key refusals from `REFUSES` and
enforcing block, function-body, `for`-head, and destructuring `catch` parameter
TDZ alongside block, function-body, and script function hoisting in the bytecode
compiler.
Finding 936; agent Pipit.

## What was wrong

Block, function-body, `for`-head, and destructuring `catch` scopes previously had
no predeclared lexical TDZ or hoisted `function` initialization in the bytecode
compiler:

- Only `switch` statements predeclared `lexical_decls` (`OpMarkTDZ`) and hoisted
  `functions`. Inside blocks (`BlockStmt`), function bodies, `for (let/const ...)`
  headers, and top-level scripts, `let`/`const` bindings were allocated lazily at
  their declaration statements (`is_predeclared = false`) and emitted raw `OpGetLocal`
  / `OpSetLocal` without TDZ checks. Earlier reads or assignments either resolved an
  outer variable/global instead of throwing `ReferenceError`, or skipped TDZ checks on
  compound/update writes and `typeof`.
- Because block scopes lacked predeclared TDZ, `BytecodeCompiler` explicitly refused
  almost every lexical shadow inside a destructuring `catch` (`try{throw [1]}catch([a]){{let a=3}}`
  vs `{a;let a=3}`, `{const a=a}`, destructuring patterns, elisions, rest patterns,
  and `{let {a}={a:2};a}`), `for (let a=3;...)` inside destructuring catch, and every
  `catch` pattern containing defaults or computed property keys.
- `ArrayLiteralExpr`, non-spread `ObjectLiteralExpr`, `CallExpr`, `NewExpr`, and
  `TaggedTemplateExpr` cast counts with `static_cast<uint8_t>` without checking for
  `> 255`, silently wrapping large literals/call counts (e.g., 256-element arrays
  compiled as 0 elements).

## What changed

- **Scope TDZ and function hoisting (`include/litebird/js/BytecodeCompiler.hpp`, `src/js/BytecodeCompiler.cpp`)**:
  - Added `instantiate_scope_lexicals(const std::vector<std::string>&, const std::vector<const FunctionDeclStmt*>&, bool hoist_functions)`
    using the parser's `lexical_decls` and `functions` metadata on `BlockStmt`,
    `FunctionNode::body`, `Program`, and `ForStmt::init` lexical bindings.
  - Predeclared lexical slots emit `OpMarkTDZ` on entry (including on every loop
    re-entry across `continue`/`break` and skipped `if`/`switch` paths) and use
    `OpGetLocalChecked`, `OpSetLocalChecked`, `OpInitLocal`, and `OpInitConstLocal`
    via `compile_binding`.
  - Hoisted `FunctionDeclStmt` bindings at entry to blocks, function bodies (shadowing
    formal parameters and pre-initialized before `var`), and script top-level (keeping
    script completion value unchanged via `FunctionDeclStmt` skipping hoisted entries),
    and kept duplicate sloppy block functions overwriting in source order to match
    the tree-walker (`JsEval.cpp`).
- **Destructuring `catch` defaults, computed keys, and shadows (`src/js/BytecodeCompiler.cpp`, `include/litebird/js/BytecodeCompiler.hpp`)**:
  - Removed the `has_default` / `computed_key` restriction from `supported_catch_pattern`.
  - In `TryStmt`, when a destructuring `catch` parameter exists, the thrown value is
    stored in a hidden temporary local outside the catch parameter scope, parameter
    names are predeclared in TDZ outside `handler`'s own `BlockStmt` scope, and
    `m_array_catch_depth` guards direct `eval` during `compile_pattern(*param, JsDeclKind::Let)`
    and `handler` so defaults evaluate against the outer scope (hitting parameter TDZ
    and running `IteratorClose` cleanly on abrupt throws) while nested block shadows
    predeclare their own inner TDZ slots independently of the catch binding.
  - Removed the obsolete block/catch-shadow refusal guards (`m_array_catch_names` and
    `allow_catch_shadow`) and kept closures inside `catch`/`finally` and array spread
    literals explicitly refused.
- **8-bit opcode bounds guards (`src/js/BytecodeCompiler.cpp`)**:
  - Added explicit `"not supported by the bytecode compiler"` guards for `> 255` elements,
    properties, call/constructor arguments, and tagged-template parts/substitutions in
    `ArrayLiteralExpr`, non-spread `ObjectLiteralExpr`, `CallExpr`, `NewExpr`, and
    `TaggedTemplateExpr` (using `emit_constant` in `TaggedTemplateExpr`).
- **Oracle and suite updates (`tools/conformance/verify_bytecode_agreement.py`, `tools/conformance/test_bytecode_probe.py`, `tests/suites/936-*.cpp`, `tests/suites/{613,622,634,637,648,650,666,678,908}*.cpp`)**:
  - Moved all `43` newly agreeing `REFUSES` cases to `AGREES`, added `28` new
    TDZ/hoisting/catch-default/GC/iterator witnesses (`930` agreeing, `13` still refused),
    updated `test_bytecode_probe.py`'s refusal gate witness to `[...[3]]`, updated
    refusal assertions across affected suites, and added `tests/suites/936-the-vm-enforces-block-and-catch-tdz.cpp`.

## Verification

- `make verify-bytecode`: **930/930 agree and 13/13 still refused** (`43` former
  refusals moved to `AGREES`, plus `28` new witnesses checked against Node `v22.22.3`),
  `0` failures; `bytecode_super_test` (`5` compiled, `2` refused) passes.
- `python3 tools/conformance/verify_bytecode_agreement.py --self-test`: passed
  (`18` readings and refusal classification).
- `python3 tools/conformance/test_bytecode_probe.py build/bytecode_probe --node`:
  passed against Node `v22.22.3`.
- `make -j2 suite SUITE="tests/suites/936-the-vm-enforces-block-and-catch-tdz.cpp tests/suites/613-bytecode-catch-array-binding.cpp tests/suites/622-catch-array-shadowing.cpp tests/suites/634-catch-destructuring-shadow.cpp tests/suites/637-bytecode-handler-jumps.cpp tests/suites/648-catch-shadow-elisions.cpp tests/suites/650-bytecode-switch-lexicals.cpp tests/suites/666-catch-rest-shadow.cpp tests/suites/678-const-catch-shadow.cpp tests/suites/908-the-vm-binds-an-object.cpp"`:
  all `10` suites passed.
- `make -j2 test`: **890/890 engine suites** and **114/114 cross-origin checks** passed.
- `make -j2 js-conformance`: **90/90** everyday probe and **1154/1158** full JS
  conformance (`29` files, `0` crashes, `0` timeouts).
- `make verify-bytecode-terminal-safety`: **10/10** checks pass.
- ASan/UBSan (`make -j2 asan-suite` on the same `10` suites, plus
  `build-asan/bytecode_super_test`, `verify_bytecode_agreement.py build-asan/bytecode_probe`,
  and `test_bytecode_probe.py build-asan/bytecode_probe --node`): all `10` suites,
  **930/930** agreement checks (`13/13` refused), and Node-checked probe tests pass.

## Still open

The `13` remaining `REFUSES` cases (`4` `SUPER_REFUSES`, `1` array spread `[...[3]]`,
`2` direct `eval` inside destructuring `catch`, `3` closures inside `catch`/`finally`,
`3` non-empty script jump completions in `catch`/`finally`), destructuring assignments,
destructuring `for…of`/`for…in` loop heads, object literal accessors/methods, and
non-statement implicit function completion mismatches remain open.
