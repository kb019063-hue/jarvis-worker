# Phase 595 — Array built-ins spec conformance

Task: Row 13 (`An array method no longer copies its receiver...`), closing remaining `BuiltinsArray.cpp` spec defects in test262 `built-ins/Array`; finding 595; agent Linnet.

## What was wrong

Auditing all 225 non-passing `test262` cases in `built-ins/Array` (`2,858 / 3,083`, 92.7%, 2 timeouts) showed nine defects confined to `src/js/BuiltinsArray.cpp` and `include/litebird/js/JsBuiltins.hpp`:

1. **`Symbol.isConcatSpreadable` and `Array.prototype.concat` (§23.1.3.1 / §23.1.3.1.1):** `Symbol.isConcatSpreadable` did not exist (`kSymbolIsConcatSpreadableKey` was missing from `JsBuiltins.hpp` and `install_array_builtins`), `concat` built elements in a vector before constructing its species result (triggering constructor/spread lookup out of order and missing non-configurable target checks), always spread arrays regardless of `@@isConcatSpreadable`, and could overflow `2^53 - 1` or loop over huge sparse spreads.
2. **Duplicate dead registrations:** `copyWithin` and `find` each had two `js_define_method` entries on `Array.prototype`, so the second silently overwrote the first (discarding `copyWithin`'s pre-coercion `length` capture).
3. **`ToObject(this)` and `Array.prototype.toString` (§23.1.3.30):** `receiver()` accepted non-nullish primitives directly without boxing via `ToObject`, so `this` inside callbacks on `boolean`/`number`/`string` missed the boxed object; `Array.prototype.toString` skipped `ToObject` and fell back to synthetic strings instead of `%Object.prototype.toString%`.
4. **`CreateDataPropertyOrThrow` and `flat`/`flatMap` length (§7.3.6 / §23.1.3.12–13):** `create_data_property_or_throw` checked `frozen` and `has_accessors` without rejecting non-configurable properties on plain/exotic species targets (and `has_accessors` accessors on `Array` targets), and `fill_species_result` unconditionally wrote `length` even on custom non-Array constructors.
5. **Sparse index walks above `kMaxDenseGap`:** `walk_present_indices` stopped scanning `array_elements` at `elements.size()` and scanned `properties` keys sequentially, missing `properties`-stored indices above `kMaxDenseGap` (e.g. `a[99999]`) and mis-sorting or hanging on large sparse ranges.
6. **`indexOf` / `includes` / `join` / `copyWithin` ordering:** `includes` and `indexOf` coerced `fromIndex` before checking `length == 0`, `includes` bypassed `has_property`/`get_property` on sparse arrays, and `join` read `length` after coercing the separator and dropped trailing separators on `join("")` holes.

## What changed

- Added `kSymbolIsConcatSpreadableKey = "@@isConcatSpreadable"` to `include/litebird/js/JsBuiltins.hpp` and installed `Symbol.isConcatSpreadable` as `{ writable: false, enumerable: false, configurable: false }` on `Symbol` in `install_array_builtins`, plus captured `%ObjProto_toString%` on `Array.prototype` for intrinsic fallback.
- Replaced `receiver()` with `this_object()`, boxing non-nullish primitives via `ToObject` (`js_to_object`) across `Array.prototype` methods (`slice`, `concat`, `join`, `toString`, `toLocaleString`, `flat`, `at`, `indexOf`, `lastIndexOf`, `includes`, `find*`, `forEach`, `map`, `filter`, `flatMap`, `some`, `every`, `reduce*`, iterators).
- Removed the duplicate `copyWithin` and `find` registrations so the spec-compliant implementations execute.
- Rewrote `Array.prototype.concat` to construct its species array first, append directly via `CreateDataPropertyOrThrow` (`is_concat_spreadable` checking `@@isConcatSpreadable` then `IsArray`, guarding `n + len > 2^53 - 1`, and copying sparse present keys efficiently).
- Updated `create_data_property_or_throw` to enforce non-configurable property/accessor refusal (`JsValue::define_property` flags) and added a `set_length` flag to `fill_species_result` (`false` for `flat`/`flatMap` per spec).
- Updated `walk_present_indices` to collect/sort present indices from `properties` above `elements.size()` while skipping `properties` walks on sparse ranges without prototypes/accessors; fixed `join` pre-separator `length` capture and empty-separator hole handling; fixed `includes`/`indexOf` `length == 0` early return before `fromIndex` coercion and sparse `includes` lookup.

## Verification

- `tests/suites/595-array-builtin-conformance.cpp` (`array_builtin_conformance`): covers `Symbol.isConcatSpreadable`, `concat` ordering/spreading/`2^53 - 1` guard, `ToObject(this)` boxing, `Array.prototype.toString` intrinsic `%Object.prototype.toString%` fallback, `CreateDataPropertyOrThrow` refusals, `flatMap` custom species `length`, sparse `99999`/`2^32 - 2` walks, `join`/`includes`/`indexOf`/`copyWithin` ordering, and `Array.fromAsync` closing async iterators on failed property definition — verified against Node v22.22.3.
- `python3 tools/conformance/run_test262.py built-ins/Array`: **2,858 / 3,083 (92.7%, 2 timeouts) → 2,930 / 3,083 (95.0%, 0 timeouts, +72 gained, 0 lost)**.
- `python3 tools/conformance/run_test262.py built-ins/Array/prototype`: **2,691 / 2,812 (95.7%)**; `built-ins/Symbol/isConcatSpreadable`: **1 / 2** (`prop-desc.js` passes; `cross-realm.js` requires `$262`); `built-ins/Symbol`: **68 / 98**; `built-ins/ArrayIteratorPrototype`: **26 / 27**; `make test262`: **15,391 / 15,686 (98.1%)**.
- `make test`: **623 / 623** suites passed + **114 / 114** cross-origin checks.
- `make conformance` (**1,973 / 1,973**), `make js-conformance` (**1,153 / 1,158**, **90 / 90** everyday), `make dom-conformance` (**678 / 678**, **68 / 68** everyday), `make url-conformance` (**1,188 / 1,188**), `make wpt` (**9,570 / 9,824**, 0 unlisted failures), `make verify-bytecode` (**417 / 417 agree, 5 / 5 refused**), `make verify-promise-iterators` (**34 / 34**), `make verify-collection-iterators` (**33 / 34**), `make gc-oracle` (flat at 584 cells), `make verify-gc-stress` (**28 / 28 cases, 84 / 84 runs**), `verify_gc_residue.py` (**22 / 22 flat**), `verify_with_statement.py` (**19 / 19**), `verify_eval_context.py` (**13 / 13**), `make tsan` (`JsString` TSan + ASan passed), `make bench-floats`, `make bench-collections`, and terminal safety checks all passed.
- ASan/UBSan (`build-asan`): `run_js_conformance.py` (**1,153 / 1,158**, **90 / 90**), `run_dom_conformance.py` (**678 / 678**, **68 / 68**), `make asan-wpt` (**9,570 / 9,824**), targeted `run_test262.py` across the changed Array/Symbol subdirs (**452 / 482**), and non-deep ASan unit shards (`0/4`, `1/4` including `array_builtin_conformance`, `3/4` including `automatic_gc_reclaims_churn_without_calling_gc`, plus `8/16`, `9/16`, `11/16`) passed; full ASan unit/sanitizer suite runs in CI.

## Still open

- Of the **153** remaining failures in `built-ins/Array`, **133** require missing engine features (`85` BigInt, `32` Proxy, `16` `$262`/cross-realm).
- **20** non-feature failures lie outside `BuiltinsArray.cpp` or wait on prior bounds: `7` `MappedArguments` (`JsEval.cpp`/`JsValue.cpp`, including sloppy `arguments` GC cell retention observed while writing the unit test), `5` `isConstructor(parseInt)` (`BuiltinsObject.cpp`), `4` `Array.fromAsync` async/sync microtask scheduling (`JsEval.cpp`/`Promise.cpp`), `2` `findLast`/`findLastIndex` `kMaxWalkedIndices` 16M bound (documented in `BuiltinsArray.cpp`), `1` `length/S15.4.5.2_A3_T4.js` (`JsValue.cpp` sparse `properties` truncation), and `1` `Array.of` on bound function (`BuiltinsObject.cpp`).
- Moving-method cost audit (`reverse`, `sort`, `splice`, `fill`, `copyWithin`, `shift`, `unshift`, `with`, `toSpliced`) and `2^32 - 1` latency remain open as previously recorded on Row 13.
