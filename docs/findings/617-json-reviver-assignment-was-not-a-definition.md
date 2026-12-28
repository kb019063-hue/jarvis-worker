# Finding 617: Reviver write-back was assignment, not CreateDataProperty

The JSON reviver walk checked one configurable bit and then used
`JsValue::set_property`. That is assignment, not the standard's
CreateDataProperty. Configurable own accessors could intercept or refuse
the revived value, inherited setters could run, writable/enumerable flags
were not reset, and a deleted `__proto__` could change the prototype.
The partial check also missed dense sealed array indices and absent holes
on non-extensible arrays.

The write-back now uses an internal CreateDataProperty entry point and
ignores a normal false definition result, while preserving abrupt
completions. Non-array objects reuse the native parsed-descriptor validator
with value/writable/enumerable/configurable fields set directly. No author
reflection method or descriptor prototype getter is consulted.

Real array indices reuse Array methods' existing own-index writer. Its
validation/storage logic is shared with a false-returning rejection mode;
the original Array callers still throw with the same messages. This avoids
duplicating array storage rules or converting every dense element to a map
entry.

The 50-check suite passes in Node v22.22.3 and the fixed plain engine; the
saved base fails 34. Paired JSON/Array/Object.defineProperty/Reflect.defineProperty
test262 stays 4,213/4,392, with zero gains/losses.

## Related defect left open

The generic Object/Reflect plain-array descriptor shortcut still uses Set.
Direct reflection can invoke an inherited setter, accept a forbidden sealed
index reconfiguration, or throw instead of returning false when growing
past readonly length. JSON avoids that shortcut through the shared array
writer; this task does **not** fix reflection's path. A new open task row
and the phase's reproductions record it.

See [Phase 617](../phases/617-json-reviver-defines-data-properties.md) for
references, exact reproduction and validation scope.
