# A flex container paints its items in document order: `order` moves their place, not their paint

Phase 1667 made a flex container place its items in `order`-modified order, so their
boxes are where the browser has them. The items are still painted in document order: a
flex item's `order` does not change which of two overlapping items is painted on top.
CSS Flexbox 1 §5.4 says the `order`-modified list is also the paint order (the same
list the items are laid out in), and a browser paints it so.

Measured on 3 December 2026 in Chromium 158.0.8127.0 and in the engine on `main` at
`74a938c`. A 300px row `display:flex`, each item 50px wide with `margin-right:-50px`,
so two items share x = 0..50:

| the items, in document order | Chromium 158 on top at (10, 10) | the engine's paint order |
| :--- | :--- | :--- |
| `a1` red, `order:1`; then `b1` blue, `order:0` | `a1` (red) | red, then blue, so blue on top |
| `c2` red, no `order`; then `d2` blue, `order:-1` | `c2` (red) | red, then blue, so blue on top |

The engine's `--dump-paint` lists the four `DrawRect`s in document order in both rows,
so the blue box is on top in both where the browser has red. A hit-test is not a
measure here: `document.elementFromPoint` is a stub in this engine that answers `null`.

## What is open

- The paint order of the items of a flex container that are overlapping (the same list
  as the placement, since Phase 1667).
- Not part of this task: the paint and hit-test order of a grid container's items, and
  `elementFromPoint` itself (a stub that answers `null`, a different row of its own).

## Files

`src/layout/LayoutBox.cpp` (the paint walk, and the child list the flex container paints
from), `tests/suites/`

## Described in

CSS Flexbox 1 §5.4 (`order`), and Appendix E (painting) for the order of the items of a
flex container; `docs/phases/1667-a-flex-container-places-its-items-in-document-order.md`,
which placed them and left their paint open.

## Note

The fix is likely the child list the paint walk reads, not the sort Phase 1667 made in
`layout_flex` (which orders the in-flow vector only). Verify the paint with `--dump-paint`,
not with a computed style.
