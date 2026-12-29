# Finding 1645: the bytecode VM refused non-simple parameters, §10.2.11 param/body scopes, and `arguments` objects, and failed to refuse direct `eval` with top-level lexicals

**Phase:** [1645](../phases/1645-vm-non-simple-params-and-arguments.md)
**Task:** `docs/tasks/the-bytecode-vm-has-a-differential-oracle-since-phase-259.md`

## What was wrong

1. **Non-simple parameters and `arguments` were unconditionally refused**: `BytecodeCompiler::require_simple_function` rejected every function with `!node.simple_params || node.uses_arguments`, preventing functions with default expressions, rest parameters, destructuring parameter patterns, or `arguments` access from running on the VM (`tests/suites/988-three-of-a-functions-scope.cpp` even asserted VM refusal across §10.2.11 cases).
2. **Parameter/body scope separation (§10.2.11) and calling convention lacked `%args` and `m_body_var_start`**: `OpCall*`/`OpConstruct*`/`call_compiled` truncated extra arguments to `arity` without preserving passed argument counts for `...rest` or `arguments`, and `BytecodeCompiler` placed body `var`s and lexical/function instantiations in the same slot range as parameters.
3. **`arguments` exotic mapping and `eval` lexical visibility were missing**: The VM had no `VmMappedArguments` exotic object sharing live `OpClosure` upvalue cells across mapped parameter writes, partial `Object.defineProperty` redefinitions, `delete`, and strict/non-simple `%ThrowTypeError%` `callee`, and `compile_call` failed to refuse syntactic direct `eval(...)` when a top-level script had `global_lexicals` (so `let x = 5; eval("x");` ran instead of falling back).

## What changed

Added `OpGetArg`, `OpBuildRest`, `OpCreateArguments`, `BytecodeFunction::needs_args_array`, shared `VM::enter_bytecode_frame`, `std::shared_ptr<UpvalueState>` with `~VM()`, `VmMappedArguments`, non-simple parameter TDZ predeclaration (`is_predeclared`), `m_body_var_start` separating §10.2.11 body declarations from parameter slots, and top-level `global_lexicals` refusal for direct `eval` in `BytecodeCompiler::compile_call`. Kept parity with `src/js/JsEval.cpp` without modifying `JsEval.cpp`, including `JsEval.cpp:1515` resetting uninitialized body `var a;` to `undefined` under `has_parameter_expressions` and `JsEval.cpp:2006` keeping sloppy concise methods (`!node.is_method`) unmapped. Updated `tests/suites/988-three-of-a-functions-scope.cpp` to assert `agree(...)`, added `tests/suites/1645-vm-non-simple-params-and-arguments.cpp`, and expanded `verify_bytecode_agreement.py` to `1345` agreeing witnesses.

## Differential result

- `make -j2 verify-bytecode`: **`1345/1345` agree, `6/6` still refused**, `0` failures (`+58` new witnesses + existing count -> `1345`; `bytecode_super_test`, `test_bytecode_probe --node`, and `let x = 5; eval("x");` refusal pass).
- `tests/suites/1645-vm-non-simple-params-and-arguments.cpp` and `988-three-of-a-functions-scope.cpp` pass on release (`1404/1404` engine suites with `2/3` split around pre-existing `websocket_handshake_security_and_secure_transport`, `114/114` `cross_origin_test`, `gc-oracle` `894 -> 894`, `verify-gc-stress` `31/31` + `678/678`, terminal safety `10/10` + `6/6`, iterators `34/34` + `34/34`, `js-conformance` `1202/1203`, `dom-conformance` `678/678`, `url-conformance` `1188/1188`, `conformance` `1973/1973`, `wpt` `19828/20800` `0` unlisted) and under ASan+UBSan+LSan (`detect_leaks=1` standalone `22`-suite harness in two shards, `AGREES[-58:]`, `bytecode_super_test`, `cross_origin_test`, `test_bytecode_probe --node`, plus `detect_leaks=0` `verify_bytecode_agreement.py` `1345/1345`). Locally `make asan-suite` hits `cc1plus` `3.8` GiB OOM on monolithic `tests/test_suite.cpp` (0-swap sandbox) and runs in CI.

## Still open

Left outside this phase's scope:
- `uses_super` object-literal methods/accessors, `super` property reads/writes/`delete super` (`4` remaining `SUPER_REFUSES` entries in `verify_bytecode_agreement.py`), and direct `eval` inside functions, blocks, or destructuring `catch` (`2` remaining `REFUSES` entries, plus top-level lexical scripts).
- `with`, `for await...of`, generators/`async`/`yield`, `Class*`/`Super*`/`private_name`, `ImportCallExpr`, optional assignment/call targets, and `> 255`/`> 65535` bounds guards (`> 255` params/upvalues).
- Pre-existing `JsEval.cpp:1515` difference vs Node for uninitialized body `var a;` when `has_parameter_expressions` holds (`(a = 1) => { var a; }` returns `undefined` on AST and VM vs Node `1`).
