# Phase 1347: BigInt64Array and BigUint64Array

ROADMAP.md Wave 2 row 8;
[task: a built-in constructor refuses a call since Phase 396](../tasks/a-built-in-constructor-refuses-a-call-since-phase-396.md);
[finding 1347](../findings/1347-bigint64array-and-biguint64array-were-absent.md).

## What was wrong and what changed

`BigInt64Array` and `BigUint64Array` did not exist, and `%TypedArray%` and
`TypedArrayView` stored and returned every element as a `double`. That loses
64-bit precision above 2^53 and diverges from ECMA-262 on `ToBigInt`
conversion, content-type separation, `SameValue` / strict equality, and
64-bit sorting. Structured-clone deserialization in `src/js/JsOps.cpp` also
rejected `node.aux > 7` (`Float64`, `BigInt64`, and `BigUint64`), and
`Crypto.getRandomValues` did not accept `BigInt64Array` or `BigUint64Array`.

- `include/litebird/js/TypedArray.hpp` & `src/js/TypedArray.cpp`: added
  `ElementType::BigInt64` (`9`) and `ElementType::BigUint64` (`10`) with
  `element_size == 8`, `kTypedArrayElementTypeCount == 11`, and shared `ToBigInt`
  (§7.1.13) / two's-complement 64-bit limb helpers reused by both `DataView` and
  typed-array views. Constructors inherit `%TypedArray%`, enforce `requires 'new'`,
  support `Reflect.construct` and subclasses, enforce `[[ContentType]]` matching
  against numeric typed arrays in construction, `.set()`, and non-empty `.slice()`,
  and wire `TypedArrayView` traps (`get`/`set`/`define_own_property`), iterators,
  and all `%TypedArray%.prototype` methods (`from`, `of`, `set`, `subarray`,
  `slice`, `fill`, `copyWithin`, `indexOf`, `lastIndexOf`, `includes`, `join`,
  `toLocaleString`, `reverse`, `toReversed`, `sort`, `toSorted`, `with` including
  coercion-shrink undefined `ToBigInt`, `at`, `map`, `filter`, `reduce`,
  `reduceRight`, `find*`, `every`, `some`, `forEach`, `keys`/`values`/`entries`).
- `src/js/JsOps.cpp`: widened structured-clone `TypedArray` `node.aux` check from
  `> 7` to `>= kTypedArrayElementTypeCount`, unblocking `Float64Array`,
  `BigInt64Array`, and `BigUint64Array` in `structuredClone` and `postMessage`.
- `src/js/DomCryptoBindings.cpp`: updated `Crypto.getRandomValues` to recognize
  all nine integer typed arrays (including `BigInt64Array`, `BigUint64Array`,
  and subclasses across realms) via `js_typed_array_name`, reject immutable
  backing buffers, and populate bytes via `typed_array_write`.
- `tests/suites/1347-bigint64array-and-biguint64array.cpp`: added engine unit
  coverage for constructors, `requires 'new'`, exact 64-bit wrapping and `>2^53`
  precision, `ToBigInt` error rules, `DataView` interop, resizable/detached/immutable
  buffers, `%TypedArray%` methods, species checks, `structuredClone`,
  `MessageChannel` transfer, `TextDecoder`, and `Crypto.getRandomValues`.

## Verification

- `python3 tools/conformance/run_test262.py --binary before=/tmp/litebird-main --binary now=build/litebird built-ins/TypedArrayConstructors`:
  **383 → 676 / 738** (+293 gained, 0 lost; 56 remaining failures require
  `SharedArrayBuffer`, 6 require `Proxy`). In `BigInt64Array`, `BigUint64Array`,
  `ctors-bigint`, `from/BigInt`, and `of/BigInt`: **152 / 177** pass (25 failures
  are all `SharedArrayBuffer` `-sab.js`).
- `python3 tools/conformance/run_test262.py --binary before=/tmp/litebird-main --binary now=build/litebird built-ins/TypedArray`:
  **886 → 1,439 / 1,453** (+553 gained, 0 lost; all `BigInt` non-`SharedArrayBuffer`,
  non-`Proxy` cases pass).
- `python3 tools/conformance/run_test262.py --binary before=/tmp/litebird-main --binary now=build/litebird built-ins/Array built-ins/ArrayBuffer built-ins/DataView built-ins/Object`:
  **7,028 → 7,098 / 7,275** (+70 gained, 0 lost); default `run_test262.py`
  directory set **15,505 → 15,516 / 15,686** (+11 gained, 0 lost).
- Differential probe against Node `v22.22.3`: constructor refusal messages,
  prototype chain, exact 64-bit signed/unsigned wrapping, cross-content-type
  refusals, sort order, `structuredClone`, `MessageChannel`, and Web Crypto match
  Node (except `toLocaleString` grouping per `BuiltinsBigInt.cpp` and pre-existing
  multi-limb nondecimal literal parsing tracked separately).
- `make -j2 test` (**1,184 / 1,184** engine suites + **114** cross-origin checks),
  `make suite SUITE=1347`, `make js-conformance` (**1,201 / 1,203**),
  `make dom-conformance` (**678 / 678**), `make url-conformance` (**1,188 / 1,188**),
  `make verify-bytecode` (**968 / 968**),
  `make -j1 asan-suite SUITE=tests/suites/1347-bigint64array-and-biguint64array.cpp`,
  `python3 tools/ci/check_suites.py --base origin/main`,
  `python3 tools/ci/check_docs.py --base origin/main`,
  `python3 tools/ci/check_rows.py`, and `python3 tools/ci/check_numbers.py`.

## Still open

`WeakRef`, `FinalizationRegistry`, and `SharedArrayBuffer` remain unimplemented
(`docs/tasks/a-built-in-constructor-refuses-a-call-since-phase-396.md`,
`ROADMAP.md` Wave 2 row 8).
