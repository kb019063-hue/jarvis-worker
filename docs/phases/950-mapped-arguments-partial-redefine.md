# Mapped arguments keep their binding and value on partial redefine

**Phase 950, finding 950.** A sloppy simple function's `arguments` object is
a mapped arguments exotic object (ECMA-262 §10.4.4). Partial redefines
(descriptors that set attributes such as `{ configurable: false }` or
`{ writable: false }` without a `value` field) and refused deletes dropped
the parameter binding or overwrote it with `undefined` (or a stale initial
argument value):

```js
function f(a) {
    Object.defineProperty(arguments, "0", { configurable: false });
    return [delete arguments[0], a, arguments[0]].join(',');
}
f(1); // Node v22.22.3: "false,1,1"; before: "false,1,"
```

All 14 failing `language/arguments-object/mapped/*` test262 cases stemmed
from this family (`mapped-arguments-nonconfigurable-delete-{1..4}`,
`mapped-arguments-nonconfigurable-strict-delete-{1..4}`,
`mapped-arguments-nonconfigurable-nonwritable-{2,3,5}`,
`nonconfigurable-nonenumerable-nonwritable-descriptors-set-by-param`,
`nonconfigurable-nonwritable-descriptors-define-property-consecutive`, and
`nonconfigurable-nonwritable-descriptors-set-by-param`).

## What changed

1. **Check configurability and integrity before unmapping on delete**
   (`src/js/JsEval.cpp`, `MappedArguments::remove`).
   Per ECMA-262 §10.4.4.5 `[[Delete]]`, the parameter mapping is dropped
   only when `OrdinaryDelete` succeeds. Previously `remove` cleared
   `m_names[index]` unconditionally before returning to `JsValue::delete_property`,
   so a refused sloppy, strict, or `Reflect.deleteProperty` delete on a
   non-configurable or sealed/frozen mapped slot silently detached the index
   and exposed the `undefined` placeholder in `self->properties`. `remove`
   now refuses (`result = false`, returning `true`) without clearing
   `m_names[index]` when `self->frozen || self->sealed` or the existing
   property-table entry lacks `PropertyMap::Configurable`.

2. **Consult `exotic->host_value` for mapped reads in `descriptor_for` and `define_parsed_descriptor`**
   (`src/js/BuiltinsObject.cpp`).
   - `descriptor_for` now calls `host_value` on still-dense array elements
     (matching the map-entry branch directly beneath it, §10.4.4.1), so
     `Object.getOwnPropertyDescriptor(arguments, "0").value` tracks parameter
     reassignments even before any redefine.
   - `define_parsed_descriptor` (reached only for `ObjectClass::Arguments` on array indices,
     since ordinary arrays exit early via `define_array_index_descriptor`)
     now refreshes `element_value` via `host_value` before making a dense
     slot a hole, refreshes `current_value` for non-writable `SameValue`
     checks, and refreshes `new_value` via `host_value` when `value.present`
     is false on an existing non-accessor entry (§10.4.4.2 step 4.a.ii). That
     prevents a first partial redefine from reverting `a` to a stale dense
     element and prevents a second partial redefine (such as
     `{ writable: false }` after `{ configurable: false }`) from writing or
     snapshotting the `undefined` placeholder.

3. **Preserve prior attribute bits in `MappedArguments::defining` and guard frozen sets**
   (`src/js/JsEval.cpp`, `MappedArguments::defining` and `MappedArguments::set`).
   When `enumerable` or `configurable` is omitted in a `PropertyDefinition`,
   `defining` now starts from any existing entry's attribute flags rather
   than resetting omitted bits to `true`, and `set` refuses writes when
   `self->frozen` is set.

4. **Honour `Object.seal` and `Object.freeze` on mapped arguments**
   (`src/js/BuiltinsObject.cpp`, `define_parsed_descriptor` and `Object.freeze`).
   - `define_parsed_descriptor` validates `element_there && (cell->sealed || cell->frozen)`
     *before* converting the dense slot into a hole, so a refused redefine
     leaves the slot intact, while allowing legal redefines on sealed (still
     writable) or frozen (`SameValue`) slots and initializing `flags` with
     the sealed/frozen bits cleared.
   - `Object.freeze` snapshots each live mapped index's `host_value` and
     unmaps it via `define_property` with `Writable` and `Configurable`
     cleared (preserving `Enumerable`) per §7.3.15 `SetIntegrityLevel`, so
     later parameter writes do not mutate a frozen `arguments` object.

5. **Map only passed arguments and only the final duplicate parameter name**
   (`src/js/JsEval.cpp`, `JsInterpreter::make_arguments_object`).
   Walk formal parameters right to left per §10.4.4.7 steps 17–21 so
   unpassed parameters (`index >= args.size()`) and earlier occurrences of
   duplicate parameter names stay unmapped (including `function(a, a){}`
   called with one argument).

## Verification

- **test262, targeted (`language/arguments-object`):** paired run
  `python3 tools/conformance/run_test262.py --binary before=/tmp/litebird-main
  --binary now=build/litebird --jobs 2 language/arguments-object` —
  **243 → 257 of 263 (97.7%), +14 gained, 0 lost**; all 43 tests under
  `language/arguments-object/mapped/*` pass. The 6 remaining failures in
  `language/arguments-object` are pre-existing non-mapped cases
  (`10.6-13-a-{2,3}`, `10.6-6-2`, `10.6-7-1`, `S10.6_A5_T{3,4}`).
- **test262, broader paired sweep** (`built-ins/Object`, `built-ins/Reflect`,
  `built-ins/ThrowTypeError`, `language/arguments-object`,
  `language/function-code`, `language/expressions/delete`,
  `language/expressions/function`, `language/statements/function`, `annexB`):
  **5,332 → 5,346 of 5,928 (90.2%), +14 gained, 0 lost**.
- **Node v22.22.3 differential probes:** 30 probe blocks (repro, sloppy and
  strict `delete`, `Reflect.deleteProperty`, consecutive non-configurable →
  non-writable with/without intervening writes, parameter writes before
  first redefine, dense `getOwnPropertyDescriptor`, `{ value: undefined }`,
  `{ value, writable: false }`, refused redefines, post-unmap `SameValue`
  including `-0`, accessor unmapping and partial accessor redefine,
  `Object.seal`, `Object.freeze`, unpassed and duplicate parameters,
  descriptor getter side-effect, delete+redefine, `Object.keys/values/entries/assign`,
  `Array.prototype.slice.call`). All match Node v22.22.3 byte for byte
  except two V8 12.4 bugs where Litebird follows ECMA-262 (documented in
  [finding 950](../findings/950-mapped-arguments-partial-redefine.md)) and
  pre-existing `JSON.stringify(arguments)` formatting (`[20,2]` vs
  `{"0":20,"1":2}`, untouched).
- **Unit & conformance suites:** new
  `tests/suites/950-mapped-arguments-partial-redefine.cpp` passes alone;
  suites `372`, `602`, `645`, and `938` pass alone; full `./build/test_suite`
  passes **901/901**; `make js-conformance` holds **1154/1158** (90/90
  everyday probe); `verify_gc_stress.py --corpus
  tests/gc-conformance/mapped-arguments.dat` passes **3/3 cases (9/9 runs,
  62 collections served, 0 differed)**.
