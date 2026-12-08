# Finding 936 — the VM skipped block and catch TDZ, hoisted functions only in switches, and wrapped 8-bit literal counts

Phase 936; agent Pipit.

## What was wrong

Only `switch` statements predeclared `lexical_decls` in TDZ (`OpMarkTDZ`) and
hoisted `functions` in the bytecode compiler. Blocks, function bodies, `for` heads,
scripts, and destructuring `catch` parameters lacked predeclared TDZ and function
hoisting, forcing `BytecodeCompiler` to keep `43` lexical-shadow and catch-default/computed-key
cases in `REFUSES`, mis-scope early `let`/`const` accesses to outer bindings, and miss
function-body/block/script hoisting. Independently, `ArrayLiteralExpr`, non-spread
`ObjectLiteralExpr`, `CallExpr`, `NewExpr`, and `TaggedTemplateExpr` cast sizes > 255
with `static_cast<uint8_t>`, silently compiling 256-element arrays as `[]`.

## What changed

`BytecodeCompiler` now uses parser `lexical_decls` and `functions` via
`instantiate_scope_lexicals` to mark `let`/`const` slots in TDZ on entry (and on
loop re-entry) across blocks, function bodies, and `for` heads, hoist functions across
blocks, function bodies, and scripts, predeclare destructuring `catch` parameter names
in TDZ outside `handler`'s own block scope so catch defaults and computed keys evaluate
in parameter scope with `IteratorClose` and `ReferenceError` enforcement matching the
tree-walker, remove `m_array_catch_names` / `allow_catch_shadow`, and guard `> 255`
literal/call/tagged-template counts as compiler refusals.

## Verification

- `make verify-bytecode`: **930/930 agree, 13/13 still refused** (`43` former refusals
  moved to `AGREES`, plus `28` new Node-checked witnesses; `0` failures).
- `python3 tools/conformance/verify_bytecode_agreement.py --self-test` and
  `python3 tools/conformance/test_bytecode_probe.py build/bytecode_probe --node`:
  both pass.
- `make -j2 test`: **890 engine suites** and **114 cross-origin checks** pass,
  including `tests/suites/936-the-vm-enforces-block-and-catch-tdz.cpp` and updated
  suites `613`, `622`, `634`, `637`, `648`, `650`, `666`, `678`, and `908`.
- `make -j2 js-conformance`: **90/90** everyday probe and **1154/1158** full corpus.
- `make verify-bytecode-terminal-safety`: **10/10** checks pass.
- ASan/UBSan (`make -j2 asan-suite` on all `10` suites, `build-asan/bytecode_super_test`,
  `verify_bytecode_agreement.py build-asan/bytecode_probe`, and
  `test_bytecode_probe.py build-asan/bytecode_probe --node`): all pass (`930/930` agree).

## Still open

The `13` remaining `REFUSES` cases (super in methods, `[...[3]]` array spread, direct
`eval` in destructuring catch, closures in `catch`/`finally`, script handler jumps),
destructuring assignments, destructuring `for…of`/`for…in` loop heads, object
accessors/methods, and Annex B.3.3 block-function promotion (not implemented in AST)
remain open.
