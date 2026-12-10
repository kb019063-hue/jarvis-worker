# Finding 981 — TypedArray exotic canonical indices, DataView/species detachment ordering, and Uint8Array ES2025 edge cases

**Finding 981, Phase 981.** Closing [task row 89](../tasks/what-is-left-of-dataview-and-typedarray-prototype-after.md)
uncovered six groups of subtle spec divergences across `TypedArray`,
`ArrayBuffer`, `DataView`, and ES2025 `Uint8Array` helpers that yielded `+114`
`test262` passes with `0` regressions:

1. **Missing `IsCanonicalNumericIndex` exotic barrier (`src/js/TypedArray.cpp`,
   `include/litebird/js/Heap.hpp`, `src/js/BuiltinsObject.cpp`,
   `src/js/JsValue.cpp`):**
   `TypedArrayView` previously checked only unsigned integer indices (`parse_index`),
   letting `"-0"`, `"-1"`, `"1.5"`, `"Infinity"`, `"NaN"`, and out-of-bounds
   canonical numbers fall through to ordinary property lookup, ordinary
   property creation, or prototype properties (`Uint8Array.prototype["-1"]`,
   `Object.create(u8)`). Meanwhile `TypedArrayView::define_own_property` did
   not exist, `define_parsed_descriptor` hardcoded only immutable-buffer checks,
   and `ordinary_set_with_receiver` / `js_set_with_receiver` /
   `set_through_prototype` did not consult a prototype TypedArray's
   `blocks_prototype` before shadowing onto a child receiver. Adding
   `blocks_prototype` and `define_own_property` to `JsExotic` implements
   `§10.4.5` consistently for direct receivers and prototype chains, and also
   fixes `language/statements/with/set-mutable-binding-binding-deleted-with-typed-array-in-proto-chain.js`
   (Phase 106's pinned `a[-1] = 9` assertion at `tests/test_suite.cpp:30542-30543`
   had encoded the pre-fix ordinary-property fallback and was updated).
2. **`ArrayBuffer` species, allocation limits, and constructor ordering
   (`src/js/TypedArray.cpp`, `src/js/JsOps.cpp`):**
   `ArrayBuffer` lacked `[Symbol.species]` (`§25.1.4.3`), `slice()` allocated an
   internal fixed buffer instead of calling `SpeciesConstructor` (missing
   detached/immutable/same-buffer/short-buffer checks), `DataView.prototype` and
   `ArrayBuffer.prototype` had non-configurable `@@toStringTag`, `species_constructor`
   checked `is_function()` instead of `js_is_constructor()`, `ArrayBuffer` ran
   size checks before `OrdinaryCreateFromConstructor(NewTarget, ...)`, and
   oversized buffer allocations above 2 GiB threw uncaught `std::bad_alloc`
   instead of `RangeError`.
3. **Detachment and shrink checks ahead of argument / prototype evaluation
   (`src/js/TypedArray.cpp`, `src/js/JsOps.cpp`):**
   `DataView` and `TypedArray` constructors resolved `NewTarget.prototype` or
   read `TypedArray` argument bounds before/without re-checking buffer
   detachment and byte limits; iterable/array-like `TypedArray` constructors
   evaluated `ToNumber` during collection instead of snapshotting elements first;
   `DataView` getters/setters needed immutable-receiver ordering and
   post-coercion detachment checks; and `subarray`, `slice`, `fill`, `copyWithin`,
   `sort` (`-0 < +0`), and `with` either rejected initially out-of-bounds
   receivers prematurely (`subarray`), bypassed species (`slice`), wrote past
   shrunk lengths, or checked bounds before coercing `value`.
4. **`Uint8Array` ES2025 base64/hex descriptors and ordering
   (`src/js/TypedArray.cpp`):**
   `toBase64` (`length` 0) and `setFromBase64` (`length` 1) carried wrong `.length`
   values; `fromHex`/`fromBase64` used constructible `js_make_native` with
   writable/enumerable flags (`0`) instead of `js_make_method` +
   `PropertyMap::Hidden`; returned `{ read, written }` objects had flags `0`
   instead of `PropertyMap::Default`; `options` reading was skipped when a
   view was detached/OOB and accepted non-string `alphabet` / `lastChunkHandling`
   values via `ToString`; and `from_base64_impl` walked past empty output when
   `max_length == 0`.
5. **Audit of all `1,292` remaining failures across the 5 binary-data
   directories (`ArrayBuffer`, `DataView`, `TypedArray`,
   `TypedArrayConstructors`, `Uint8Array`):**
   Zero unblocked spec gaps remain: `937` require `BigInt` (`935` explicit plus
   `coerced-value-start-end-resize.js` and `transferToImmutable/this-is-not-object.js`),
   `215` require the `$262` / `$DETACHBUFFER` test262 host hook (`197` explicit
   plus `18` throwing `ReferenceError` inside `assert.throws`), `81` require
   `SharedArrayBuffer`, `31` require `Float16Array` / `DataView` float16
   (already tracked in `docs/tasks/what-a-function-is-in-small.md`), `10` test
   `ArrayBuffer.prototype.sliceToImmutable`, `4` require `Proxy`, and `14`
   conflict with pinned `tests/test_suite.cpp` `TypeError` expectations (`4`
   `DataView.prototype.{byteLength,byteOffset}` OOB/resizable assertions at
   `:34029-34030,34071-34074` and `10` `TypedArrayConstructors` negative/unaligned
   offset/length `TypeError` assertions at `:30594-30597`).
