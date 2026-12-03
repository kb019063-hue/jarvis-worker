# Finding 680 — a shorter length kept the sparse places it passed

**Severity:** wrong answers from a plain assignment. `a.length = n` on an array
that held a sparse index (one past its dense storage, written as a plain data
property) shortened the array but kept the index: `a[4294967294]` still read
its value, `hasOwnProperty` said it was there, and `Object.keys` listed it.
The same shrink through `Object.defineProperty(a, 'length', { value: n })` was
correct.

**Found by:** row 79's own open clause. `docs/tasks/an-arrays-non-writable-length-was-written-through-since.md`
listed the non-writable length's attribute cases as open and measured. Probing
them against Node v22.22.3 showed those were already right (18 cases, identical
output). test262 `built-ins/Array/length/S15.4.5.2_A3_T4.js` did not: it sets
`x[4294967294]`, sets `x.length = 2`, and expects the index gone.

**Cause:** `JsValue::set_property`, the array branch of the assignment path
(§10.4.2.4 ArraySetLength, the second of the two copies the Phase 428 note
warns about). Its sweep of the property map ran only `if (obj->has_accessors
&& next < previous)`, and inside it skipped every entry for which
`!is_array_hole(at)` held. A plain sparse index is neither an accessor nor a
dense hole, so it passed both tests and was never deleted. The
`defineProperty` copy in `BuiltinsObject.cpp` has no such gate and was correct.

**What changed:** `src/js/JsValue.cpp` sweeps every map index in
`[new length, old length)` whether or not an accessor is present, and no longer
asks `is_array_hole`. A non-configurable index still stops the sweep and the
length ends just past it (Phase 680's suite checks this, sloppy and strict).

**What this does not fix:**

- `built-ins/Object/defineProperty/coerced-P-shrink.js` and its neighbours need
  resizable ArrayBuffers and typed arrays. Those are not this row.
- `built-ins/Array/length/define-own-prop-length-overflow-realm.js` needs
  `$262`, which the engine has not.
