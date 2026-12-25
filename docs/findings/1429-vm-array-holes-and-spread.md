# Finding 1429: array literal holes and spread in the bytecode VM

**Phase:** [1429](../phases/1429-vm-array-holes-and-spread.md)
**Task:** `docs/tasks/the-bytecode-vm-has-a-differential-oracle-since-phase-259.md`

## What changed

`BytecodeCompiler::compile_expr` previously refused any `ArrayLiteralExpr` containing an elision (`!elem`) or a `SpreadExpr` (`elem->kind == NodeKind::Spread`) with `"Array holes and spread are not supported by the bytecode compiler"`. That also left the `"rest spread source"` case (`try{throw [1]}catch([a]){{let [...a]=[...[3]];a}}`) pinned in `REFUSES` in `tools/conformance/verify_bytecode_agreement.py` and in `tools/conformance/test_bytecode_probe.py`, `tests/suites/634-catch-destructuring-shadow.cpp`, `tests/suites/666-catch-rest-shadow.cpp`, and `tests/suites/936-the-vm-enforces-block-and-catch-tdz.cpp`.

Three zero-operand opcodes (`OpArrayPush`, `OpArrayHole`, `OpArraySpread`) now construct sparse/spread arrays left to right on the operand stack using the same `JsValue::array_elements()`, `JsValue::set_array_hole()`, and `js_iterate()` helpers as the tree-walker's `eval_array_literal()`.

In `OpArraySpread`, both the target array and the iterable remain on `m_stack` for the duration of `js_iterate(...)`, the callback indexes `m_stack[target_idx]` rather than capturing a `JsValue&`, and `frame = &m_frames.back()` is refreshed after iteration. This prevents GC collection of either value and prevents dangling pointers if a compiled iterator's `next()` reallocates `m_stack` or `m_frames`.

## Differential result

- `verify_bytecode_agreement.py`: **`1071/1071` agree, `6/6` still refused** (down from `7`; the remaining refusals are 4 `SUPER_REFUSES` entries and 2 direct-`eval`-in-destructuring-`catch` entries).
- All 45 array hole and spread torture cases tested against `build/bytecode_probe` matched the tree-walker and Node verbatim (using `a.hasOwnProperty(i)`).

## Unrelated pre-existing VM divergences noticed during testing

Left untouched here so `#1429` stays narrowly scoped:

1. `Object.prototype.hasOwnProperty.call([1,2,3], 0)` returns `false` in the VM (`true` in the tree-walker and Node), whereas `[1,2,3].hasOwnProperty(0)` returns `true` in both.
2. `new Set([1,2])` and `new Map(...)` throw `TypeError: Constructor Set/Map requires 'new'` in the VM (even without array spread).
3. A chunk hitting the 256th constant slot (e.g. `let a=[0,1,...,254]; a.length`) evaluates to `undefined` in the VM while 255 distinct constants (`0..253`) return `254` and 257 (`x=0;...;x=256`) refuses with `Too many constants in one chunk (>255)`.
