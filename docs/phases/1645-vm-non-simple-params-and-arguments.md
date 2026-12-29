# Phase 1645: VM non-simple parameters, §10.2.11 parameter/body scopes, and `arguments` objects

**Finding:** [1645](../findings/1645-vm-non-simple-params-and-arguments.md)
**Task:** `docs/tasks/the-bytecode-vm-has-a-differential-oracle-since-phase-259.md` (`ROADMAP.md` Wave 2, row 7)
**Test suite:** `tests/suites/1645-vm-non-simple-params-and-arguments.cpp`

## Summary

Compiles ECMAScript non-simple parameter lists (default expressions with TDZ and inferred function names, rest parameters, and array/object destructuring parameter patterns with iterator closing and prototype-index immunity), ECMA-262 §10.2.11 parameter/body scope separation (`has_parameter_expressions`), and mapped/unmapped `arguments` exotic objects (including partial `Object.defineProperty` redefinitions, strict/non-simple `%ThrowTypeError%` `callee`, sloppy concise methods, and arrow lexical `arguments` capture) in the bytecode VM while explicitly refusing direct `eval` when top-level script lexicals are present.

## Changes

- **`include/litebird/js/OpCode.hpp`**, **`src/js/Bytecode.cpp`**:
  - Added `OpGetArg` (`args_slot`, `arg_index`), `OpBuildRest` (`args_slot`, `start_index`), and variable-length `OpCreateArguments` (`args_slot`, `flags`, `map_count`, `map_slots...`) with disassembly support.
- **`include/litebird/js/Bytecode.hpp`**:
  - Added `BytecodeFunction::needs_args_array` (`!simple_params || uses_arguments`) so simple functions without `arguments` avoid allocating an argument pack array.
- **`include/litebird/js/VM.hpp`**, **`src/js/VM.cpp`**:
  - Extracted shared `VM::enter_bytecode_frame` used by `OpCall`, `OpCallSpread`, `OpCallMethod`, `OpCallMethodSpread`, `OpConstruct`, `OpConstructSpread`, and `VM::call_compiled` (`JsValue::construct` passes `new_target ? new_target : this`), packing `passed` arguments into `"%args"` before stack truncation whenever `needs_args_array` is set.
  - Implemented `OpGetArg` and `OpBuildRest` reading `elems` directly from `"%args"` (immune to `Array.prototype`/`Object.prototype` indexed getters/setters).
  - Replaced `VM::m_open_upvalues` with `std::shared_ptr<UpvalueState>` (`open` + `stack` pointer cleared in `~VM()`) and added `VmMappedArguments` (`JsExotic`) sharing `capture_upvalue` cells with `OpClosure`, tracing `m_cells` via `heap.mark_held_value`, supporting partial `Object.defineProperty` unmapping/redefinition, `delete`, `Object.freeze`, writable/configurable sloppy `callee`, and non-simple/strict `%Function.prototype%` `"caller"` `%ThrowTypeError%` `callee`.
- **`include/litebird/js/BytecodeCompiler.hpp`**, **`src/js/BytecodeCompiler.cpp`**:
  - Relaxed `require_simple_function` to refuse only `is_generator || is_async`, enforced `<= 255` parameters and `<= 255` upvalues, set `arity` to `params.size()` for `simple_params` else `0` (preserving `BytecodeFunction::length = node.length`), and predeclared unique non-simple parameter bindings in TDZ at depth `0` cleared by `compile_pattern(..., JsDeclKind::Let)` (`is_predeclared`).
  - Added `m_body_var_start` (`node.has_parameter_expressions ? m_locals.size() : 1`) so `node.var_names`, `resolve_var_local`, and `instantiate_scope_lexicals` isolate body `var`/`let`/`const`/Annex B `function` bindings from parameter slots under §10.2.11 without altering `JsEval.cpp`.
  - Updated `compile_call` so direct `eval(...)` is refused when `!m_function->global_lexicals.empty()` in addition to function/local scopes.
- **Tests & Differential Oracle (`tools/conformance/verify_bytecode_agreement.py`, `tests/suites/*`)**:
  - Updated `tests/suites/988-three-of-a-functions-scope.cpp` lines `14..38` from `refused_with_ast` to `agree(...)` and added `tests/suites/1645-vm-non-simple-params-and-arguments.cpp` (`vm_non_simple_params_and_arguments`).
  - Added `58` witnesses (`+1` mapped-`arguments` GC witness + `57` non-simple param/scope/`arguments` witnesses, `59` added minus `1` pre-existing check count adjustment -> `1286 -> 1345` agreeing) to `verify_bytecode_agreement.py`.

## Verification

- Release build (`make -j2 all`, `build/{litebird,bytecode_probe,bytecode_super_test,cross_origin_test,test_suite}`):
  - `make -j2 suite SUITE=tests/suites/1645-vm-non-simple-params-and-arguments.cpp` and `SUITE=tests/suites/988-three-of-a-functions-scope.cpp`: passed.
  - `make -j2 verify-bytecode`: `bytecode_super_test` (`5 parsed method bodies + ordinary delete compiled; super.x refused`), `test_bytecode_probe`, and `verify_bytecode_agreement.py` (`1345/1345 agree`, `6/6 still refused`, `0 failure(s)`), plus `python3 tools/conformance/test_bytecode_probe.py ./build/bytecode_probe --node` and `./build/bytecode_probe -e 'let x = 5; eval("x");'` (`vm compile-error`).
  - Engine test suite (`./build/test_suite`): `LITEBIRD_SUITE_SHARD=0/3` (`468/468`), `1/3` (`468/468`), `one_suite.py` on `websocket_handshake_security_and_secure_transport` (`1/1`), `LITEBIRD_SUITE_SHARD=1/2 LITEBIRD_SUITE_CUTS=websocket_upgrade_sends_and_stores_cookies` (`283/283`), plus `0/3` re-run after final suite edit (`468/468`, completing `1404/1404` suites) and `./build/cross_origin_test` (`114/114`). (Unsplit `LITEBIRD_SUITE_SHARD=2/3` aborts on pre-existing `websocket_handshake_security_and_secure_transport`.)
  - `make gc-oracle` (`894 -> 894`, `13810` swept), `make verify-gc-stress` (`3/3` controls, `31/31` JS x 3 seeds, `678/678` DOM), `make verify-bytecode-terminal-safety` (`10/10`), `make verify-js-error-terminal-safety` (`6/6`), `make verify-promise-iterators` (`34/34`), `make verify-collection-iterators` (`34/34`), `make js-conformance` (`1202/1203`, `90/90` Everyday), `make dom-conformance` (`678/678`, `68/68`), `make url-conformance` (`1188/1188`), `make conformance` (`1973/1973`), and `make wpt` (`19828/20800` in `507` files, `0` unlisted failures).
  - `python3 tools/ci/check_suites.py --base origin/main`, `python3 tools/ci/check_numbers.py` (`0` failures), `python3 tools/ci/check_docs.py --base origin/main` (`0` failures), and `python3 tools/ci/check_ci_parts.py`.
- ASan/UBSan (`-fsanitize=address,undefined`, `BUILD_DIR=build-asan`, built with `-j1` on `3.9` GiB / `0`-swap sandbox):
  - `detect_leaks=1`: `./build-asan/bytecode_super_test`, `./build-asan/cross_origin_test` (`114/114`), `python3 tools/conformance/test_bytecode_probe.py ./build-asan/bytecode_probe --node`, `./build-asan/bytecode_probe -e 'let x = 5; eval("x");'`, all `58` new `AGREES[-58:]` cases (`58/58`), `22` VM/scope/arguments suites (`446`, `602`, `637`, `650`, `682`, `692`, `727`, `908`, `936`, `938`, `950`, `958`, `988`, `1312`, `1369`, `1410`, `1429`, `1466`, `1485`, `1519`, `1593`, `1645`) linked standalone against `build-asan` objects in two shards (`[0..11)` and `[11..22)`), plus standalone `1645` re-run after final suite edit: all passed with `0` leaks/errors.
  - `ASAN_OPTIONS=detect_leaks=0`: `python3 tools/conformance/verify_bytecode_agreement.py ./build-asan/bytecode_probe` (`1345/1345 agree`, `6/6 still refused`). (`make asan-suite` hit `cc1plus` `3.8` GiB OOM compiling monolithic `tests/test_suite.cpp` locally and is left to CI.)
