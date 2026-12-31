# Finding 1593: the bytecode VM lacked `for...in`, per-iteration lexical loops, labelled jumps, destructuring assignment, strict NFE writes, and `void`

**Phase:** [1593](../phases/1593-vm-loops-labels-destructuring-nfe-void.md)
**Task:** `docs/tasks/the-bytecode-vm-has-a-differential-oracle-since-phase-259.md`

## What was wrong

1. **Loop heads and `for...in` were restricted**: `BytecodeCompiler` refused `for...in`, `let`/`const` bindings in `for`/`for...in`/`for...of` heads, and destructuring patterns in loop headers, leaving per-iteration closure capture (`for (let i = 0; ...)` / `for (const x of ...)`) unsupported.
2. **Labelled statements and block/label script completion diverged**: `LabeledStmt` and labelled `break`/`continue` threw unsupported in the compiler, while non-owning `BlockStmt` / `LabeledStmt` completion values could fail to propagate or restore cleanly when breaking past nested blocks, labels, and `try`/`catch`/`finally` (and `OpSetLiteralSlot`'s 3-byte encoding lacked its own disassembly branch in `Chunk::disassemble_instruction`).
3. **Destructuring assignments were unimplemented**: Assignment patterns (`[a, b.c = 1, ...r] = v`, `({a: x[k], ...rest} = v)`) threw unsupported instead of validating nullish/iterable sources, evaluating computed target bases/keys left to right, and closing iterators on abrupt completion.
4. **Strict NFE writes and strict property stores diverged, and `void` was refused**: Strict assignments/updates/logical-assignments to a named function expression's own binding threw an internal compiler error instead of emitting runtime `TypeError` (with `||=`/`??=` short-circuiting), strict `OpSetProperty`/`OpSetIndex` silently ignored failed writes to read-only properties, `close_upvalues` did not preserve closed `__tdz__`/`__const__` flags uniformly, and `UnaryExpr::Op::Void` threw unsupported.

## What changed

Added `OpForInInit`/`OpForInStep`/`OpForInClose`, `OpThrowTypeError`, explicit `OpSetLiteralSlot` disassembly, `js_for_in_keys`, `ForInState` handler/exception unwinding, `CompletionUnwinder` (`RestoreFrame`/`SettleTry`) and `emit_settle_completion` aligned with `stmt_owns_completion`, lexical/destructuring `for`/`for...in`/`for...of` loop heads with per-iteration closure cloning, `m_pending_labels` + `Loop::labels` labelled `break`/`continue`, `compile_assign_pattern` (`compile_array_assign`/`compile_object_assign` with `push_assign_target`/`store_assign_target`), strict `OpSetProperty`/`OpSetIndex` checks with stack-rooted base/value and `frame` refreshes, `emit_self_write_noop_or_throw` with `OpThrowTypeError`, and `UnaryExpr::Op::Void`. Updated affected suites (`446`, `637`, `727`, `908`, `958`, `1312`, `1466`, `1485`, `1519`), added `tests/suites/1593-vm-loops-labels-destructuring-nfe-void.cpp`, and expanded `verify_bytecode_agreement.py` by `62` witnesses.

## Differential result

- `make -j2 verify-bytecode`: **`1286/1286` agree, `6/6` still refused**, `0` failures (`+62` Phase 1593 witnesses; `bytecode_super_test` and `python3 tools/conformance/test_bytecode_probe.py ./build/bytecode_probe --node` pass).
- `tests/suites/1593-vm-loops-labels-destructuring-nfe-void.cpp` passes alongside `446`, `637`, `650`, `682`, `692`, `727`, `908`, `936`, `958`, `1312`, `1369`, `1410`, `1429`, `1466`, `1485`, `1519`, `1597`, and `1603` on release and standalone ASan+UBSan+LSan (`detect_leaks=1`), plus `AGREES[-62:]` (`62/62` under `detect_leaks=1`), `verify_bytecode_agreement.py ./build-asan/bytecode_probe` (`1286/1286`, `6/6` refused under `detect_leaks=0`), `asan-js` (`1201/1203`), `asan-dom` (`678/678`, `1188/1188` URL), `1384/1384` release engine suites (with `2/3` split around `websocket_handshake_security_and_secure_transport`), `114/114` `cross_origin_test` (release and `detect_leaks=1`), terminal safety (`10/10`, `6/6`), `gc-oracle` (`862 -> 862`), `verify-gc-stress` (`31/31` + `678/678`), `js-conformance` (`1202/1203`), `dom-conformance` (`678/678`), `url-conformance` (`1188/1188`), `conformance`, and `wpt` (`19735/20800`, `0` unlisted).

## Still open

Left outside this phase's scope:
- `uses_super` object-literal methods/accessors, `super` property reads/writes/`delete super` (`4` remaining `SUPER_REFUSES` entries in `verify_bytecode_agreement.py`), and direct `eval` inside destructuring `catch` (`2` remaining `REFUSES` entries).
- `with`, `for await...of`, generators/`async`/`yield`, non-simple parameters, `arguments`, private member access/assign/update/delete, optional assignment/call targets, and chunk/literal/local/upvalue/jump `> 255`/`> 65535` bounds guards.
- Pre-existing `LITEBIRD_SUITE_SHARD=2/3` unsplit `ESRCH` mutex abort at `websocket_handshake_security_and_secure_transport` after `987-event-and-eventtarget-are-worker-globals`.
