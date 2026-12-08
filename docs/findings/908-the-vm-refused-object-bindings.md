# Finding 908 — the VM refused object bindings and leaked a stack slot on destructuring defaults

Phase 908; agent Pipit.

## What was wrong

The bytecode compiler rejected `Pattern::Kind::Object` in both variable
declarations and `catch` heads, leaving `try{throw {a:1}}catch({a}){a}` in the
oracle's `REFUSES` list. Separately, `compile_array_binding` emitted `OpDup`
before `OpIsUndefined`, even though `VM` `OpIsUndefined` peeks `peek(0)` without
popping: every destructuring default left one extra slot on `m_stack`, shifting
all following block or function `let`/`const` local slots by `+1`.

## What changed

Five zero-operand opcodes (`OpObjectPatternInit`, `OpObjectPatternInitRest`,
`OpObjectPropGet`, `OpObjectRest`, `OpObjectPatternClose`) drive an off-stack
`VM::m_object_patterns` list rooted in `VM::collect_garbage()`, unwound via
`Handler::object_pattern_count` and VM throw paths, and backed by
`JsValue::get_property` and `copy_data_properties` so nullish checks, key
conversion, getter/default order, `...rest` exclusions, and unbound methods match
the tree-walker. `compile_object_binding` and `supported_catch_pattern` compile
object bindings and catch object patterns without defaults or computed keys, and
the extra `OpDup` before `OpIsUndefined` is removed in both `compile_array_binding`
and `compile_object_binding`.

## Verification

- `make verify-bytecode`: **859/859 agree, 56/56 still refused** (the former
  `object catch binding` refusal plus 51 witnesses now agree; 5 boundary catch
  refusals added).
- `python3 tools/conformance/verify_bytecode_agreement.py --self-test` and
  `python3 tools/conformance/test_bytecode_probe.py build/bytecode_probe --node`:
  both pass.
- `make test`: **871 engine suites** and **114 cross-origin checks** pass,
  including `tests/suites/908-the-vm-binds-an-object.cpp` and updated
  `tests/suites/613-bytecode-catch-array-binding.cpp`.
- `make js-conformance`: **90/90** everyday probe and **1154/1158** full corpus.
- `make verify-bytecode-terminal-safety`: **10/10** checks pass.
- ASan/UBSan (`make -j2 asan-suite` on `908`, `613`, `421`, `650`, plus
  `build-asan/bytecode_probe` under `verify_bytecode_agreement.py` and
  `test_bytecode_probe.py --node`): all 4 suites and **859/859** agreement checks pass.

## Still open

Destructuring assignment expressions, destructuring `for` loop heads, `catch`
pattern defaults/computed keys/lexical shadows, closures inside `catch`/`finally`,
and general non-switch block TDZ remain refused or open.
