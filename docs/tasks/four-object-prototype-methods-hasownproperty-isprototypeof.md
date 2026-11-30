# Four `Object.prototype` methods (`hasOwnProperty`, `isPrototypeOf`, `propertyIsEnumerable`, `valueOf`) refused `null`/`undefined` receivers, since Phase 445

**Four `Object.prototype` methods (`hasOwnProperty`, `isPrototypeOf`, `propertyIsEnumerable`, `valueOf`) refused `null`/`undefined` receivers, since Phase 445** ([`docs/phases/445-the-receiver-that-had-to-be-an-object.md`](docs/phases/445-the-receiver-that-had-to-be-an-object.md), [finding 445](docs/findings/445-a-false-answer-where-an-object-was-required.md)). `Object.prototype.toLocaleString` already threw `TypeError` on `null`/`undefined`, but these four called `self()` directly, returning `false` (or the raw primitive for `valueOf`) instead of `ToObject(this value)`. `as_object` in `src/js/BuiltinsObject.cpp` now throws `TypeError` on `null`/`undefined` and wraps primitives via `js_to_object`, while preserving step-1 ordering (`ToPropertyKey` before `ToObject` in `hasOwnProperty`; non-object argument returns `false` before `ToObject` in `isPrototypeOf`). `toString` (§20.1.3.6) uses `ThisObject` and remains exempt. `make test` **493/493**; test262 **15,223 / 15,686** (+12 fixed, 0 broken vs `e610b56`).

## Files

`src/js/BuiltinsObject.cpp` (`as_object`, `hasOwnProperty`, `isPrototypeOf`, `propertyIsEnumerable`, `valueOf`)

## Described in

[`docs/phases/445-the-receiver-that-had-to-be-an-object.md`](docs/phases/445-the-receiver-that-had-to-be-an-object.md), [`docs/findings/445-a-false-answer-where-an-object-was-required.md`](docs/findings/445-a-false-answer-where-an-object-was-required.md), [`tests/suites/445-object-prototype-methods-refuse-null-and-undefined.cpp`](tests/suites/445-object-prototype-methods-refuse-null-and-undefined.cpp)

## Note

`ToPropertyKey` in `hasOwnProperty` and the non-object argument check in `isPrototypeOf` must run before `ToObject(this)`
