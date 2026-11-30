# Phase 632 — array reflection defines a plain index without Set

Task: AGENTS.md row 21, "Array reflection still defines a plain index through
Set" (found in Phase 617); finding 632; agent Dotterel.

## What was wrong

`define_parsed_descriptor`'s plain-attributes shortcut for an array index
called `object.set_property(key, value)` — assignment, where
`Object.defineProperty` and `Reflect.defineProperty` are
[[DefineOwnProperty]]. On a sealed dense index the shortcut also accepted
`configurable: true` (Node answers `false`), and growth past a read-only
length threw even in `Reflect.defineProperty`'s false-returning mode.

## What changed

1. **The plain-index shortcut routes through the validated writer.**
   `create_array_data_property` (`src/js/BuiltinsArray.cpp`, the own-index
   CreateDataProperty the Array methods and Phase 617's JSON path share, now
   declared in `JsBuiltins.hpp` with the caller's throwing mode) does the
   definition: extensibility, integrity levels, read-only length — refused
   the way the caller asks, `Object` throwing and `Reflect` returning false —
   and the setter-free store. The inherited setter no longer runs anywhere
   on this path, and the place is always made own.
2. **The integrity-protected half is validated in the shortcut.** The
   writer refuses every definition on a sealed or frozen element, because
   its JSON and Array-method callers ask full-true attributes — but §10.1.6.3
   allows a value change on a non-configurable *writable* element (a sealed
   array's places are; a frozen array's are not) and the same-value
   no-change even when it does not. The shortcut's `plain_attributes` also
   assumed the kept attributes are an element's — true, true, true — and a
   sealed element's `configurable` is false, so an ask of `true` there is a
   change and is refused. The store is the writer's tail's: into the
   element, setter-free, attributes untouched.
3. **A descriptor with no `value` keeps what the element holds.** The old
   shortcut skipped the write when no value was asked; the writer always
   stores, so the no-value case returns before it (a missing field on an
   existing element means "keep").
4. **`length` keeps its assignment semantics** in the shortcut: the
   read-only-length handling above it (§10.4.2.4) is what a length
   definition needs, and the value path there is unchanged.
5. **The read-only-length refusal respects the throwing mode.** The
   pre-shortcut §10.4.2.4 step 4.a check threw unconditionally; `Reflect`
   now gets its `false`.

## What was measured

- `tests/suites/632-array-reflection-defines-indices-directly.cpp`
  (655 suites): the inherited-setter shapes (in-range hole, in-range
  element, past the end — the setter silent in all three, the place own),
  sealed and frozen indices (value change allowed on sealed, refused on
  frozen, `configurable: true` refused on both), the read-only-length
  split (Reflect false, Object TypeError, in-range writes fine), partial
  defaults (no value keeps; a new index's missing fields false),
  `defineProperties` (plural), and the Array methods' and JSON's stores
  unchanged. Red on the old tree: "hole+setter: defined own: wrong result",
  asserted at line 161.
- Every expected value is Node v22.22.3's, probed shape by shape — the
  six inherited-setter probes answer line-for-line the same on both
  engines, and the four integrity probes after the fix.
- `make test` 655; js-conformance 1153/1158, dom-conformance 678/678, WPT
  9570/9824 — unchanged.

## Still open

- The refusal message for a frozen index is the engine's
  ("Cannot redefine property: 0") where Node's names the property with
  quotes; the suite asserts in the contains-form the Phase 599 convention
  uses.
- Very sparse indices (past the writer's `kMaxDenseGap`) take the map path
  and were not reshaped here; the writer's own behavior there is measured
  by the Array-method corpus and is unchanged.
