# Phase 908 — the VM binds an object

Task: Row 98 (`The bytecode VM has a differential oracle since Phase 259`), moving the
`object catch binding` refusal out of `REFUSES` and compiling object binding
patterns in declarations and `catch` heads.
Finding 908; agent Pipit.

## What was wrong

The bytecode compiler previously rejected every `Pattern::Kind::Object` in both
`compile_pattern` (`Unsupported destructuring pattern`) and `supported_catch_pattern`
(`Unsupported catch pattern`), leaving `try{throw {a:1}}catch({a}){a}` in
`tools/conformance/verify_bytecode_agreement.py`'s `REFUSES` list alongside
general object destructuring declarations (`var`/`let`/`const`). An earlier
bug also affected `compile_array_binding`: it emitted `OpDup` before
`OpIsUndefined`, even though `VM` `OpIsUndefined` peeks `peek(0)` and pushes a
boolean without popping. Every default expression in a function or block
`let`/`const` array destructuring left an extra slot on `m_stack`, shifting all
subsequent `m_locals` indices by `+1` and breaking local reads after any default.

## What changed

- **Object-pattern opcodes (`include/litebird/js/OpCode.hpp`, `src/js/VM.cpp`, `include/litebird/js/VM.hpp`)**:
  - Added five zero-operand opcodes (`OpObjectPatternInit`, `OpObjectPatternInitRest`,
    `OpObjectPropGet`, `OpObjectRest`, `OpObjectPatternClose`), all handled by the
    existing 0-operand disassembly path in `src/js/Bytecode.cpp`.
  - Added `VM::ObjectPatternState` (`source`, `used`, `track_used`) held on
    `VM::m_object_patterns`, checked for null/undefined via `OpObjectPatternInit` /
    `OpObjectPatternInitRest` (`TypeError` before key evaluation), rooted through
    `VM::collect_garbage()`, and unwound symmetrically on normal close and on
    abrupt throws in `interpret`, `call_compiled`, `run`'s catch block, and
    `Handler::object_pattern_count`.
  - `OpObjectPropGet` keeps the raw computed key on `m_stack` while invoking
    `js_to_property_key` and `source.get_property(prop_key)` on a local copy of
    `source` (safe against GC and nested destructuring inside getters, and keeping
    extracted methods unbound without `this`), pops the key, pushes the read value,
    and appends the property key to `used` when tracking `...rest`.
  - `OpObjectRest` moves `state.used` out of the pattern state, creates and roots a
    new object on `m_stack`, and delegates own enumerable property copying and
    key exclusion to the tree-walker's `copy_data_properties`.
- **Compiler object bindings, catch support, and default stack-leak fix (`include/litebird/js/BytecodeCompiler.hpp`, `src/js/BytecodeCompiler.cpp`)**:
  - Implemented `compile_object_binding` for shorthand, renamed, string/numeric,
    computed (including `Symbol`), nested array/object, default (only on
    `undefined`, preserving anonymous function `name` inference via `elem.target`),
    and `...rest` elements.
  - Extended `supported_catch_pattern` and `TryStmt` catch handling to admit
    object catch patterns without defaults or computed keys alongside catch
    array bindings, sharing `m_array_catch_*` frame depth tracking and unwind
    cleanup while keeping defaults, computed keys, direct `eval`, closures, and
    lexical shadows explicitly refused.
  - Removed the spurious `OpDup` before `OpIsUndefined` in both
    `compile_array_binding` and `compile_object_binding` so `m_stack` stays
    aligned with `m_locals` after defaults.

## Verification

- `make verify-bytecode`: **859/859 agree and 56/56 still refused** (down `1`
  existing refusal `try{throw {a:1}}catch({a}){a}`, plus `51` new agreeing
  witnesses and `5` new guarded catch-object refusals), `0` failures.
- `python3 tools/conformance/verify_bytecode_agreement.py --self-test`: passed
  (`18` readings and refusal classification).
- `python3 tools/conformance/test_bytecode_probe.py build/bytecode_probe --node`:
  passed against Node `v22.22.3`.
- `make suite SUITE="tests/suites/908-the-vm-binds-an-object.cpp tests/suites/613-bytecode-catch-array-binding.cpp tests/suites/421-the-vm-binds-an-array.cpp tests/suites/650-bytecode-switch-lexicals.cpp tests/suites/747-a-duplicate-lexical-declaration-is-a-syntax-error.cpp"`:
  all 5 suites passed; `tests/suites/908-the-vm-binds-an-object.cpp` checks
  object destructuring, catch object bindings, defaults, slot alignment, GC
  rooting, abrupt evaluation order, opcode disassembly, early syntax errors,
  and retained refusals.
- `make test`: **871/871 engine suites** and **114/114 cross-origin checks** passed.
- `make js-conformance`: **90/90** everyday probe and **1154/1158** full JS
  conformance (`0` crashes, `0` timeouts).
- `make verify-bytecode-terminal-safety`: **10/10** checks pass.
- ASan/UBSan (`make -j2 asan-suite SUITE="tests/suites/908-the-vm-binds-an-object.cpp tests/suites/613-bytecode-catch-array-binding.cpp tests/suites/421-the-vm-binds-an-array.cpp tests/suites/650-bytecode-switch-lexicals.cpp"`,
  plus `build-asan/bytecode_probe` across `verify_bytecode_agreement.py` and
  `test_bytecode_probe.py --node`): all 4 suites pass; **859/859 agree and
  56/56 still refused**, 0 failures.
- `python3 tools/ci/check_suites.py`, `python3 tools/ci/check_docs.py --base origin/main`,
  `make check-numbers`: passed.

## Still open

Destructuring assignment expressions (`({a} = o)`), `for…of` / `for…in`
destructuring loop heads, defaults and computed keys in `catch` patterns,
lexical shadows of object catch bindings, object-literal accessors/methods,
and general closures/TDZ in non-switch blocks remain out of scope or refused.
