# Phase 1519: VM `delete`/`in`/`instanceof`, optional chaining, spread calls, rich object literals, and global semantics

**Finding:** [1519](../findings/1519-vm-delete-optional-spread-and-objects.md)
**Task:** `docs/tasks/the-bytecode-vm-has-a-differential-oracle-since-phase-259.md` (`ROADMAP.md` Wave 2, row 7)
**Test suite:** `tests/suites/1519-vm-delete-optional-spread-and-objects.cpp`

## Summary

Compiles ECMAScript `delete`, `in`, and `instanceof`, short-circuiting optional chains (`?.`, `?.[k]`, `?.()`, `delete a?.b`), spread call/method/constructor arguments (`f(...args)`, `o.m(...args)`, `new C(...args)`), rich object literals (computed keys converted before values, methods, getters/setters with `SetFunctionName`, and `{ __proto__: val }`), top-level script strictness, global `const` immutability, and unified `Window`/`globalThis` global-binding descriptors in the bytecode VM and compiler.

## Changes

- **`include/litebird/js/OpCode.hpp`**, **`src/js/Bytecode.cpp`**:
  - Added 13 opcodes with terminal-safe disassembly: `OpInitConstGlobal`, `OpObjectDefineNamed`, `OpObjectDefineAccessor`, `OpObjectSetProto`, `OpToPropertyKey`, `OpIn`, `OpInstanceOf`, `OpDeleteProperty`, `OpDeleteIndex`, `OpDeleteGlobal`, `OpCallSpread`, `OpCallMethodSpread`, and `OpConstructSpread`.
- **`include/litebird/js/BytecodeCompiler.hpp`**, **`src/js/BytecodeCompiler.cpp`**:
  - Propagated `Program::is_strict` onto top-level scripts (`m_is_strict` / `m_function->is_strict`), checked constant pool bounds (`> 255`), and emitted `OpInitConstGlobal` after `OpSetGlobal` in `compile_binding` so destructured global `const` declarations initialize before becoming read-only.
  - Added `in` (`OpIn`) and `instanceof` (`OpInstanceOf`), as well as `delete` (`OpDeleteProperty`, `OpDeleteIndex`, `OpDeleteGlobal`, `OpTrue` for `delete this` / non-references, `OpFalse` for locals / upvalues / NFE self names, and `compile_optional_delete` for `delete a?.b`).
  - Added `compile_in_chain`, `emit_nullish_short_circuit`, `compile_call_args`, and `compile_call` for `OptionalChainExpr`, optional/non-optional dotted/indexed/call chains, receiver-preserving `o?.m()` / `o.m?.()` calls, and spread argument evaluation into a packed arguments array (`OpCallSpread`, `OpCallMethodSpread`, `OpConstructSpread`).
  - Enabled rich `ObjectLiteralExpr` compilation (`OpToPropertyKey` before property values, `OpObjectDefineNamed` for methods and anonymous functions, `OpObjectDefineAccessor` for getters/setters, `OpObjectSetProto` for uncomputed non-shorthand `__proto__`), keeping `uses_super` methods/accessors and `> 255`-property literals refused (`> 255` property guard checked ahead of chunk constant additions).
- **`include/litebird/js/VM.hpp`**, **`src/js/VM.cpp`**:
  - Tracked prior vs. active `m_lexical_globals` (`is_const`), `m_nonconfigurable_globals`, and `m_global_object` `lookup_fallback` lookups; unified script `global_vars` on `m_global_object` (non-configurable writable own properties) and added strict-mode `ReferenceError` / global `const` `TypeError` checks in `OpSetGlobal`.
  - Implemented `OpInitConstGlobal`, `OpIn`, `OpInstanceOf`, `OpDeleteProperty`/`OpDeleteIndex`/`OpDeleteGlobal` (using `js_delete_refusal_message`), `OpCallSpread`/`OpCallMethodSpread`/`OpConstructSpread` (handling `> 255` spread arguments and keeping `JsValue` elements GC-rooted on `m_stack`), and `OpToPropertyKey`/`OpObjectDefineNamed`/`OpObjectDefineAccessor`/`OpObjectSetProto` (using `js_defined_name`).
  - Fixed `OpObjectSpread` to keep both `target` (`peek(1)`) and `source` (`peek(0)`) rooted on `m_stack` across `copy_data_properties` getters/GC and refreshed `frame = &m_frames.back()` after helper calls that can re-enter `m_frames`.
- **`src/js/JsEval.cpp`**, **`src/js/JsInterpreter.cpp`**:
  - Exported `js_defined_name` and `js_delete_refusal_message`.
  - Updated `JsInterpreter::eval_bytecode` and `m_global_object`'s `lookup_fallback`/`assign_hook` so only `"this"` and lexical globals live in `VM::globals()` while `var`s, implicit globals, and builtins resolve uniformly through `m_global_object` and `m_global_env`.
- **`tools/conformance/bytecode_super_test.cpp`**, **`tools/conformance/verify_bytecode_agreement.py`**:
  - Updated `bytecode_super_test` so `"class A{m(){delete x.y}}"` verifies `OP_DELETE_PROPERTY` (not `OP_DELETE_SUPER`) and property deletion while keeping `class A{m(){super.x}}` refused.
  - Added `52` differential oracle witnesses covering `delete`, `in`, `instanceof`, optional chaining, spread calls/constructors, rich object literals, strict globals, and global `const` (`1172 → 1224` agreeing, `6/6` still refused).

## Verification

- `make -j2 suite SUITE=tests/suites/1519-vm-delete-optional-spread-and-objects.cpp` and `SUITE=tests/suites/1345-both-contexts-set-line-dashes.cpp`: passed.
- `make -j2 verify-bytecode`: `bytecode_super_test` (`5 parsed method bodies + ordinary delete compiled; super.x refused`), `test_bytecode_probe`, and `verify_bytecode_agreement.py` (`1224/1224 agree`, `6/6 still refused`, `0 failure(s)`), plus `python3 tools/conformance/test_bytecode_probe.py ./build/bytecode_probe --node`.
- `make test`: all `1341` engine test suites and `114` cross-origin checks passed.
- `make -j2 js-conformance`, `make dom-conformance`, `make url-conformance`, `make conformance`, `make wpt`, `make verify-gc-stress`, `make gc-oracle`, `make verify-bytecode-terminal-safety`, `make verify-js-error-terminal-safety`, `make verify-promise-iterators`, `make verify-collection-iterators`: `1202/1203 (99.9%)` JS conformance (`90/90` Everyday probe, `0` crashes/timeouts), `678/678 (100.0%)` DOM conformance, `1188/1188 (100.0%)` URL conformance, `1973/1973 (100.0%)` tree construction, `19612/20800` WPT subtests in `507` files (`0` unlisted failures), `31/31` JS + `678/678` DOM GC stress (`0` differences), `gc-oracle` (`831 -> 831`), `10/10` bytecode terminal safety, `6/6` JS error terminal safety, `34/34` promise iterators, `34/34` collection iterators.
- ASan/UBSan (`-fsanitize=address,undefined`, `BUILD_DIR=build-asan`, `ASAN_OPTIONS=detect_leaks=0`): `verify-bytecode` (`1224/1224 agree`, `6/6` refused), `test_bytecode_probe --node`, `bytecode_super_test`, `asan-js` (`1201/1203`, `0` crashes/timeouts), `asan-dom` (`678/678` DOM, `1188/1188` URL), `verify-bytecode-terminal-safety` (`10/10`), `verify-js-error-terminal-safety` (`6/6`), `verify-promise-iterators` (`34/34`), `verify-collection-iterators` (`34/34`), `gc-oracle` (`831 -> 831`), `39` targeted VM suites (`detect_leaks=0`), plus suites `1345`, `1519`, `1540`, `908`, `936`, and `1485` linked standalone against `build-asan` engine objects and run under `detect_leaks=1` (`0` leaks/errors). (`make asan-unit` is left for CI on `>4` GiB runners.)
