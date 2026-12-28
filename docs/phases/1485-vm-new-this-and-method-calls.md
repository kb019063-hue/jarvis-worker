# Phase 1485: VM constructors (`new`, `new.target`), `this`, receiver-preserving calls, and function semantics

**Finding:** [1485](../findings/1485-vm-new-this-and-method-calls.md)
**Task:** `docs/tasks/the-bytecode-vm-has-a-differential-oracle-since-phase-259.md` (`ROADMAP.md` Wave 2, row 7)
**Test suite:** `tests/suites/1485-vm-new-this-and-method-calls.cpp`

## Summary

Adds `new` / `[[Construct]]`, `new.target`, lexical and receiver-bound `this`, receiver-preserving method and tagged-template calls, per-evaluation function objects with standard metadata (`length`, `name`, `prototype`, strict `arguments`/`caller`), `SequenceExpr`, and `Window`/`globalThis` global resolution to the bytecode VM and compiler.

## Changes

- **`include/litebird/js/OpCode.hpp`**, **`src/js/Bytecode.cpp`**: Added `OpCallMethod` (`OP_CALL_METHOD`) and `OpConstruct` (`OP_CONSTRUCT`) with operand disassembly (`args=N`).
- **`include/litebird/js/Bytecode.hpp`**, **`src/js/BytecodeCompiler.cpp`**:
  - Extended `BytecodeFunction` with `length`, `is_arrow`, `is_strict`, `is_constructor`, `is_method`, `is_async`, `is_generator`, source slice fields, and `global_lexicals`; kept function `chunk` constants pure (`fd.realm = nullptr`, no heap cell or properties on the template) and always emitted `OpClosure`.
  - Reserved `"this"` and `"%new.target"` local slots for non-arrow functions, lifted the `uses_new_target` compiler refusal, handled `NewTargetExpr`, `SequenceExpr`, and `VarDeclStmt`/`ObjectLiteralExpr` `name_hint` inference, stopped implicit `ExprStmt` completion inside functions (`if (is_last && !m_is_function)`), and added `> 255` constant index guards and `Optional`/`Private` member guards.
  - Emitted `OpCallMethod` (pushing `[receiver, callee, args...]`) for dotted, bracketed, and parenthesized member calls and tagged templates, and `OpConstruct` for `NewExpr` (while continuing to refuse spread arguments).
  - Recorded script `functions` in `global_vars` and top-level `lexical_decls` in `global_lexicals`.
- **`include/litebird/js/VM.hpp`**, **`src/js/VM.cpp`**:
  - Extended `VM::call_compiled` and `OpCall`/`OpCallMethod` to bind `this` (`undefined` in strict mode, global `this` when nullish in sloppy mode, `js_to_object` boxing for sloppy primitive receivers) and `%new.target`, skipping them for arrows, while `OpCallMethod` shrinks extra argument slots before `arity`-padding to `undefined`.
  - Added `OpConstruct` via `js_construct(ctor, args)` with `m_stack` GC rooting and `m_frames` refresh; created per-evaluation function objects in `OpClosure` (stack-rooted before creating `prototype`, `length`, `name`, sloppy `arguments`/`caller`, and `__upvalues__`).
  - Added optional `VM::m_global_object` (rooted in `collect_garbage()` and `VmRootGuard`), `VM::lookup_global_property()`, `m_lexical_globals`, and `OpGetGlobal`/`OpGetGlobalChecked`/`OpSetGlobal` integration with `m_global_object` (refreshing `frame = &m_frames.back()` after getter/setter calls).
- **`include/litebird/js/JsValue.hpp`**, **`src/js/JsValue.cpp`**, **`src/js/JsOps.cpp`**, **`include/litebird/js/JsInterpreter.hpp`**, **`src/js/JsEval.cpp`**, **`src/js/JsInterpreter.cpp`**:
  - Extended `JsValue::FunctionCaller`, `js_is_constructor`, `js_construct`, `property_cell`, `prototype` implicit lookup, `to_string`, `set_refusal_object_name`, `call_legacy_function`, `eval_super_call`, and `eval_tagged_template` (for computed `o[k]\`...\``) to support bytecode functions alongside AST functions.
  - Updated `JsInterpreter::compile_to_bytecode` to keep a shared source string alive for `FunctionNode`, `JsInterpreter::eval_bytecode` to clear stale `VM::init_builtins()` stubs, pass `m_global_object`, and synchronize `global_lexicals` back to `m_global_env`, and `m_global_object`'s `lookup_fallback`/`assign_hook` to bridge live VM globals safely via `m_alive` and `is_lexical_global`.
- **`tools/conformance/verify_bytecode_agreement.py`**: Added 48 differential witnesses (`1124 → 1172` agreeing, `6/6` remaining refused).

## Verification

- `make -j2 verify-bytecode`: `bytecode_super_test` (`5` parsed method bodies, `2` negative controls refused), `test_bytecode_probe` (`7` completion, `38` typed, `26` numeric-sign, `30` lossless, `5` conversion failures), and `verify_bytecode_agreement.py` (`1172/1172 agree`, `6/6 still refused`, `0 failure(s)`).
- `make -j2 suite SUITE=tests/suites/1485-vm-new-this-and-method-calls.cpp`: passed.
- `make -j2 test`: all `1287` engine test suites and `114` cross-origin checks passed.
- `make -j2 js-conformance`, `make dom-conformance`, `make url-conformance`, `make conformance`, `make wpt`, `make verify-gc-stress`, `make gc-oracle`, `make verify-bytecode-terminal-safety`, `make verify-js-error-terminal-safety`, `make verify-promise-iterators`, `make verify-collection-iterators`: `1202/1203 (99.9%)` JS conformance (`90/90` Everyday probe, `0` crashes/timeouts), `678/678 (100.0%)` DOM conformance, `1188/1188 (100.0%)` URL conformance, `1973/1973 (100.0%)` tree construction, `12082/12630` WPT subtests (`0` unlisted failures), `31/31` JS + `678/678` DOM GC stress (`0` differences), `10/10` bytecode terminal safety, `6/6` JS error terminal safety, `34/34` promise iterators, `34/34` collection iterators.
- ASan/UBSan (`-fsanitize=address,undefined`, `BUILD_DIR=build-asan`, `ASAN_OPTIONS=detect_leaks=0`): `verify-bytecode` (`1172/1172 agree`, `6/6` refused), `js-conformance` (`1202/1203`), `verify-bytecode-terminal-safety` (`10/10`), `verify-promise-iterators` (`34/34`), `verify-collection-iterators` (`34/34`), plus `tests/suites/1485-vm-new-this-and-method-calls.cpp` compiled standalone against `build-asan` engine objects (also passing with leak detection enabled). (`make asan-suite` timed out compiling the full `test_suite.cpp` translation unit in the 3.8 GiB sandbox; CI runs the full sanitizer unit suites.)
