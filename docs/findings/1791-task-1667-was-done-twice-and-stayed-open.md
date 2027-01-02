# Finding 1791: task 1667 was done twice and stayed open

- **Phase:** [1791](../phases/1791-a-flex-containers-items-take-their-order-in-every-direction.md)
- **Suite:** `tests/suites/1791-flex-items-are-placed-in-order-modified-document-order.cpp`
- **Date:** 2026-12-31

## What a page saw

```css
.f { display: flex; width: 300px; }
```
```js
// items: order:2 (50px), then order:1 (30px), each 10px high
// Chromium 158: x = 30, 0
// engine at the task's measurement (3 Dec 2026): x = 0, 50
```

## What was found

1. **The fix predates the row's closure by two phases.**
   Phase 1667 stable-sorted the in-flow list by `flex_order` where
   `layout_flex` builds it, and Phase 1696 gave the painter the
   same list (`paint_order_children` in `PaintCommand.cpp`, its
   comment citing "the order Phase 1667 places them in"). The
   AGENTS.md row stayed open on the strength of Phase 1667's own
   "Not in this phase" list: its suite held the three row cases
   only, so column containers, wrapped lines, rtl and the
   hit-testing bullet were unmeasured, and an unmeasured bullet
   keeps a row open however correct the code is. This phase
   measured those boundaries (all already right) and held them in
   a suite; that, not an engine change, is the work that closes
   the row.
2. **A probe disagreement is not yet an engine defect.** My first
   run of the new suite disagreed with the engine in the wrap
   cases, and both disagreements were mine: I sorted orders
   3,1,2,0 as if 2 preceded 1, and I forgot that a column-wrap
   container's lines stretch to its definite cross size
   (align-content's normal behaves as stretch for flex lines), so
   three 30px columns in 300px stand at x 0, 100, 200, not 0, 30,
   60. Reading §9.3's line collection and §9.4's align-content
   settled each against the engine. The suite comments now carry
   the derivations so the values are checkable without redoing
   them.
3. **Left open, deliberately, each under its own record:**
   hit-testing (`elementFromPoint` answers `null` engine-wide —
   a stub with its own row, noted in task 1696, so §5.4's
   hit-test order has nothing to be tested through yet);
   `order: calc(2 + 3)` (`flex_order` is parsed with `stoi`; the
   `<integer>` calc gap is task 1237's row); and flex baseline
   placement, excluded from task 1667 in so many words and still
   unimplemented — the same flag grid placement learned to read
   in Phase 1755, waiting for its flex paragraph.
