# Phase 1466: ECMAScript numeric, relational, equality, bitwise, nullish operators and BigInt in the bytecode VM

**Finding:** [1466](../findings/1466-vm-ecmascript-operators-and-bigint.md)
**Task:** `docs/tasks/the-bytecode-vm-has-a-differential-oracle-since-phase-259.md` (`ROADMAP.md` Wave 2, row 7)
**Test suite:** `tests/suites/1466-vm-ecmascript-operators-and-bigint.cpp`

## Summary

Aligns the bytecode VM and compiler with the tree-walker and ECMAScript across `+`, loose equality (`==`/`!=`), relational comparisons (`<`/`<=`/`>`/`>=`), unary `-`/`+`/`~`, prefix/postfix `++`/`--`, `-`/`*`/`/`/`%`, exponentiation (`**`), bitwise/shift operators (`&`, `|`, `^`, `<<`, `>>`, `>>>`), nullish coalescing (`??`), compound assignments (`**=`, `&=`, `|=`, `^=`, `<<=`, `>>=`, `>>>=`), logical assignments (`&&=`, `||=`, `??=`), and `BigInt` operands and constants.

## Changes

- **`include/litebird/js/OpCode.hpp`**: Added twelve zero-operand opcodes (`OpPower`, `OpBitAnd`, `OpBitOr`, `OpBitXor`, `OpShiftLeft`, `OpShiftRight`, `OpShiftRightUnsigned`, `OpIncrement`, `OpDecrement`, `OpBitNot`, `OpIsNullish`, `OpToNumeric`) and their `opcode_name()` entries.
- **`src/js/Bytecode.cpp`**: Updated `Chunk::add_constant()` to distinguish `-0.0` from `+0.0` via `std::signbit` and deduplicate `BigInt` constants via `bigint_equal`.
- **`src/js/BytecodeCompiler.cpp`**:
  - Extended `compound_opcode()` and `AssignExpr` to compile `**=`, `&=`, `|=`, `^=`, `<<=`, `>>=`, `>>>=`, plus short-circuiting logical assignments (`&&=`, `||=`, `??=`) over local/upvalue/global identifiers, dotted members, and computed indices without running the RHS or writing back on skip, preserving ungrouped identifier `.name` inference and rejecting unsupported assignment targets.
  - Switched `UpdateExpr` from `OpToNumber` + `OpConstant 1` + `OpAdd`/`OpSubtract` to `OpToNumeric` + `OpIncrement`/`OpDecrement`, and rejected unsupported update targets.
  - Added unary `+` (`OpToNumber`) and `~` (`OpBitNot`) while keeping `void` refused (`tests/suites/727-bytecode-abrupt-checkpoint.cpp`).
  - Added short-circuiting `??` (`OpIsNullish`) and binary `**`, `&`, `|`, `^`, `<<`, `>>`, `>>>`.
- **`src/js/VM.cpp`**:
  - Routed `OpAdd` through `js_add`, `OpEqual`/`OpNotEqual` through `js_loose_equals`, and `OpLess`/`OpLessEqual`/`OpGreater`/`OpGreaterEqual` through `js_less_than` while keeping both operands rooted on `m_stack` and refreshing `frame = &m_frames.back()`.
  - Added `vm_to_numeric` and `vm_apply_numeric_binary` implementing ECMA-262 §13.5.5–§13.5.14 left-then-right `ToNumeric` evaluation and exact `BigInt`/IEEE `Number` arithmetic, bitwise, shift, and exponentiation semantics (`OpPower`, `OpBitAnd`, `OpBitOr`, `OpBitXor`, `OpShiftLeft`, `OpShiftRight`, `OpShiftRightUnsigned`, `OpSubtract`, `OpMultiply`, `OpDivide`, `OpModulo`).
  - Updated `OpNegate` and added `OpBitNot`, `OpIsNullish`, `OpToNumeric`, `OpIncrement`, and `OpDecrement` with `BigInt` and `ToPrimitive(..., Number)` support, stack GC rooting, and `frame` refreshes.
- **`tools/conformance/bytecode_probe.cpp`**, **`tools/conformance/verify_bytecode_agreement.py`**, and **`tools/conformance/test_bytecode_probe.py`**: Tagged `JsType::BigInt` completions as `"bigint"`, verified `BigInt` probe readings against Node v22.22.3, and added 50 differential witnesses (`1074 → 1124` agreeing, `6/6` remaining refused).

## Verification

- `make verify-bytecode`: `1124/1124 agree`, `6/6 still refused`, `0 failure(s)`; `test_bytecode_probe.py --node` passes including `BigInt` completions.
- `make -j2 suite SUITE=tests/suites/1466-vm-ecmascript-operators-and-bigint.cpp`: passed.
- `./build/test_suite`: all `1267` existing suites plus `1466` verified.
