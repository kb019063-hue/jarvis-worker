# A built-in constructor refuses a call since Phase 396

**A built-in constructor refuses a call since Phase 396** ([`docs/phases/396-constructors-need-new.md`](docs/phases/396-constructors-need-new.md), [finding 396](docs/findings/396-nothing-checked-for-new.md)): fifteen constructors were ordinary functions, so `Map()`, `Set()`, `WeakMap()`, `WeakSet()`, `ArrayBuffer(8)`, `DataView(buffer)` and the nine typed arrays — `Uint8Array(4)` among them — quietly made an object where every other engine throws. §10.2.1.1 and §24.1.1.1 make them constructible and **not callable**; they now answer `TypeError: Constructor <name> requires 'new'`, V8's words word for word, measured against Node v22.22.3 rather than assumed. The check is `JsValue::current_requires_new()`, which is `!current_is_construct()` today and is named separately because that is *not* the same question as "was there a `new` in the source": every `[[Construct]]` sets `is_construct` — plain `new`, a derived `class M extends Map`, `Reflect.construct(M, args)`, `Reflect.construct` with another `new.target`, and `super()` — and a guard written against the source would refuse the third. `Array`, `Object`, `Date`, `RegExp`, `Error`, `Function`, `Number`, `String`, `Boolean` and `Symbol` are callable on purpose and the suite asserts all ten.

**The general lesson:** a built-in that starts refusing a call breaks every C++ site that reached it through `[[Call]]`, and the compiler says nothing — `ImageData`'s pixel array (`DomHtmlBindings.cpp`, caught by suite 237) and four `Uint8Array` views in `DomCryptoBindings.cpp` both threw until they became `js_construct`. The audit is a grep for `js_call(<constructor>, …)`. `make test` 450 → **451**; test262 15,153 → 15,153 (0 moved, 0 lost); js-conformance 1,152/1,158 and dom-conformance 678/678 unchanged.

**Nothing is left open:** `WeakRef` and `FinalizationRegistry` landed with this guard in Phase 1371 ([`docs/phases/1371-weakref-and-finalization-registry.md`](../phases/1371-weakref-and-finalization-registry.md)), `SharedArrayBuffer` in Phase 1376 ([`docs/phases/1376-a-buffer-under-two-names.md`](../phases/1376-a-buffer-under-two-names.md)), and `BigInt64Array` and `BigUint64Array` in Phase 1347 ([`docs/phases/1347-bigint64array-and-biguint64array.md`](../phases/1347-bigint64array-and-biguint64array.md))

## Files

`include/litebird/js/TypedArray.hpp`, `src/js/TypedArray.cpp`, `src/js/BuiltinsCollections.cpp`, `src/js/JsValue.cpp`, `include/litebird/js/JsValue.hpp`, `src/js/DomHtmlBindings.cpp`, `src/js/DomCryptoBindings.cpp`

## Described in

[`docs/phases/396-constructors-need-new.md`](docs/phases/396-constructors-need-new.md), [`docs/findings/396-nothing-checked-for-new.md`](docs/findings/396-nothing-checked-for-new.md); §10.2.1.1, §24.1.1.1, §23.2.5.1

## Note

Found while auditing the `DataView` / `%TypedArray%.prototype` row above, which asks about `new DataView(b)` and never about `DataView(b)`. Fifteen messages compared byte for byte with Node v22.22.3's
