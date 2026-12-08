# Weak collection constructors call their adder, and weak keys include symbols

**Phase 914, finding 914.** `new WeakMap(iterable)` and `new WeakSet(iterable)`
wrote native storage directly. They never read `this.set` / `this.add`, so an
override on the prototype or the instance never ran; they never checked
`IsCallable`, so a non-callable adder surfaced only as a crash or not at all;
they validated each entry's key *before* reading entry `"1"`, so a throwing
second element lost to a key error; and they built their own fresh object,
dropping `new.target`'s. The same file refused non-registered `Symbol()` keys
(ES2023 `CanBeHeldWeakly` takes any symbol except a registered one),
`getOrInsertComputed` checked its callback only on a miss and handed the
callback `-0` uncanonicalised, `Map.groupBy` checked its callback only when it
reached an element, and four intrinsic descriptors were off (`@@toStringTag`
writable, `size` getters named `"size"`, `Map.prototype.entries` and
`Set.prototype.values` constructible). All of it is observable: test262's
`built-ins/{Map,Set,WeakMap,WeakSet}` stood at 735 of 813.

Everything below stays inside `src/js/BuiltinsCollections.cpp`
(`src/js/JsOps.cpp` has other agents' claims, so the two small descriptor
helpers are local to this file).

## What changed

**1. The constructors follow AddEntriesFromIterable / AddValuesFromIterable.**

Both constructors now honour `current_derived_this()`: with no `new.target`
they create the object `make_map`/`make_set` returns, otherwise they use the
derived `this` as-is. For `undefined`, `null`, or no argument they return that
object without touching the adder at all. Otherwise they `Get` `"set"` /
`"add"` from the new instance exactly once, throw a `TypeError` when it is not
callable — before `js_iterate` asks for `@@iterator` — and then, per entry,
WeakMap reads `"0"` and then `"1"` (letting either abrupt complete first) and
calls the adder with the instance as receiver. `js_iterate` already closes the
iterator when the visitor throws, so a throwing adder, a throwing `"1"`, or a
primitive entry each close exactly once. Ordinal and argument counts match the
spec: `set` gets `(key, value)`, `add` gets `(value)`.

**2. ES2023 weak keys: `can_be_held_weakly`.**

`require_object_key` is replaced by `can_be_held_weakly`: an object-like value,
or a `Symbol` whose stored name does not start with `"@@for:"` (fresh
`Symbol()` keys are `"@@sym:N"`, well-known symbols keep their own names, only
`Symbol.for` keys carry `"@@for:"`). `set`, `add`, `getOrInsert` and
`getOrInsertComputed` throw a `TypeError` on anything else; `get`, `has` and
`delete` return absent (`undefined` / `false` / `false`) instead of throwing.
Symbol identity is the stored string, never the description: two
`Symbol('same')` keys are distinct entries. Boxed primitives and functions keep
working as keys.

**3. `getOrInsertComputed` validates first and canonicalises `-0` (Map).**

Both the Map and WeakMap forms now check `IsCallable(callback)` before the
presence lookup, so a non-callable callback throws even for a present key.
Map canonicalises `-0` to `+0` first, so the callback receives `+0` and a
callback that wrote `-0` itself still loses to the computed value on the
overwrite path (`CollectionData::set` replaces in place, keeping insertion
order). WeakMap additionally gates the key through `can_be_held_weakly` before
reading the callback. A callback that throws after mutating the map leaves its
own writes in place and stores nothing further — test262's throw-state cases.

**4. `Map.groupBy` validates up front.**

Nullish `items` throws before the callback is read, and a non-callable callback
throws before `@@iterator` is touched. Keys still canonicalise through the
normal `set` path (`-0` reads back as `+0`). A throwing callback closes the
iterator.

**5. Four intrinsic descriptors.**

- `@@toStringTag` on all four prototypes is now `Configurable` alone
  (non-writable, non-enumerable): the old `js_define_hidden` carried
  `Writable`, so sloppy assignment overwrote it. Deleting it still falls back
  to `[object Object]`; redefining it restores the brand.
- The `size` getters are named `"get size"` with length `0`, no setter, and are
  not constructors (local `define_named_getter`, since `js_define_getter` in
  `JsOps.cpp` names them `"size"`).
- `Map.prototype.entries` (hence `Map.prototype[Symbol.iterator]`) and
  `Set.prototype.values` (hence `keys` and `Set.prototype[Symbol.iterator]`)
  are marked non-constructible while keeping their function identity.

## Verification

- **test262, targeted:** `python3 tools/conformance/run_test262.py --binary
  before=/tmp/litebird-main-08cf868 --binary now=build/litebird --jobs 2
  built-ins/Map built-ins/Set built-ins/WeakMap built-ins/WeakSet` —
  **735 → 783 of 813 (96.3%), 48 gained, 0 lost.** Every remaining failure is
  outside this file: 26 `BigInt literals are not supported` and 4 `$262 is not
  defined` (`proto-from-ctor-realm.js`).
- **test262, whole suite:** the paired run over `built-ins language annexB`
  with frozen binaries reproduces the ledger's baseline to the test and then
  adds exactly the targeted gain — **37,992 → 38,040 of 47,967, 48 gained,
  0 lost** (`fail 9,919, skip 8`; all 48 gains are in the four collection
  directories). `docs/metrics.json` carries the paired note; `make metrics`
  republishes `t262.full`.
- **Node v22.22.3 differential probe:** 25 checks (adder lookup order,
  override receiver and arguments, iterator closing, entry `"0"`/`"1"` order,
  the full weak-key matrix, `groupBy` validation, all four descriptor groups)
  print **byte-identical output** under Node and under this build; the `main`
  baseline differs on 16 of the 25. (`getOrInsertComputed` is absent from
  Node 22, so those blocks pin test262's own assertions instead.)
- **Unit suites:** new `tests/suites/914-weak-collection-constructors-and-upsert.cpp`
  pins all of the above — including `Reflect.construct` with an alternate
  `newTarget`, subclassing, callback throw-state, and a GC block proving
  traced symbol and object entries survive collection — and passes alone and
  under `make -j2 asan-suite` with no ASan/UBSan findings. `make -j2 test`:
  all suites pass (870 on `main`, plus this one), with 114/114 cross-origin
  checks.
- **Unmoved:** the default-21 test262 pair reads 15,446 → 15,446 of 15,686
  (collections are not in those directories); `make js-conformance` stays
  1154/1158, its 4 misses being `Proxy`, a string-keyed `Symbol.iterator`
  case, and two unrelated rows.

## Scoped out

- **Weak entries are held strongly.** `CollectionData` traces its keys and
  values, so entries whose keys are otherwise unreachable are never collected
  while the map or set lives: 2,000 key/value pairs referenced only by a
  `WeakMap` survive `gc()` (`alive_cells` 590 → 4,591; dropping the map
  returns to 590, as does the mapless control). Semantically invisible — a
  `WeakMap` cannot be iterated or sized — but a real memory-behavior gap that
  wants ephemeron tracing in `Heap.cpp`, deliberately not attempted here.
  Filed as `docs/tasks/914-weak-collection-entries-are-held-strongly.md`.
- The 30 remaining targeted test262 failures are BigInt literals (26) and the
  `$262` cross-realm harness (4): other lanes' rows.
