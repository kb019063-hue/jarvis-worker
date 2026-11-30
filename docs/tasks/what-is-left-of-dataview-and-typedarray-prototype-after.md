# What is left of `DataView` and `%TypedArray%.prototype` after Phases 126, 157 and 177.

**What is left of `DataView` and `%TypedArray%.prototype` after Phases 126, 157 and 177.** Phase 106 supplied `ArrayBuffer` and the nine typed arrays; Phase 126 (`docs/phases/126-a-dataview-and-the-iterating-half.md`, finding 131) added `DataView` and the thirteen iterating `%TypedArray%.prototype` methods; Phase 157 (`docs/phases/157-arraybuffer-transfer-and-resize.md`, finding 162) added ES2024 `transfer()`, `transferToFixedLength()`, `detached`, `{ maxByteLength }`, `resizable`, `maxByteLength`, `resize()`, prototype accessors, and length-tracking / out-of-bounds views (+287 test262 passes, 0 lost); Phase 177 ([`docs/phases/177-the-element-was-never-asked.md`](docs/phases/177-the-element-was-never-asked.md), finding 181) made `%TypedArray%.prototype.toLocaleString` ask every element for its own `toLocaleString` with the boxed element as `this` (it printed the numbers itself, so `Number.prototype.toLocaleString = () => "X"` left `new Uint8Array([1,2]).toLocaleString()` as "1,2"), kept it a separate receiver-validating function as §23.2.3.29 requires, read `[[ArrayLength]]` rather than a redefinable `length` property, and made `%TypedArray%.prototype.toString` *be* `Array.prototype.toString` (§23.2.3.30) (+14 over all of `built-ins/TypedArray`+`built-ins/Array`, 0 lost).

**Phase 380 ([finding 380](docs/findings/380-two-methods-the-typed-array-never-had.md)) added the two methods this row's own audit had missed:** `%TypedArray%.prototype.findLast` and `.findLastIndex` (ES2023 §23.2.3.10/§23.2.3.11) answered `undefined` — found by asking all 34 method names of §23.2.3 for their type on a `Uint8Array` and listing what was not a function, while `Array.prototype` has had both since the ES2023 family. Both now walk downwards and short-circuit at the first match; 21 assertions against Node v22.22.3's answers, red on the forward walk and on an off-by-direction index.

**Still open:** `BigInt64`/`BigUint64` on a `DataView` (needs `BigInt`) and `SharedArrayBuffer`.

**Phase 482** added `ArrayBuffer.prototype.transferToImmutable` and the `immutable` accessor, with immutable bytes and typed-array write refusal ([phase](docs/phases/482-arraybuffer-transfer-to-immutable.md), [finding](docs/findings/482-transfer-left-an-immutable-buffer-writable.md)); this is the Stage 2.7 TC39 proposal, not an ES2025 feature.

**Not a gap: `Symbol.species`.** The 2025 edition removed `@@species` from `%TypedArray%` (tc39/ecma262#3450), so `TypedArray[Symbol.species]` is `undefined` and `.map`/`.slice` build from the receiver's own constructor; Node v22.22.3 does the same, which was measured rather than assumed.

## Files

`src/js/TypedArray.cpp`, `include/litebird/js/TypedArray.hpp`, `tests/test_suite.cpp`

## Described in

`docs/phases/106-typed-arrays-and-arraybuffer.md` section 4, `docs/phases/126-a-dataview-and-the-iterating-half.md`, `docs/phases/157-arraybuffer-transfer-and-resize.md`, `docs/findings/162-a-buffer-checked-detached-and-could-never-be-detached.md`, `docs/phases/177-the-element-was-never-asked.md`

## Note

Additive: the byte order and detachment rules are asserted against Node.js v22.22.3 and test262 (`2e58f87d8350`)
