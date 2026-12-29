# Phase 1593: VM `for...in`, lexical/pattern loops, per-iteration closures, labels, destructuring assignment, strict NFE writes, and `void`

**Finding:** [1593](../findings/1593-vm-loops-labels-destructuring-nfe-void.md)
**Task:** `docs/tasks/the-bytecode-vm-has-a-differential-oracle-since-phase-259.md` (`ROADMAP.md` Wave 2, row 7)
**Test suite:** `tests/suites/1593-vm-loops-labels-destructuring-nfe-void.cpp`

## Summary

Compiles ECMAScript `for...in`, lexical (`let`/`const`) and destructuring `for`/`for...in`/`for...of` loop heads with per-iteration closure bindings, labelled statements and labelled `break`/`continue` (plus ECMA-262 completion settling across nested blocks, labels, and `try`/`catch`/`finally`), nested array/object destructuring assignments, strict-mode named-function-expression (NFE) self-writes and strict read-only property/index assignments, and `void` in the bytecode VM and compiler.

## Changes

- **`include/litebird/js/OpCode.hpp`**, **`src/js/Bytecode.cpp`**:
  - Added `OpForInInit`, `OpForInStep`, `OpForInClose`, and `OpThrowTypeError` with terminal-safe disassembly.
  - Added explicit 3-byte `OpSetLiteralSlot` disassembly (`slot=<n> tag=<n>`).
- **`include/litebird/js/JsOps.hpp`**, **`src/js/JsOps.cpp`**, **`src/js/JsEval.cpp`**:
  - Exported `js_for_in_keys(const JsValue&)` (enumerable own keys first, shadowing non-cross-origin, non-string prototypes with cross-origin integer-key filtering).
  - Exported `stmt_owns_completion` (`false` only for `BlockStmt` and `LabeledStmt`, aligning abrupt/label/block completion semantics between `JsEval` and `BytecodeCompiler`).
- **`include/litebird/js/VM.hpp`**, **`src/js/VM.cpp`**:
  - Added `ForInState`, `VM::m_for_in_states`, `Handler::for_in_count`, `OpForInInit`/`OpForInStep`/`OpForInClose`, and exception/handler/`interpret()`/`call_compiled()` unwinding cleanup.
  - Implemented `OpThrowTypeError`, enforced strict-mode `TypeError` (`set_refusal_text`) in `OpSetProperty` and `OpSetIndex` while keeping both base and value GC-rooted on `m_stack` and refreshing `frame = &m_frames.back()`, and froze `__tdz__`/`__const__` flags when `close_upvalues` closes live upvalue cells.
- **`include/litebird/js/BytecodeCompiler.hpp`**, **`src/js/BytecodeCompiler.cpp`**:
  - Implemented `for...in`, `ForStmt` lexical `let`/`const` head scoping and per-iteration closure cloning (`ForLoop` / `ForEachStmt`) with `emit_close_upvalues_from`, and destructuring `ForEachStmt` targets (`var`, `let`, `const`, and assignment expressions).
  - Added `m_pending_labels`, `Loop::{is_for_in,is_label,labels,unwinder_depth}`, `emit_settle_completion`, `CompletionUnwinder` (`RestoreFrame`/`SettleTry`), and `emit_unwind_completions` so labelled/unlabelled `break` and `continue` unwind completion state, block scopes, upvalues, `for...in` cursors, `for...of` iterators, and `try`/`catch`/`finally` handlers in order.
  - Added `compile_assign_pattern`, `compile_array_assign`, `compile_object_assign`, `push_assign_target`, `store_assign_target`, and `emit_assign_identifier` for nested array/object destructuring assignments (evaluating bases/computed keys before writes, closing iterators on abrupt completion, and keeping optional/private targets refused).
  - Implemented `emit_self_write_noop_or_throw(name)` (`OpThrowTypeError` with `"Cannot assign to read only property '<name>' of object '#<Object>'"` in strict mode, silent no-op in sloppy mode after RHS evaluation with short-circuit support for `||=`/`??=`) and `UnaryExpr::Op::Void`.
- **Tests & Differential Oracle (`tools/conformance/verify_bytecode_agreement.py`, `tests/suites/*`)**:
  - Added `tests/suites/1593-vm-loops-labels-destructuring-nfe-void.cpp` (`vm_loops_labels_destructuring_nfe_void`) and updated `tests/suites/{446,637,727,908,958,1312,1466,1485,1519}-*.cpp` where old compiler refusals or pre-fix strict/disassembly assumptions were exercised.
  - Added `62` witnesses to `verify_bytecode_agreement.py` (`1224 -> 1286` agreeing, `6/6` remaining refused: `4` `delete super` entries and `2` direct `eval` in catch entries).

## Verification

- Release build (`make -j2 all`, `build/{bytecode_probe,bytecode_super_test,cross_origin_test,test_suite}`):
  - `make -j2 suite SUITE=tests/suites/1593-vm-loops-labels-destructuring-nfe-void.cpp`, `SUITE=tests/suites/1597-the-tagged-templates-object.cpp`, `SUITE=tests/suites/1603-accessor-fields-desugar-to-a-backing-field-and-pair.cpp`: all passed.
  - `make -j2 verify-bytecode`: `bytecode_super_test` (`5 parsed method bodies + ordinary delete compiled; super.x refused`), `test_bytecode_probe`, and `verify_bytecode_agreement.py` (`1286/1286 agree`, `6/6 still refused`, `0 failure(s)`), plus `python3 tools/conformance/test_bytecode_probe.py ./build/bytecode_probe --node`.
  - Engine test suite (`./build/test_suite` via `LITEBIRD_SUITE_SHARD=0/3` `462`, `1/3` `461`, and split `2/3` `177 + 1 + 283 = 461` plus `one_suite.py` for `websocket_handshake_security_and_secure_transport`): all `1384/1384` suites passed, plus `./build/cross_origin_test` (`114/114`). (Unsplit `LITEBIRD_SUITE_SHARD=2/3` hits a pre-existing `ESRCH` mutex abort at `websocket_handshake_security_and_secure_transport` after `987-event-and-eventtarget-are-worker-globals`.)
  - `make verify-bytecode-terminal-safety` (`10/10`), `make verify-js-error-terminal-safety` (`6/6`), `make gc-oracle` (`862 -> 862`, `13810` swept), `make verify-promise-iterators` (`34/34`), `make verify-collection-iterators` (`34/34`), `make verify-gc-stress` (`31/31` JS + `678/678` DOM, `3/3` controls), `make js-conformance` (`1202/1203`, `90/90` Everyday), `make dom-conformance` (`678/678`), `make url-conformance` (`1188/1188`), `make conformance`, and `make wpt` (`19735/20800` in `507` files, `0` unlisted failures).
  - `python3 tools/ci/check_suites.py` (`994` files), `python3 tools/ci/check_numbers.py` (`0` failures), `python3 tools/ci/check_docs.py --base origin/main` (`0` failures).
- ASan/UBSan (`-fsanitize=address,undefined`, `BUILD_DIR=build-asan`, built with `-j1` on `4` GiB sandbox):
  - `detect_leaks=1`: `./build-asan/bytecode_super_test`, `python3 tools/conformance/test_bytecode_probe.py ./build-asan/bytecode_probe --node`, all `62` new `AGREES[-62:]` cases via `./build-asan/bytecode_probe`, `19` targeted VM/merge suites linked standalone against `build-asan` engine objects (`446`, `637`, `650`, `682`, `692`, `727`, `908`, `936`, `958`, `1312`, `1369`, `1410`, `1429`, `1466`, `1485`, `1519`, `1593`, `1597`, `1603`), and `tests/cross_origin_windows.cpp` (`114/114`) passed with `0` leaks/errors.
  - `ASAN_OPTIONS=detect_leaks=0`: `verify_bytecode_agreement.py ./build-asan/bytecode_probe` (`1286/1286 agree`, `6/6 still refused`), `verify_bytecode_terminal.py` (`10/10`), `verify_js_error_terminal.py` (`6/6`), `gc-oracle` (`862 -> 862`, `13810` swept), `collections-iterators` (`34/34`), `async` (`34/34`), `make asan-js` (`1201/1203`, `90/90` Everyday), `make asan-dom` (`678/678` DOM, `1188/1188` URL). (`make asan-unit` is left for CI on `>4` GiB runners.)
