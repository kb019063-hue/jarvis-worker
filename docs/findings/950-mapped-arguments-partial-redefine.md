# Mapped arguments cleared their mapping before delete succeeded and redefined from placeholder storage

**Finding 950** ([phase 950](../phases/950-mapped-arguments-partial-redefine.md),
[task](../tasks/938-mapped-places-lose-their-value-on-a-partial-redefine.md),
PR #950).

## Root causes

Once a partial descriptor (e.g. `{ configurable: false }`) touched a mapped
`arguments` index, `MappedArguments::defining` moved the index from the dense
`array_elements` vector into `self->properties` as a hole with
`entry.second = undefined` as a placeholder, relying on `get` and
`host_value` to read the live parameter binding instead.

Two paths bypassed that invariant and caused all 14 failing
`language/arguments-object/mapped/*` test262 cases:

1. **Premature unmapping on refused `delete` (8 of 14 failures).**
   `MappedArguments::remove` cleared `m_names[index]` *before* letting
   `JsValue::delete_property` check `PropertyMap::Configurable` or
   `sealed`/`frozen`. On a non-configurable mapped place, `delete` returned
   `false` (or threw `TypeError` in strict mode) as required, but the slot
   was already unmapped — so every subsequent read fell through to the
   `undefined` placeholder and parameter/element writes stopped aliasing.

2. **Placeholder and stale-element readback during `define_parsed_descriptor` (6 of 14 failures).**
   `JsValue::define_property` unconditionally populates `definition.value = &value`,
   so `define_parsed_descriptor` computes `new_value` when a descriptor omits `value`.
   For an existing map entry it copied `existing->second` (the `undefined`
   placeholder!) without calling `exotic->host_value`; for a still-dense
   element it copied `array_elements[index]` (stale if the parameter had been
   reassigned). `MappedArguments::defining` then wrote that bogus value back
   into the parameter binding and, on `{ writable: false }`, snapshotted it
   into `properties` while unmapping.

Three coupled §10.4.4 gaps were fixed alongside them in the same two files
(`src/js/JsEval.cpp`, `src/js/BuiltinsObject.cpp`):

- `descriptor_for` returned stale `array_elements[index]` without calling
  `host_value` on still-dense mapped slots (§10.4.4.1).
- `Object.seal` + `defineProperty` blanket-refused valid redefines on dense
  elements (and punched an array hole before checking!), while `Object.freeze`
  only flipped `cell->frozen` without snapshotting and unmapping live mapped
  indices (§7.3.15).
- `make_arguments_object` populated `m_names` left to right across all formal
  parameters, wrongly mapping unpassed parameters (`i >= args.size()`) and
  earlier occurrences of duplicate parameter names (§10.4.4.7 steps 17–21).

## Side observations (left out of scope)

- **V8 12.4 quirks observed in Node v22.22.3 during differential probing:**
  (a) applying `{ enumerable: false }` and then `{ configurable: false }` in
  two separate `Object.defineProperty` calls detaches the parameter map in
  Node v22.22.3 (`8|7`), whereas `{ enumerable: false, configurable: false }`
  in one call keeps it (`8|8`); Litebird keeps the mapping in both per
  ECMA-262 §10.4.4.2; (b) `Object.freeze(arguments)` after
  `{ enumerable: false }` leaves index `0` writable and configurable in Node
  v22.22.3, whereas Litebird freezes and unmaps it per §7.3.15.
- **Pre-existing typo in `tests/suites/372-arguments-is-an-object.cpp` (line 63):**
  `f('x')` returns `arguments.callee` (the function `f`, not `arguments`), so
  `Object.getOwnPropertyDescriptor(f('x'), 'callee').enumerable` throws an
  uncaught `TypeError` swallowed by `js.eval(...)` before the later blocks
  run (unchanged from `main`). Running the script with a helper returning
  `arguments` passes with 0 failures on both Node v22.22.3 and this build.
- **Pre-existing `JSON.stringify(arguments)` formatting:** prints `[20,2]`
  instead of `{"0":20,"1":2}` because `arguments` has `is_array = true`
  (unrelated to exotic redefine).
