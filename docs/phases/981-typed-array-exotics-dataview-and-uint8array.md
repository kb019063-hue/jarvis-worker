# TypedArray exotic invariants, ArrayBuffer species/limits, DataView detachment order, and Uint8Array ES2025 helpers

**Phase 981, [finding 981](../findings/981-typed-array-exotic-slots-dataview-and-uint8array.md).**
Closes [task row 89](../tasks/what-is-left-of-dataview-and-typedarray-prototype-after.md)
in `AGENTS.md`. Audits and closes all remaining unblocked ECMA-262 / ES2025
gaps across `ArrayBuffer`, `DataView`, `TypedArray` / `%TypedArray%.prototype`,
`TypedArrayConstructors`, and `Uint8Array` base64/hex helpers (+114 `test262`
passes with 0 regressions across all 47,967 tests in `built-ins language annexB`).

## What changed

- **TypedArray exotic internal methods & prototype chain
  (`include/litebird/js/Heap.hpp`, `src/js/TypedArray.cpp`,
  `src/js/BuiltinsObject.cpp`, `src/js/JsValue.cpp`):**
  - Added `JsExotic::blocks_prototype(...)` and `JsExotic::define_own_property(...)`
    virtual hooks so `TypedArrayView` implements `is_canonical_numeric_index`
    (`ECMA-262 §7.1.21`), matching `-0`, `NaN`, `Infinity`, `-Infinity`,
    negative/fractional/out-of-range numeric strings, and valid element indices.
  - `TypedArrayView::get`, `has`, `remove`, `define_own_property`, and `set`
    prevent prototype-chain fallback and ordinary property creation for every
    canonical numeric index: out-of-bounds/invalid numeric keys coerce `value`
    via `ToNumber` (per ES2025 `TypedArray.[[Set]]`) without creating own
    properties, `delete` returns `true` for invalid/OOB numeric indices and
    `false` for valid in-bounds indices, and `[[DefineOwnProperty]]` checks
    `IsValidIntegerIndex` before coercing `desc.value` and accepts
    `{ writable: true, enumerable: true, configurable: true }` (§10.4.5.3).
  - Updated `BuiltinsObject.cpp` (`ordinary_set_with_receiver`,
    `define_parsed_descriptor`) and `JsValue.cpp` (`lookup_chain`,
    `js_set_with_receiver`, `JsValue::has_property`, `set_through_prototype`,
    `JsValue::set_property`) so both `[[Get]]`/`[[HasProperty]]` and
    `[[Set]]`/`Reflect.set` honor exotic `blocks_prototype` /
    `define_own_property` when a `TypedArray` appears either as receiver or on
    an ordinary object's prototype chain (`Object.create(ta)` /
    `Reflect.set(ta, ..., child)`).
  - Updated `tests/test_suite.cpp:30542-30546` where Phase 106 had pinned the
    pre-fix expectation `a[-1] = 9; a[-1] == "9"`.

- **`ArrayBuffer` species, allocation limits, and `@@toStringTag`
  (`src/js/TypedArray.cpp`, `src/js/JsOps.cpp`):**
  - Installed `ArrayBuffer[Symbol.species]` (`§25.1.4.3`), made
    `ArrayBuffer.prototype[Symbol.toStringTag]` and
    `DataView.prototype[Symbol.toStringTag]` `{ writable: false, enumerable: false, configurable: true }`,
    and wired `ArrayBuffer.prototype.slice` to `SpeciesConstructor` checking
    detached, immutable, aliasing (`same buffer`), and too-small results.
  - Enforced the 2 GiB (`kMaxArrayBufferByteLength`) allocation ceiling and
    `std::bad_alloc` -> `RangeError` conversion in `make_fixed_buffer`,
    `array_buffer_copy_and_detach`, `ArrayBuffer`, and `construct_view`.
  - Ordered `OrdinaryCreateFromConstructor` (`NewTarget.prototype`) ahead of
    `CreateByteDataBlock` in `ArrayBuffer` and fixed `species_constructor`
    (`src/js/JsOps.cpp`) to validate `js_is_constructor(s)`.

- **`DataView` and `TypedArray` constructor / method detachment ordering
  (`src/js/TypedArray.cpp`, `src/js/JsOps.cpp`):**
  - Re-ordered `construct_data_view` (`§25.3.2.1`) and `construct_view`
    (`§23.2.5.1`) so `NewTarget.prototype` lookup errors precede range errors
    and post-lookup detachment/shrinking is re-checked; array-like and iterable
    `TypedArray` constructors snapshot raw values first and convert elements
    with `ToNumber` after buffer allocation; exposed `iterate_with_method`
    for `TypedArray.from` / `construct_view` so custom `[Symbol.iterator]`
    getters run once per call (`src/js/JsOps.cpp`).
  - `DataView.prototype.get*/set*` validate receiver slot, check
    immutable-buffer refusal before `ToIndex`/`ToNumber` on setters, and
    re-check detachment/bounds after argument coercions.
  - `subarray` delegates to `SpeciesConstructor` and computes `srcLength` without
    throwing eagerly on initially OOB views; `slice` uses
    `typed_array_species_create` with cross-type `TypedArraySetElement` and
    forward byte-by-byte copy when sharing a buffer; `fill` (`length: 1`),
    `copyWithin` (`length: 2`), `sort` (`-0 < +0`), and `with` (post-coercion
    `IsValidIntegerIndex` and `NaN` padding) re-validate live lengths after
    buffer-mutating coercions.

- **ES2025 `Uint8Array` base64 and hex helpers (`src/js/TypedArray.cpp`):**
  - Set canonical `.length` (`toBase64` `0`, `setFromBase64` `1`), installed
    `fromHex`/`fromBase64` with `js_make_method` + `PropertyMap::Hidden`
    (non-constructible, non-enumerable), made returned `{ read, written }`
    objects writable/enumerable/configurable (`PropertyMap::Default`), coerced
    and validated `options` before checking detachment/OOB, required string types
    for `alphabet`/`lastChunkHandling`, and short-circuited `from_base64_impl`
    on `max_length == 0`.

- **Unit suite:** `tests/suites/981-typed-array-exotics-dataview-and-uint8array.cpp`.

## Verification

- **test262, `built-ins language annexB` (`2e58f87d8350`, 47,967 run, 830 skipped modules):**
  paired comparison vs `origin/main` (`778bdf48d`, verified identical JS engine
  to `4f03a0041`): `38,721 pass (80.7%) [fail 9,238 skip 8]` →
  `38,835 pass (81.0%) [fail 9,124 skip 8]` (**+114 gained, 0 lost**:
  `built-ins/TypedArray` `+41`, `built-ins/TypedArrayConstructors` `+40`,
  `built-ins/ArrayBuffer` `+19`, `built-ins/Uint8Array` `+9`,
  `built-ins/DataView` `+3`, `language/statements` `+2`). Re-measured after
  merging `origin/main` at `3313640b` (`#982`'s `+99` iterator helpers):
  `38,934 pass (81.2%) [fail 9,025 skip 8]`.
- **test262, 21 default directories (15,686 run, 14 skipped):**
  `15,447 → 15,448 pass (98.5%)` (**+1 gained, 0 lost**:
  `built-ins/ArrayBuffer/regular-subclassing.js`).
- **test262, 5 binary-data directories (3,042 run):**
  `1,638 (53.8%) → 1,750 (57.5%)` (**+112 gained, 0 lost**). Audit of all
  `1,292` remaining non-passes confirms zero unblocked spec gaps remain: `937`
  `BigInt`, `215` `$262`/`$DETACHBUFFER`, `81` `SharedArrayBuffer`, `31`
  `Float16` (tracked in `docs/tasks/what-a-function-is-in-small.md`), `10`
  `ArrayBuffer.prototype.sliceToImmutable`, `4` `Proxy`, and `14` pinned
  `tests/test_suite.cpp` `TypeError` assertions (`4` `DataView` OOB
  `byteLength`/`byteOffset` + `10` `TypedArrayConstructors`
  negative/unaligned offset/length).
- **Engine suites & conformance:** `make test` (`937/937` suites including
  suite `981` + `114/114` cross-origin checks), `make asan-suite` on suite
  `981`, `make js-conformance` (`1,154/1,158`, `90/90` everyday), `make asan-js`
  (`1,153/1,158`), `make dom-conformance` (`678/678`), `make url-conformance`
  (`1,188/1,188`), `make xml-conformance` (`1,718/1,718`), `make wpt`
  (`9,570/9,824`), `make diff-trees`, `make diff-strings` (`50,580/50,580`),
  `make verify-bytecode` (`950/950`), `make check-numbers`, and
  `check_{docs,rows,suites}.py` all pass.
