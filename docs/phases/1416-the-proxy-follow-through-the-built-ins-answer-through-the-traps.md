# Phase 1416: the Proxy follow-through — the built-ins answer through the traps

Follow-through of [ROADMAP.md row 9](../../ROADMAP.md), the `Proxy` entry of
Language tier 2;
[finding 1416](../findings/1416-the-built-ins-bypassed-the-traps-the-proxy-landed-outside-them.md).

## What was wrong

Phase 1323 gave the language a Proxy whose traps answer for every internal
method — but the answer stopped at the edge of `built-ins/Proxy`. The
built-ins that the standard hands the same internal methods kept their own
shortcuts, so a proxy of an array was not an array to them, a revoked proxy
was not refused where the standard reads the `null` handler, and a trap log
could not see the reads the spec numbers. Measured against test262 at the
claim commit (`45ffc00a2`):

- **JSON** (12 failures): the replacer allow-list asked `is_array()` of the
  storage (`value-array-proxy` wants `[0,1]` read out of a get-trap proxy of
  an array, `replacer-array-proxy` wants `IsArray(replacer)`), the array
  serializer took the fast path past `SerializeJSONArray`'s IsArray +
  LengthOfArrayLike + Get, and a proxy's non-enumerable keys wrote.
- **Function** (10, 3 cross-realm): `base-ctor-revoked-proxy` ×2 — a proxy
  revoked in its own get trap must throw from GetFunctionRealm (§7.3.36
  step 4.a) during the base-construct default, and `js_proxy_construct`
  dropped the implicit new.target (the proxy itself) before that question;
  `Symbol.hasInstance/value-get-prototype-of-err` wanted OrdinaryHasInstance
  to walk `[[GetPrototypeOf]]` and let a getPrototypeOf trap's error out.
- **Array** (11 proxy-shaped of 23): `isArray/proxy-revoked` must throw;
  `concat|filter|map|slice|splice/create-proxy` wanted ArraySpeciesCreate's
  `? IsArray(original)` (§10.4.2.3 step 3) before the species read;
  `is-concat-spreadable-proxy` and its revoked sibling wanted the default
  spreadable answer to ask IsArray; `flat|flatMap/proxy-access-count` wanted
  HasProperty-then-Get **per index** with the species made before the first
  read; `reverse/length-exceeding-integer-limit-with-proxy` wanted the four
  exchange branches — two absent places exchange with nothing.

## What changed

- **`src/js/BuiltinsProxy.cpp`** — `js_is_array_argument` (§7.2.2 IsArray for
  a script value: a proxy unwraps to its target at any depth, and the revoked
  handler at any depth is the `null` the standard reads, refused with V8's
  `Cannot perform 'IsArray' on a proxy that has been revoked`).
  `js_proxy_construct` passes the **proxy** as the effective new.target when
  the construct trap is absent (§13.3.7.6's fall-through constructs the
  target with the proxy as new.target — the instance takes `prototype`
  through the proxy's get trap, and a revoked one throws from the realm
  question, with Node's nameless-slot sentence
  `Cannot perform 'undefined' on a proxy that has been revoked`).
- **`src/js/BuiltinsJson.cpp`** — the replacer PropertyList opens with
  `? IsArray(replacer)` and is walked with LengthOfArrayLike + Get through
  the traps; SerializeJSONArray asks IsArray, then length and every place
  through `get_property` (a plain array keeps its storage fast path);
  SerializeJSONObject's key list comes from `own_keys`, which for a proxy
  answers the descriptor ask per key through the traps, so a key that is
  there but not enumerable writes nothing; InternalizeJSONProperty asks
  IsArray, walks LengthOfArrayLike then Get per index, and its delete and
  redefine reach the deleteProperty and defineProperty traps.
- **`src/js/BuiltinsArray.cpp`** — `array_species_create` asks
  `? IsArray(original)` before the species read; `isArray` routes through
  the same helper (a revoked proxy at any depth throws); concat's default
  spreadable answer asks IsArray; `flat` makes the species answer **before**
  the walk (§23.1.3.12 step 5 — the trap log sees `length`, then
  `constructor`, then the places) and FlattenIntoArray walks HasProperty
  then Get **per index** for a proxy receiver, with the recursion question
  IsArray (a proxy of an array flattens, a revoked one throws); `flatMap`
  makes the species before its first read and flattens a mapped proxy of an
  array through the same per-index walk; `reverse`'s four branches are
  exact — a place is deleted only against a place that exists, two absent
  places exchange with nothing (the middle place of an odd length is never
  asked).
- **`src/js/JsOps.cpp`** — OrdinaryHasInstance walks `[[GetPrototypeOf]]`
  step by step through `prototype_object` (whose proxy dispatch is the
  getPrototypeOf trap, §7.3.21's Repeat), so an error a trap throws is the
  walk's answer, at the first step or any later one. `js_construct`'s
  script path asks `prototype` of the new.target **first** and brings the
  GetFunctionRealm question only when the answer is not an object
  (§10.1.14), which puts the revoked-proxy throw after the get has run, as
  Node does it.
- **`src/js/JsValue.cpp`** — GetFunctionRealm's proxy rule reads the handler
  slot before the target (§7.3.36 step 4.a): a revoked callable proxy is a
  TypeError, not a walk to the target.
- **`tests/suites/1416-proxy-followthrough.cpp`** (new) — the IsArray
  sentences at one and two revocation depths, the stringify replacer/serializer/
  key-list walks, the parse injection walks, the species and spreadable
  answers, the `flat`/`flatMap` trap orders, the construct sentences, and
  the reverse pair walk, wording-pinned to Node v22.22.3.
- **`docs/tasks/*.md`** — the stale "Proxy is absent" notes of the
  array-methods, Reflect-receiver, AggregateError and `Array.fromAsync`
  rows struck with pointers to the two phases.

## Measures

- **test262** (before/after on the claim commit `45ffc00a2`): across
  `built-ins/{JSON,Array,Function,Symbol,Reflect,Proxy,Object}` (7,730
  tests): **24 pass in now and not in before; 0 pass in before and not in
  now** — the twelve JSON, ten Function (the seven non-cross-realm of them)
  and eleven Array proxy-shaped failures of the survey, `Array/prototype/
  concat/arg-length-exceeding-integer-limit` among them. `language/`
  (23,015 tests): unchanged, ±0 — the construct and instanceof rewiring
  moved nothing else. The directory totals now read: `built-ins/JSON`
  12 fewer failures than the survey, `built-ins/Array` **23 → 11**, the
  `Function` and `Proxy` remainder exactly the cross-realm pairs the
  single-realm engine cannot answer.
- **Suite**: `tests/suites/1416-proxy-followthrough.cpp` (new).
  Mutation-checked: thirteen hand mutations (revoked-IsArray ignored, the
  replacer and serializer and spreadable and species questions back to the
  storage test, the flat per-index walk off, the hasInstance chain raw, the
  GetFunctionRealm revoked check dropped, its sentence reworded, the reverse
  unconditional deletes back, the construct's proxy new.target dropped) —
  **eleven killed, two behaviourally equivalent and simplified away**: the
  enumerable key filter (a proxy's `own_keys` already answers the enumerable
  list through its descriptor asks) and the explicit proxy branch in the
  hasInstance walk (`prototype_object` already dispatches
  `[[GetPrototypeOf]]` for a proxy cell).
- **`make test`: 1,224 suites pass.**

## Not in this phase

The `arguments-realm` pairs of `built-ins/{Proxy,Function,Array,Object}` and
the `value-bigint-cross-realm`/`rawJSON` BigInt questions, the
`proxy-no-ownkeys-returned-keys-order` family of `Object`, the
`zipKeyed` eager-close ordering and `fromAsync`'s species/realm case, the
SharedArrayBuffer directory — each its own row or finding.
