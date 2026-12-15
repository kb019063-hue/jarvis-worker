# `Promise.allKeyed` and `Promise.allSettledKeyed` exist

**Phase 1101, [finding 1101](../findings/1101-promise-allkeyed-and-allsettledkeyed-were-undefined.md).**
The last open piece of the row "`Iterator.concat`, `Iterator.zip` and
`Iterator.zipKeyed` exist"
([task](../tasks/982-iterator-concat-iterator-zip-and-iterator-zipkeyed-exist.md)):
the keyed forms of the promise combinators, from the await-dictionary
proposal (Stage 3). `Promise.allKeyed` and `Promise.allSettledKeyed` were
`undefined`. Where `all` and `allSettled` walk an iterable, these walk the own
keys of an object — every enumerable one, strings and symbols, in
`[[OwnPropertyKeys]]` order — and answer with a null-prototype object that has
one data property per key.

No engine has them: Node v22.22.3 and Chromium 158 answer `undefined` for
both. The oracle is the proposal's `spec.emu`, and the pinned test262 carries
89 tests written against it — 45 under `built-ins/Promise/allKeyed`, 44 under
`built-ins/Promise/allSettledKeyed`.

## What changed

- **`src/js/Promise.cpp`**, beside `run_combinator`:
  - `KeyedCombinatorState` holds the entries (key, value) in key order, the
    count of outstanding entries and the capability's two functions. It lives
    in a hidden object with a `trace_extra` that marks it, as
    `CombinatorState` does, so a collection while the promises are pending
    keeps the values.
  - `make_keyed_result` is CreateKeyedPromiseCombinatorResultObject: an object
    with no prototype and one `js_create_data_property` per entry. A key
    named `__proto__` is an ordinary property of it, and a key named `then`
    is one too — a callable one makes the answer a thenable the returned
    promise adopts.
  - `make_keyed_handler` is an entry's `onFulfilled` and, for
    `allSettledKeyed`, its `onRejected`: a function of length 1 with no name
    and no `[[Construct]]`, over the `[[AlreadyCalled]]` record the two
    share. `allKeyed` passes the capability's own reject as `onRejected`
    instead, as the spec does, so that one is not guarded.
  - `run_keyed_combinator` is the method. NewPromiseCapability (a `this` that
    is not a constructor throws — the one failure that is not a rejection),
    GetPromiseResolve (an abrupt read, or a `resolve` that is not callable,
    rejects), a `promises` that is not an object rejects with a new
    `TypeError` naming the method. Then the walk: the key list is a snapshot,
    each key's enumerability is asked for when the key is reached, then
    `Get`, `Call(promiseResolve, ctor, «value»)` and `Invoke(nextPromise,
    "then", «onFulfilled, onRejected»)`; the initial 1 comes off after the
    loop. Every abrupt completion rejects the capability.
  - `allKeyed` and `allSettledKeyed` on the constructor, by
    `js_define_method(ctor, …, 1, …)`.
- **`src/js/BuiltinsObject.cpp`**, declared in
  `include/litebird/js/JsBuiltins.hpp`: the two own-property questions the
  walk asks. `js_own_property_keys` is `[[OwnPropertyKeys]]()`: the string
  keys as `reflected_own_keys` gives them (a cross-origin Window or Location
  answers with what it exposes), then the symbol keys of the object's own
  table in creation order. `js_own_property_is_enumerable` is
  `[[GetOwnProperty]](key)` reduced to the one attribute the walk reads,
  through `descriptor_for`, so every kind of object the engine has is
  described as `Object.getOwnPropertyDescriptor` describes it.

The order of two steps is the whole of the trick. `remaining` is raised
**before** `then` is invoked: a thenable that answers at once would otherwise
resolve the capability once per entry. Counting after the call makes the
suite's model disagree at once — on `function`, `frozen` and `a number of
keys` among the named cases, and on the first generated sources.

## Verification

- **test262, targeted:** `python3 tools/conformance/run_test262.py --binary
  before=/tmp/litebird-1101-base --binary now=build/litebird --jobs 2
  built-ins/Promise/allKeyed built-ins/Promise/allSettledKeyed` —
  **2 → 81 of 89 (91.0%), 79 gained, 0 lost**. The 8 that fail do so on both
  binaries: 6 need a `Proxy` the engine does not have
  (`getownproperty-returns-undefined`, `getownproperty-throws` and
  `ownkeys-throws` in each directory), 2 parse a BigInt literal
  (`arg-not-object-reject-bigint` in each).
- **test262, `built-ins/Promise`:** the same pair over the whole directory —
  **614 → 693 of 732 (94.7%), 79 gained, 0 lost**.
- **test262, whole suite:** the paired run over `annexB built-ins language`
  with frozen binaries reads **39,092 → 39,171 of 47,967 (81.7%), 79 gained,
  0 lost** (fail 8,788, skip 8): 40 in `built-ins/Promise/allKeyed` and 39 in
  `built-ins/Promise/allSettledKeyed`, and nothing else (the base binary
  reproduces the ledger's 39,092 to the test). Recorded in
  `docs/metrics.json` (`make metrics` republishes `t262.full`).
- **No engine oracle, so the spec text is the model:**
  `node -p "typeof Promise.allKeyed"` answers `undefined` on Node v22.22.3.
  The suite transcribes PerformPromiseAllKeyed as a JavaScript model and
  compares the engine's log of every observable step — getters, `resolve`,
  `then`, the capability's resolve and reject, and the answer — with the
  model's, case by case: **46 named cases and 3,000 generated ones (1,500
  sources × both methods), 0 mismatches**. The named cases cover plain
  values, index and symbol key order, non-enumerable and inherited keys,
  accessors, getters that delete, hide, add or delete themselves, a getter
  that throws, rejected values, a thenable that answers twice, a `resolve`
  that throws, a `then` that throws, the empty object, a null prototype,
  `__proto__` and `then` keys, an array, a String wrapper, a function, a
  frozen object and forty keys.
- **Unit suites:** new `tests/suites/1101-promise-allkeyed-and-allsettledkeyed-exist.cpp`
  pins the shape of the two methods (length, name, descriptors, not a
  constructor), the answer and its descriptors, key order, the kinds of
  object that answer by own keys, the rejection of `allKeyed` with the reason
  it was given,
  the entry objects of `allSettledKeyed`, what is refused and how (rejection
  against throw), the order capability → `resolve` → `promises`, the walk's
  order and what a getter does to later keys, an abrupt getter, the
  thenable guards, a subclass, and a collection while three promises are
  pending. It is mutation-tested (the count moved after `then`, above) and
  passes alone and under `make -j2 asan-suite` with no ASan/UBSan findings.
  `make -j2 test`: all 999 suites pass, with 114/114 cross-origin checks.
- **Unmoved:** `make conformance` 1973/1973; `make js-conformance` 1154/1158
  (everyday 90/90); `make dom-conformance` 678/678 (everyday 68/68); `make
  url-conformance` 1188/1188; `make wpt` 9570/9824 (254 as listed, 0
  unlisted); `make xml-conformance` 1718/1718 (261 canonical forms, 2,585
  documents); `make diff-trees` 1,500 trees equal in each of its four runs;
  `make diff-xml` 4,000 documents, 0 differ, 3,000/3,000 round trips.
  The seven fuzz targets, run on the plain build (`build-asan/litebird` is
  CI's, so `make fuzz` as one target cannot run here): `fuzz_parser.py` 400
  mutations, 0 findings; `fuzz_pipeline.py` 400 runs, 0 findings;
  `fuzz_xml.py` 600 mutations of 3,074 documents, 0 findings; `make
  fuzz-media` 2,400 cases clean; `make fuzz-color` 5,009 inputs, 0 crashes;
  `make fuzz-brotli` 2,000 mutation inputs clean; `make fuzz-network`
  57 curated cases and 150 mutations, 0 findings.

## What is still open

- The 8 test262 tests of the two directories that need `Proxy` or BigInt
  literals; they fail as they did before.
- `Reflect.ownKeys` and `Object.getOwnPropertyDescriptors` leave out
  `Symbol.species` on `Promise`, `Array`, `RegExp`, `Map` and `Set`: a new
  row, [task 1101](../tasks/1101-reflect-ownkeys-leaves-out-symbol-species.md).
  `js_own_property_keys` reads the object's symbol table and lists it, so the
  keyed combinators do not share the defect.
