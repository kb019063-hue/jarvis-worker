# Finding 1755: `align-self: baseline` was stretched to the row

- **Phase:** [1755](../phases/1755-a-grid-item-under-a-non-stretch-alignment-is-as-tall-as-its-content.md)
- **Suite:** `tests/suites/1755-a-grid-item-under-a-non-stretch-alignment-is-as-tall-as-its-content.cpp`
- **Date:** 2026-12-31

## What a page saw

```css
.g { display: grid; grid-template-columns: 100px 100px;
     grid-template-rows: 50px; }
.item { align-self: baseline; }
```
```js
item.getBoundingClientRect();
// Chromium 158: height 0 (empty item), its bottom edge on the row's
// shared baseline -- next to a text item, 15px below the row top
// for a 16px/20px line.
// this engine:  y = row top, height 50 -- stretched like `stretch`.
```

Phase 1713, which fixed the inline axis, left the block axis open
believing `align-items: center` stretched items to their row "for
the same reason". Transposing its table measured otherwise: the
reason does not transpose. An auto-width item is *given* its track's
width by the grid pass and fills it; an auto-height item is given no
height at all and takes its content's, in its own layout. Centre,
start, end and `align-self` on the block axis were already right --
the new suite's first fourteen rows pass on the tree as found, and
exist now to keep them there.

What did stretch was `baseline`. The parser keeps `align-self:
baseline` as a flag (`align_self_baseline`, Phase 1546, where it
feeds an inline-flex container's own baseline in a line), but grid
placement never read it: `resolve_item_align` saw `Auto`, fell back
to the container's `align-items`, and a default container said
`stretch` -- so the item was resized to the row and placed at its
top, baseline or not.

## What was found on the way

1. **The symmetry was the bug in the reasoning, not the engine.**
   Width and height look alike in the placement loop, but only
   width is handed to the item (`layout(item_w, ...)` with the
   area's width); height `-1` means "your own". Phase 1713's
   "not settled here" was written from the placement loop's shape,
   and nobody had measured the transposed table until this phase.
   The other half of the lesson: a task's "still open" text is a
   hypothesis with a date on it.
2. **Baseline has three pieces, and only the middle was missing.**
   The flag existed (1546), the offset computation existed (inside
   the inline formatting context, for an inline-block's own
   baseline), and the placement switch existed. What grid needed
   was the row-level piece: a shared baseline per row, the row
   growing to fit the largest below-baseline extent, and placement
   by `row baseline - item offset`. The offset walk had to be
   lifted out of the line layout into a small static helper
   (`grid_first_line_in_flow`), since `layout_grid` runs where no
   line layout is active.
3. **Left open, deliberately:** `align-items: baseline` on the
   container (no enum value carries it; `align-self` is the only
   door today), baseline items spanning several rows (they fall
   back to the start edge), `last baseline`, and flex items'
   baseline alignment, which ignores the same flag the same way.
   Each is its own piece of work; none is the stretch this task
   named.
