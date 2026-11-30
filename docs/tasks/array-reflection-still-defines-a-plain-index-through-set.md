# Array reflection still defines a plain index through Set.

**Array reflection still defines a plain index through Set.** Phase 617 found that `Reflect.defineProperty` on an array hole can invoke an inherited setter and fail to create an own property; the plain-attributes shortcut also accepts configurable:true on a sealed dense index. Growing beyond readonly length throws even with Reflect's false-returning mode. JSON now bypasses this path, but direct Object/Reflect definitions still need one validated own-index implementation.

**Done in Phase 632** ([phase](docs/phases/632-array-reflection-defines-indices-directly.md), [finding](docs/findings/632-the-shortcut-that-was-assignment.md)): the plain-attributes shortcut in `define_parsed_descriptor` routes through `create_array_data_property` — the own-index writer the Array methods and the JSON path share, now declared in `JsBuiltins.hpp` with the caller's throwing mode — so an inherited setter never runs and the place is always made own. The integrity-protected half is validated at the shortcut: §10.1.6.3 allows a value change on a non-configurable *writable* element (a sealed array's places are; a frozen array's are not) and the SameValue no-change even when it does not, where the writer refuses every definition for its full-true callers; and the shortcut's `plain_attributes` derived "keep" from an element's usual attributes, which is wrong exactly when a sealed element's `configurable` is false. Growth past a read-only length is refused the way the caller asks: `Reflect.defineProperty` answers `false` where it threw, `Object.defineProperty` keeps its TypeError, and in-range writes on a read-only-length array still work. A descriptor with no `value` keeps what the element holds.

`tests/suites/632-array-reflection-defines-indices-directly.cpp` is red on the old tree ("hole+setter: defined own: wrong result", asserted at line 161); every expected value is Node v22.22.3's, probed shape by shape, the six inherited-setter probes answering line-for-line the same on both engines. js- 1153/1158, dom- 678/678, WPT 9570/9824 unchanged; `make test` 655 suites.

## Files

`src/js/BuiltinsObject.cpp` (`define_parsed_descriptor` array-index shortcut), `src/js/BuiltinsArray.cpp` (`create_array_data_property`, now shared), `include/litebird/js/JsBuiltins.hpp`, `tests/suites/632-array-reflection-defines-indices-directly.cpp`

## Described in

Phase 617 / finding 617; [`docs/phases/632-array-reflection-defines-indices-directly.md`](docs/phases/632-array-reflection-defines-indices-directly.md); [`docs/findings/632-the-shortcut-that-was-assignment.md`](docs/findings/632-the-shortcut-that-was-assignment.md)

## Note

One validated own-index writer, two questions asked of it: the JSON and Array-method callers ask full-true attributes and refuse integrity-protected elements outright, `defineProperty` asks attributes-unchanged and allows the writable value change — the half is validated at the caller, the store stays the writer's.
