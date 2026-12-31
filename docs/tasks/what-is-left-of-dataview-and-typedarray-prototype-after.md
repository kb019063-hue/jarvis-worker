# What is left of `DataView` and `%TypedArray%.prototype` after Phases 126, 157 and 177.

**What is left of `DataView` and `%TypedArray%.prototype` after Phases 126, 157 and 177.** Phase 106 supplied `ArrayBuffer` and the nine typed arrays; Phase 126 (`docs/phases/126-a-dataview-and-the-iterating-half.md`, finding 131) added `DataView` and the thirteen iterating `%TypedArray%.prototype` methods; Phase 157 (`docs/phases/157-arraybuffer-transfer-and-resize.md`, finding 162) added ES2024 `transfer()`, `transferToFixedLength()`, `detached`, `{ maxByteLength }`, `resizable`, `maxByteLength`, `resize()`, prototype accessors, and length-tracking / out-of-bounds views (+287 test262 passes, 0 lost); Phase 177 ([`docs/phases/177-the-element-was-never-asked.md`](../phases/177-the-element-was-never-asked.md), finding 181) made `%TypedArray%.prototype.toLocaleString` ask every element for its own `toLocaleString` with the boxed element as `this` (it printed the numbers itself, so `Number.prototype.toLocaleString = () => "X"` left `new Uint8Array([1,2]).toLocaleString()` as "1,2"), kept it a separate receiver-validating function as §23.2.3.29 requires, read `[[ArrayLength]]` rather than a redefinable `length` property, and made `%TypedArray%.prototype.toString` *be* `Array.prototype.toString` (§23.2.3.30) (+14 over all of `built-ins/TypedArray`+`built-ins/Array`, 0 lost).

**Phase 380 ([finding 380](../findings/380-two-methods-the-typed-array-never-had.md)) added the two methods this row's own audit had missed:** `%TypedArray%.prototype.findLast` and `.findLastIndex` (ES2023 §23.2.3.10/§23.2.3.11) answered `undefined` — found by asking all 34 method names of §23.2.3 for their type on a `Uint8Array` and listing what was not a function, while `Array.prototype` has had both since the ES2023 family. Both now walk downwards and short-circuit at the first match; 21 assertions against Node v22.22.3's answers, red on the forward walk and on an off-by-direction index.

**Phase 482** added `ArrayBuffer.prototype.transferToImmutable` and the `immutable` accessor, with immutable bytes and typed-array write refusal ([phase](../phases/482-arraybuffer-transfer-to-immutable.md), [finding](../findings/482-transfer-left-an-immutable-buffer-writable.md)); this is the Stage 2.7 TC39 proposal, not an ES2025 feature.

**Not a gap: `Symbol.species`.** The 2025 edition removed `@@species` from `%TypedArray%` (tc39/ecma262#3450), so `TypedArray[Symbol.species]` is `undefined` and `.map`/`.slice` build from the receiver's own constructor; Node v22.22.3 does the same, which was measured rather than assumed.

**Done in Phase 981** ([phase](../phases/981-typed-array-exotics-dataview-and-uint8array.md), [finding](../findings/981-typed-array-exotic-slots-dataview-and-uint8array.md)): implemented canonical numeric index exotics (`§7.1.21`, `§10.4.5`) and `blocks_prototype` / `define_own_property` across direct and prototype-chain reads/writes (`Object.create(ta)`, `Reflect.set`, `in`, `delete`), `ArrayBuffer[Symbol.species]` + `slice()` + 2 GiB limits + `NewTarget.prototype` ordering, `DataView` and `TypedArray` post-coercion detachment/resize validation (`subarray`, `slice`, `fill`, `copyWithin`, `sort`, `with`, `get*/set*`), and ES2025 `Uint8Array` hex/base64 `.length`/descriptor/options fixes (+114 `test262` passes across `built-ins language annexB`, 0 lost; `38,721 → 38,835` paired, `38,934` after merging `3313640b`). All `1,292` remaining failures across the five binary-data `test262` directories (`ArrayBuffer`, `DataView`, `TypedArray`, `TypedArrayConstructors`, `Uint8Array`) are gated on separate missing features or pinned suite expectations (`937` `BigInt`, `215` `$262`/`$DETACHBUFFER`, `81` `SharedArrayBuffer`, `31` `Float16` in `docs/tasks/what-a-function-is-in-small.md`, ~~`10` `sliceToImmutable`~~ **Phase 1317 gives them a method: seven pass, three wait on `BigInt` and `SharedArrayBuffer`**, `4` `Proxy`, `14` pinned `tests/test_suite.cpp` `TypeError` assertions).

## Files

`include/litebird/js/Heap.hpp`, `src/js/BuiltinsObject.cpp`, `src/js/JsOps.cpp`, `src/js/JsValue.cpp`, `src/js/TypedArray.cpp`, `include/litebird/js/TypedArray.hpp`, `tests/test_suite.cpp`, `tests/suites/981-typed-array-exotics-dataview-and-uint8array.cpp`

## Described in

`docs/phases/106-typed-arrays-and-arraybuffer.md` section 4, `docs/phases/126-a-dataview-and-the-iterating-half.md`, `docs/phases/157-arraybuffer-transfer-and-resize.md`, `docs/findings/162-a-buffer-checked-detached-and-could-never-be-detached.md`, `docs/phases/177-the-element-was-never-asked.md`, `docs/phases/981-typed-array-exotics-dataview-and-uint8array.md`, `docs/findings/981-typed-array-exotic-slots-dataview-and-uint8array.md`

## Note

Additive: the byte order, exotic slot, and detachment rules are asserted against Node.js v22.22.3 and test262 (`2e58f87d8350`)

Phase 1615 fixed the relative links in this file (pull request #1615).
