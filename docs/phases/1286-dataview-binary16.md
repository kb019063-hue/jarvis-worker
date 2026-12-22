# Phase 1286: A binary16 a `DataView` can read and write

`DataView.prototype.getFloat16` and `setFloat16`,
[finding 1286](../findings/1286-a-binary16-the-dataview-could-not-read.md).

## What was wrong

`Math.f16round` has rounded to binary16 since Phase 284
([phase 284](284-a-number-rounded-to-binary16.md)), and the two functions that
*store* a binary16 in an `ArrayBuffer` did not exist. `built-ins/DataView` was
99 tests short and 66 of them were one built-in's: ten
`getFloat16 is not a function`, six `setFloat16 is not a function`, and the
rest the tests that read and write through them.

Eleven of the forty-five tests in the two directories passed anyway, and that
is the part worth writing down: a test that asserts
`assert.throws(TypeError, () => DataView.prototype.getFloat16.call({}, 0))`
is satisfied by a method that does not exist, because calling `undefined`
throws the `TypeError` it asks for. The absence had a green half.

## What changed

- **`js_to_float16` is a function now**, not a lambda inside `Math.f16round`'s
  installer (`src/js/BuiltinsNumber.cpp`), declared in
  `include/litebird/js/JsOps.hpp`. It is ECMA-262 §6.1.6.3's rounding from
  binary64 to binary16 directly — no binary32 step through which a value just
  off a midpoint could be rounded twice — and `Math.f16round` is now one line:
  `[](double x) { return js_to_float16(x); }`. Its answers are unchanged; the
  algorithm is the same five lines, moved.
- **`DataView.prototype.getFloat16` and `setFloat16`** in
  `src/js/TypedArray.cpp`, beside the sixteen pairs that were already there and
  *not* in their table: a binary16 is two bytes, read and written through what
  `getUint16`/`setUint16` see, so `ElementType` gains no member that the typed
  arrays would then have to answer for. `binary16_bits` splits the value
  `js_to_float16` returns into the sixteen bits (it only rearranges them — a
  binary16 is exact in binary64) and `binary16_value` puts them back, a NaN
  with a payload included.
- **The steps are in the standard's order**, which the suite pins and the
  standard's own tests grade: `ToIndex(byteOffset)` first, so
  `setFloat16(-1.5, valueOfThatThrows)` is a `RangeError` and no `valueOf` runs;
  then `ToNumber(value)`, so a detached buffer still runs it — which is
  `detached-buffer-after-number-value.js`; then the bounds check.
- **`tests/suites/1286-dataview-binary16.cpp`** — six blocks: the two
  functions' existence, `length`, `name` and `[[Construct]]`; the bit patterns
  a store writes for ten values; ties rounding to the even significand and a
  value just off the midpoint; forty-eight values on which `getFloat16` after
  `setFloat16` must equal `Math.f16round` — the cross-check that keeps one
  rounding where there were two implementations of it; the bytes read back in
  either order, with a payload NaN and minus infinity; and the order of the
  steps, with the detached buffer detached by `buffer.transfer()`, since the
  engine's own harness has no `$262`.
- **Row 43's file** no longer says the DataView float16 methods are apart from
  `Math.f16round`; `Float16Array` still is.

## What it was measured with

```
python3 tools/conformance/run_test262.py built-ins/DataView/prototype/getFloat16 \
    built-ins/DataView/prototype/setFloat16       # 45 tests run, 45 pass
python3 tools/conformance/run_test262.py built-ins/DataView
                                 # 560 run, 461 pass, 99 fail; before: 427 pass
                                 # a per-test diff of the two runs: 34 gained, 0 lost
python3 tools/conformance/run_test262.py built-ins/Math   # 326 of 327, unchanged
make test                        # All 1139 engine test suites passed
```

The probe `Math.f16round(0.1)` is `0.0999755859375` before and after the move,
which is what says the refactor did not move the rounding.

## What is still open

- **`Float16Array`** — the typed array and `Object.getPrototypeOf`'s
  `%TypedArray%` chain, with `Float16Array.fromBits`/`prototype.toFloat16Bits`
  — is a separate and much larger piece, and the standard's `Float16Array`
  directories are untouched by this phase.
- **The other 99 failures in `built-ins/DataView`** are the sixteen pairs'
  remaining gaps (`immutable-buffer`, `resizable-buffer`, the ordering cases),
  each of which the same directory grades and none of which this phase moved.
