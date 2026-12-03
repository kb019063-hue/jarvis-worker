# Phase 680 — a shorter array length deletes the sparse indices it passes

**Finding:** [`docs/findings/680-a-shorter-length-kept-the-sparse-places.md`](../findings/680-a-shorter-length-kept-the-sparse-places.md)

Row 79 of "Open tasks" (its text is [`docs/tasks/an-arrays-non-writable-length-was-written-through-since.md`](../tasks/an-arrays-non-writable-length-was-written-through-since.md))
listed attribute cases on a non-writable `length` as open. Before changing
anything, this phase measured them: 18 statements, run in Node v22.22.3 and on
the engine, gave identical output. Those cases were already right, through
Phase 451 and Phase 587.

One real defect came out of the same probing. `a.length = n` did not delete
a sparse index (`a[4294967294] = 1`) that sat past the new length, while
`Object.defineProperty(a, 'length', { value: n })` did. test262
`built-ins/Array/length/S15.4.5.2_A3_T4.js` was the failing case.

## What changed

`src/js/JsValue.cpp`, `JsValue::set_property`, the array branch. The sweep of
the property map that a shorter length runs was gated on `has_accessors` and
skipped every entry that was not a dense hole. It now runs whenever the new
length is below the old one, and considers every map index in
`[new, old)`. The refusal rule is unchanged: a non-configurable index ends the
sweep and the length stays just past it.

## The suite

`tests/suites/680-array-length-shrink-deletes-sparse-indices.cpp` collects ten
groups of expectations taken from Node, through both `a.length = n` and
`Object.defineProperty`:

- the reported index is gone after a shorter assignment, and after a shorter
  `defineProperty`;
- lower and higher sparse indices go together;
- an index below the new length stays;
- a non-configurable sparse index stops the shrink, silently in sloppy code,
  with `TypeError` in strict code, and `Reflect.set` returns `false`;
- a sealed array keeps its sparse index and cannot shrink past it;
- a sealed array can still grow;
- an accessor on a sparse index is deleted;
- grow then shrink keeps low places and drops high ones;
- length 0 clears everything.

Run against the pre-fix `JsValue.cpp`, the suite fails on the reported
assertions (`sparse index after shrink: 4294967294 !== undefined`).

## Checks

```
make test                 700/700 suites
make js-conformance       1153/1158 (unchanged)
make dom-conformance      678/678 (unchanged)
test262, before vs now:
  built-ins/Array, Object, Reflect, JSON   6813 tests   +1 pass, 0 lost
  language/expressions, statements, arguments-object, types   20842 tests   0 change
```
