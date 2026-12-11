# A sealed array cannot shrink across an absent tail index

Found in Phase 1069's independent neighbour matrix, on main and with that
phase: `var a = [1, , ]; Object.seal(a); a.length = 1` leaves `a.length` at
2 here, while Chromium 158 and Node 22.22.3 both answer 1. `pop()` and
`shift()` also fail when their length change crosses only absent indices.
The length setter in `src/js/JsValue.cpp` refuses every sealed shrink before
examining which indices actually exist. Non-configurable own indices must
still stop a shrink at the correct point; holes do not.

**Still open:** all of it. Measure sparse and dense holes, mapped properties,
partial shrinks across a non-configurable index, and strict, reflective and
array-method writes before changing the ArraySetLength logic.

## Files

`src/js/JsValue.cpp` (array length setter), tests of its own.

## Described in

[Phase 1069](../phases/1069-nonextensible-array-holes.md),
`tests/array/1069-array-neighbours.{html,js}`.
