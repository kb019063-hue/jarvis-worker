# Object builtins over proxies keep their symbol keys

**Phase 1415** takes row 44's (`docs/tasks/a-global-declaration-is-a-property-of-the-global-object-and.md`)
defineProperty/defineProperties family remainder that is still open on the
pinned test262 (2e58f87d8350): over `built-ins/Object`, `built-ins/Proxy` and
`built-ins/Reflect` the engine passed 3857/3874, and 14 of the 17 failures
were one family in `src/js/BuiltinsObject.cpp` — own-key enumeration over a
proxy (and over a defineProperties source) dropped symbol keys,
freeze/seal mishandled the proxy traps, freeze accepted a resizable-backed
typed array, and `Object.prototype.toString` never asked `IsArray` of a
proxy. Measured against Chromium 158 throughout.
[`tests/suites/1415-object-builtins-over-proxies-keep-symbol-keys.cpp`](../../tests/suites/1415-object-builtins-over-proxies-keep-symbol-keys.cpp)
pins every shape below; suite 852 is updated where this phase supersedes
its two Node-v22.22.3 readings.

## What was wrong

- **`reflected_own_keys` answers strings only, and `assign_keys` recovered
  the symbols from the object's own property table.** A proxy has no table
  to recover them from, so every `assign_keys` consumer lost a proxy's
  symbol keys: `Object.assign`, `Object.getOwnPropertyDescriptors`,
  `TestIntegrityLevel` (`isFrozen`/`isSealed`), and the proxy forward's
  target key list. Worse, the symbols that did survive were gathered after
  every string, but a proxy's `[[OwnPropertyKeys]]` order is its ownKeys
  trap's list verbatim — test262's assign test expects the trap order
  `[Symbol(), "foo", "0"]` and the descriptor consults in exactly that
  order.
- **`Object.defineProperties` and `Object.create`** enumerated the
  properties source with the string-only list, so a symbol-keyed descriptor
  entry was silently dropped, from a plain source as much as from a proxy.
  Symmetrically, `defineProperties` *to* a proxy destination rebuilt each
  descriptor through the flattened exotic hook, which has no place for an
  accessor's get/set values: the trap received `get`/`set` as `undefined`
  and the definition was lost.
- **Proxy freeze/seal** never made the §7.3.15 per-key `[[GetOwnProperty]]`
  consult: freeze sent `{writable:false, configurable:false}` to accessors
  as well as data properties, and the symbol keys were never visited at
  all. Behind that sat a second defect in the proxy `[[DefineOwnProperty]]`
  invariants: a generic partial descriptor (`{configurable:false}` — what
  freeze sends an accessor) was judged incompatible with a non-configurable
  accessor target purely for lacking get/set fields, so even a trap that
  forwarded honestly to the target threw.
- **`Object.getOwnPropertyDescriptors`** stored an `undefined` descriptor
  as an entry instead of leaving the key out.
- **Freeze accepted a zero-length typed array backed by a resizable
  buffer** (and seal/preventExtensions accepted one at any length). The
  pinned test262 file asserts the throw at every length, in bounds or
  resized out of it; Chromium 158 agrees and leaves the object extensible,
  because the refusal is `[[PreventExtensions]]`'s own. Phase 852 had
  recorded the opposite from Node v22.22.3 and left the contradiction as a
  decision; this phase takes the test262/Chromium reading.
- **`Object.prototype.toString`** did the `@@toStringTag` lookup before
  `IsArray`, never asked `IsArray` of a proxy at all, and carried an
  invented `BigInt` builtinTag: a BigInt whose tag is deleted or non-string
  answered `[object BigInt]` where the standard (and Chromium) answer
  `[object Object]` — a BigInt's brand is only `BigInt.prototype`'s tag.
  `Array.isArray` of a revoked proxy answered from the target instead of
  throwing, the same missing revoked check in the shared helper.

## What changed

- `src/js/BuiltinsObject.cpp`:
  - `assign_keys` is proxy-aware: a proxy's list is `js_proxy_own_keys`
    verbatim (symbols interleaved in trap order), with the enumerable-only
    ask consulting `descriptor_for` per key in that order; a cross-origin
    Window/Location answers its exposed keys and no table symbols. The
    ordinary path (strings, then own-table symbols) is unchanged.
    `js_own_property_keys` and `TestIntegrityLevel` now take this full
    list, so proxies keep their symbol keys there too.
  - `Object.assign` runs the §20.1.2.1 loop as written: `[[OwnPropertyKeys]]`
    once, then per key one descriptor consult, the enumerability test, the
    read and the strict set — no pre-filter that would ask a proxy's traps
    twice (`hasOwnProperty` asked again) and no stale enumerability.
  - `Object.create`/`defineProperties` enumerate the source with
    `assign_keys(props, true)`; a proxy destination receives a freshly
    built descriptor object from the parsed record (get/set values whole)
    through `define_from_descriptor`, instead of the flattened hook.
  - `getOwnPropertyDescriptors` skips keys whose descriptor is undefined.
  - Proxy freeze consults `descriptor_for` per key and sends
    `{configurable:false}` to an accessor, `{writable:false,
    configurable:false}` to a data property, over the full
    `js_proxy_own_keys` list; proxy seal defines `{configurable:false}` on
    the same full list.
  - A new `typed_array_backed_by_resizable_buffer` (native
    `buffer_view_info` first; a detached/out-of-bounds view's buffer
    `resizable` accessor second, never an own shadow) refuses freeze
    ("Cannot freeze"), seal ("Cannot seal") and `Object.preventExtensions`
    ("Cannot prevent extensions") before extensibility changes, and makes
    `Reflect.preventExtensions` report `false`. Seal of a typed array with
    elements now also throws "Cannot seal array buffer views with
    elements" after preventing extensions — the per-key define seal asks
    for is the same one `Object.defineProperty` already refuses on an
    index. Freeze's Phase 852 element refusal (and its immutable-buffer
    exception, Phase 482) is unchanged.
  - `object_tag` asks `IsArray` before the tag lookup — through
    `js_is_proxy_target_array`, so a proxy revoked *during* the get still
    brands `Array`, and a proxy revoked before the call throws — and the
    `BigInt` primitive case is gone.
- `src/js/BuiltinsProxy.cpp`: a generic descriptor is compatible with a
  non-configurable target of either kind in `[[DefineOwnProperty]]`;
  `js_is_proxy_target_array` throws on a revoked proxy at any depth
  ("Cannot perform 'IsArray' on a proxy that has been revoked"), which
  fixes `Array.isArray` of a revoked proxy in passing.
- `tests/suites/852-object-freeze-refuses-typed-array-elements.cpp`: the
  resizable cases now expect the "Cannot freeze" refusal with
  extensibility unchanged, and seal-with-elements expects its refusal.
- `tests/suites/1415-object-builtins-over-proxies-keep-symbol-keys.cpp`:
  the whole family above, shape by shape.

## Test262 and verification

- Pinned test262 (2e58f87d8350), `built-ins/Object built-ins/Proxy
  built-ins/Reflect built-ins/Array/isArray`: **3900/3903 pass** (was
  3857/3874 on the first three directories). The 3 remaining failures are
  neighbours outside this phase's files: `Object/seal/seal-sharedarraybuffer`
  (no `SharedArrayBuffer` in the engine) and `Proxy/{apply,construct}/arguments-realm`
  (an arguments object's `constructor` realm).
- Differential probes against Chromium 158 (symbol enumeration, the
  resizable matrix, toString over revoked/proxied values, defineProperties
  to a proxy destination) are byte-identical after the change.
- `make -j2 test`: all 1224 engine suites pass; cross-origin suite
  114/114. Suites 482, 852, 1131, 1292, 1323 and the reflect/object
  neighbours pass individually.
- JS conformance corpus: 1202/1203, the one failure (`iteration.dat`'s
  `@@iterator` spelling case) failing identically on the base commit —
  pre-existing and untouched by this phase.
