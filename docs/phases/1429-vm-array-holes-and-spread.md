# Phase 1429: array literal holes and spread in the bytecode VM

**Finding:** [1429](../findings/1429-vm-array-holes-and-spread.md)
**Task:** `docs/tasks/the-bytecode-vm-has-a-differential-oracle-since-phase-259.md` (`ROADMAP.md` Wave 2, row 7)
**Test suite:** `tests/suites/1429-vm-array-holes-and-spread.cpp` (plus updated `tests/suites/634-catch-destructuring-shadow.cpp`, `tests/suites/666-catch-rest-shadow.cpp`, and `tests/suites/936-the-vm-enforces-block-and-catch-tdz.cpp`)

## Summary

Compiles `ArrayLiteralExpr` nodes containing elisions (holes) or `SpreadExpr` elements in the bytecode VM (ECMA-262 §13.2.4), mirroring the `OpObjectDefine` / `OpObjectSpread` pattern from Phase 384.

## Changes

- **`include/litebird/js/OpCode.hpp`**: Added three zero-operand opcodes right after `OpNewArray`: `OpArrayPush` (`OP_ARRAY_PUSH`), `OpArrayHole` (`OP_ARRAY_HOLE`), and `OpArraySpread` (`OP_ARRAY_SPREAD`).
- **`src/js/BytecodeCompiler.cpp`**: When an `ArrayLiteralExpr` contains any null element (elision) or `NodeKind::Spread` element, emit `OpNewArray 0` and walk elements left to right emitting `OpArrayHole`, `compile_expr(spread->argument)` + `OpArraySpread`, or `compile_expr(elem)` + `OpArrayPush`. Plain dense array literals keep the `OpNewArray N` fast path and its `> 255` operand bound guard.
- **`src/js/VM.cpp`**:
  - `OpArrayPush`: pops the value and appends to `m_stack.back().array_elements()`.
  - `OpArrayHole`: calls `target.set_array_hole(target.array_elements().size())` on `m_stack.back()`.
  - `OpArraySpread`: keeps both the target array and the iterable on `m_stack` while calling `js_iterate(...)` so GC roots both across iterator calls, appends each yielded value via `m_stack[target_idx].array_elements().push_back(item)` (avoiding dangling references if `m_stack` reallocates), pops the iterable, and refreshes `frame = &m_frames.back()` in case `m_frames` reallocates.
- **`tools/conformance/verify_bytecode_agreement.py`**: Moved `"rest spread source"` (`try{throw [1]}catch([a]){{let [...a]=[...[3]];a}}`) from `REFUSES` to `AGREES` and added 25 array hole and spread differential witnesses (`1045 → 1071` agreeing, `7 → 6` refused).
- **`tools/conformance/test_bytecode_probe.py`**: Switched its sample compiler-refusal witness from the now-compiling `"rest spread source"` case to `"direct eval cannot see catch local"` (`var x=1;try{throw [2]}catch([x]){eval("x")}`).
- **`tests/suites/634-catch-destructuring-shadow.cpp`**, **`tests/suites/666-catch-rest-shadow.cpp`**, and **`tests/suites/936-the-vm-enforces-block-and-catch-tdz.cpp`**: Updated the former array-spread refusal assertions to `agree(...)`.
- **`tests/suites/1429-vm-array-holes-and-spread.cpp`**: Covers elisions, trailing commas, `undefined` vs holes, `Object.keys`, `JSON.stringify`, `.map()` hole preservation, spread filling holes, evaluation order, strings and surrogate pairs, nested spreads, getters, Symbols, custom iterables, re-entrant compiled `next()`, 500-item stress loop, GC rooting inside `next()`, non-iterable/throwing iterator unwinding, `> 255` hole/spread arrays vs plain `> 255` refusal, and disassembly of all three new opcodes.
