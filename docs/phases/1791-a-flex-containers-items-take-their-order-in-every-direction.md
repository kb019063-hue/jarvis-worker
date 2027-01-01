# Phase 1791: a flex container's items take their `order` in every direction

[Finding 1791](../findings/1791-task-1667-was-done-twice-and-stayed-open.md).
The task is finished:
[1667-a-flex-container-places-its-items-in-document-order](../tasks/1667-a-flex-container-places-its-items-in-document-order.md).

## What was wrong, and what already fixed most of it

The task, measured 3 December 2026: `order` is parsed and computed,
but `layout_flex` places items in document order. Phase 1667 (same
numbering cycle) already landed the placement fix — the in-flow
list is stable-sorted by `flex_order` where it is built — and
Phase 1696 landed the matching paint order in `PaintCommand.cpp`.
Both are on `main`; the task's row stayed open because Phase 1667's
suite held only its three row cases, and its hit-testing bullet
cannot be measured here at all (`document.elementFromPoint` answers
`null` for every element; a stub of its own row, as Phase 1696
records).

## What this phase measured

The boundaries the two landed phases did not hold, in one suite —
`tests/suites/1791-flex-items-are-placed-in-order-modified-document-order.cpp`:
Phase 1667's row table (order 2/1 of 50/30px at x 30, 0; order
1/1/0 of 50/30/20 at 20, 70, 0; row-reverse order −1/0/1 at 250,
220, 200, in a 300px row), then a column container (order 2's 10px
item below order 1's 20px), column-reverse, a wrapped row (the
order-modified list breaks the lines: orders 3,1,2,0 of 40px in a
100px container wrap as (0,1) then (2,3)), wrap-reverse (the first
of those lines at the cross-end), a column-wrap container (orders
2,0,1 of 30×20px in a definite 30px height: one item per column,
the three lines stretched to 100px each across the 300px cross
size), an rtl row (order 0's 30px at the right edge x=270, order
1's 50px beside it at 220), and a relative-shifted overlap (the
order-2 item's box at its placed x=100 shifted to 50, over its
order-1 neighbour).

Every value is the one CSS Flexbox 1 §5.4/§9.3 and Chromium 158
give, and the engine on `main` already produces all of them: no
engine change. Two of my first expected rows disagreed with the
engine and both were my arithmetic (a mis-sort of orders 1 and 2,
and the column lines' stretch), resolved by reading the spec
paragraphs, not by adjusting the engine. The suite now holds the
rows so the next reader need not re-derive them.

Left where the record already keeps them: hit testing by
`elementFromPoint` (the engine-wide stub, task 1696's note),
`order: calc(...)` (the `<integer>` calc row, task 1237), and
baseline placement of flex items, which this task explicitly
excluded and which remains unimplemented (`align-self: baseline`
is read as a value since Phase 1546 and placed nowhere in flex;
grid placement of it landed in Phase 1755).

## Measured

`make test-in-stretches` passes every suite (1,482 with this one
added, plus the 114 cross-origin checks). `make js-conformance`
1203/1203, `make dom-conformance` 678/678, `make wasm-conformance`
1226/1236 (10 listed, 0 unlisted) and `make wpt` 20326/20856 (530
listed, 0 unlisted). check-numbers, check-suites and check_docs
pass. The earlier flex-order suites (1667's placement, 1696's
paint, 1546's two baseline suites) pass on this tree.
