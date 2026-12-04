# Finding 758 — an explicit grid row that no item reached was not part of the grid

**Severity:** correctness, in a common pattern. A grid with a declared row that
its items do not fill (a header row, a reserved row, an empty track) was shorter
than Chromium's, and the gaps and the rows after it moved up. An empty grid with
declared rows was 0px tall.

**Found by:** the reference-engine diff of Phase 704, on a probe page written
for Phase 739. `grid-template-rows: 20px 20px` with one item gave a 20px grid
where Chromium gives 40px. It was the one box that Phase 739's span work did not
explain; the span code was not the cause.

## Where it came from

`LayoutBox::layout_grid`, from the first grid layout (commit `cb01285b`). The
row count was taken from the items: `(items + columns - 1) / columns`, and later
from the rows the items were placed in (Phase 14, `9b2e609f`). Either way the
explicit template did not count, and it was read only for the rows an item had
reached. An explicit row with no item in it had no size and no gap, and an empty
grid returned its own `height` (or 0) before the template was read at all. Phase
14 and Phase 723 changed the placement around the count and kept it, so the defect
is as old as the grid.

## Why it survived

- **The template was parsed and applied.** `grid-template-rows` was stored and
  every row it named that an item used got its length. The bug only showed in a
  row no item reached, and the tests put an item in every row they declared.
- **The usual page is right.** A grid whose items fill its template, which is what
  most pages do, is the same either way.
- **An empty grid looked right without a template.** A grid with no items and no
  declared rows is 0px in both engines. Only an empty grid with declared rows
  differed, and a page is seldom that.

## Lesson

A declared track is part of the grid whether or not an item is placed in it. A
count derived from the content of a container will drop what the author declared
and no content placed it; the check is a declared track that nothing reaches.
