# Finding 1466: the bytecode VM routed ECMAScript operators through host conversions and lacked BigInt/bitwise/exponentiation/nullish/logical-assign support

**Phase:** [1466](../phases/1466-vm-ecmascript-operators-and-bigint.md)
**Task:** `docs/tasks/the-bytecode-vm-has-a-differential-oracle-since-phase-259.md`

## What was wrong

1. **Silent VM/tree-walker divergences on existing opcodes**: `VM.cpp` did not call the shared abstract operations in `JsOps.hpp`, instead using host `JsValue::to_number()` and `JsValue::to_string()` across `OpAdd`, `OpSubtract`, `OpMultiply`, `OpDivide`, `OpModulo`, `OpEqual`, `OpNotEqual`, `OpLess`, `OpLessEqual`, `OpGreater`, `OpGreaterEqual`, and `OpNegate`. That produced silent mismatches on string comparisons (`"10" < "2"` gave `false`), loose equality (`null == undefined` gave `false`, `null != undefined` gave `true`, `1 == true` gave `false`, `0n == ""` gave `false`, `1e21 == 1000000000000000000000n` gave `false`), non-numeric conversions (`undefined - 1` gave `-1` instead of `NaN`, `"abc" * 2` gave `0` instead of `NaN`, `Symbol("a") - 1` did not throw `TypeError`), and `BigInt` (`100000000000000000000n + 1n`, `7n / 3n`, `-1n`, `9007199254740993n > 9007199254740992`, `1n + 1`, `let a = 10n; a += 5n`).
2. **Update coercion threw on BigInt**: `UpdateExpr` emitted `OpToNumber`, throwing `TypeError: Cannot convert a BigInt value to a number` on `++x` / `o.n++` when holding a `BigInt`.
3. **Missing operators and BigInt oracle tagging**: `BytecodeCompiler.cpp` refused `**`, `??`, `&`, `|`, `^`, `<<`, `>>`, `>>>`, unary `+`, `~`, and all assignments except `=`, `+=`, `-=`, `*=`, `/=`, `%=`. `Chunk::add_constant` omitted `BigInt` deduplication and signed-zero sign checks, and `bytecode_probe.cpp` reported `JsType::BigInt` as `"unknown"`.

## What changed

`VM.cpp` now routes `OpAdd`, `OpEqual`/`OpNotEqual`, and relational opcodes through `js_add`, `js_loose_equals`, and `js_less_than`, and executes all binary/unary numeric, bitwise, shift, exponentiation, and `UpdateExpr` operations via ECMAScript `ToNumeric` (`vm_to_numeric` / `OpToNumeric` / `OpIncrement` / `OpDecrement`) with exact `BigInt` dispatch, left-before-right conversion order, GC stack rooting, and `frame = &m_frames.back()` refreshes. `BytecodeCompiler.cpp` compiles unary `+`/`~`, `??`, `**`, `&`/`|`/`^`/`<<`/`>>`/`>>>`, all compound assignments, and short-circuiting logical assignments (`&&=`, `||=`, `??=`) while keeping `void` refused (`727`). `Chunk::add_constant`, `bytecode_probe.cpp`, `test_bytecode_probe.py`, and `verify_bytecode_agreement.py` handle `BigInt` constants and `"bigint"` type tags.

## Differential result

- `make verify-bytecode`: **`1124/1124` agree, `6/6` still refused**, `0` failures.
- All 50 new `AGREES` cases and 38 typed completions in `test_bytecode_probe.py --node` match Node v22.22.3 verbatim.
- `tests/suites/1466-vm-ecmascript-operators-and-bigint.cpp` passes alongside the unit suite.

## Remaining pre-existing VM gaps noted

Left untouched outside this phase's scope:
- Top-level script `const` bindings still store to `OpSetGlobal` without write-protection checks (block/function/closure `const` bindings enforce `TypeError`).
- Named function expressions `(function named(){})` leave `.name` empty in `emit_function_value()`.
- `in` / `instanceof`, `void` (`727`), `delete`, `for...in`, and the 6 `REFUSES` cases remain uncompiled.
