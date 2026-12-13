# A sealed array cannot shrink across an absent tail index

Found in Phase 1069's independent neighbour matrix, on main and with that
phase: `var a = [1, , ]; Object.seal(a); a.length = 1` leaves `a.length` at
2 here, while Chromium 158 and Node 22.22.3 both answer 1. `pop()` and
`shift()` also fail when their length change crosses only absent indices.
The length setter in `src/js/JsValue.cpp` refuses every sealed shrink before
examining which indices actually exist. Non-configurable own indices must
still stop a shrink at the correct point; holes do not.

**Done in Phase 1082:** assignment and definition now shrink across holes,
stopping just after the highest non-configurable own index and preserving
partial effects and length writability. On 2,000 Chromium and Node answers,
271 differences were mended and none lost; see
[phase 1082](../phases/1082-sealed-array-length.md). Other array-method and
sparse-length issues remain separate.

## Files

`src/js/JsValue.cpp`, `src/js/BuiltinsObject.cpp` and `include/litebird/js/Heap.hpp` (array length paths), tests of its own.

## Described in

[Phase 1069](../phases/1069-nonextensible-array-holes.md),
`tests/array/1069-array-neighbours.{html,js}`.
