# Phase 1710: a scroll container paints its contents at its offset

Roadmap Wave 3 row 19 (*Scrolling & positioning corners*), the painting half
that [Phase 1355](1355-a-scroll-offset-moves-what-the-box-holds.md) left open:
the offset was kept, clamped and answered by `getBoundingClientRect`, and the
display list drew the contents where the flow put them. Finding:
[1710](../findings/1710-a-scroll-offset-was-never-painted.md).

## What changed

Two places in `src/render/PaintCommand.cpp`.

1. **`paint_atom`.** A clipping box already pushed a clip around its contents
   after its own border and background (CSS 2.1 §11.1.1). Now it also pushes a
   translation by `(-scrollLeft, -scrollTop)` times the element's zoom,
   immediately after that clip and before the contents, and pops it before the
   clip. The clip is pushed in the box's own space, and the renderer maps clip
   rectangles through the transform at push time (`BitmapRenderer`, the
   `PushClipCommand` case), so the port stays where it is while the contents move
   under it. Everything that is painted within the box moves: in-flow blocks,
   floats, lines, and the out-of-flow children of the box's own stacking walk.

2. **`paint_stacking_contexts`.** The out-of-flow children of a scrolled box are
   painted in that walk. An absolutely positioned child is handed its offset
   back when the box is not positioned and has no transform: its containing block
   is an ancestor, and it does not scroll. A fixed child is handed its offset back
   when the box has no transform. Both are painted in a translation of the
   offset's opposite, so that the net is zero. This is the only place such a child
   is reached from a clipping box (`paint_phases` and this function are called
   from `paint_atom` only), so the two translations pair up.

A box that does not clip is not a scroll container whatever offset was written
to it (`scroll_translation` is the identity), so `overflow: visible` is
unchanged. The same holds for an element whose offset is zero, which is every
element that was never scrolled.

## Why the walk, and not a re-layout

The offset is a paint-time translation, as Phase 1355 says: the layout does not
move for it, the hit test and the `getBoundingClientRect` answer already apply
it, and a browser's scroll is the same. Nothing about layout, scrollable overflow
or the cascade changed.

## Measured

The findings table is the full comparison. In short: the Chromium 158 pixels for
a 40×40 port with a 2px border, four 40×20 blocks and `scrollTop = 20` are green
at the top of the port and blue at the bottom, with no red and no yellow; the
border is untouched; `overflow: visible` is not scrolled; and an absolutely
positioned child of an unpositioned box stays at its own top, while the same child
of a `position: relative` box scrolls with it.

The pre-change engine failed every scroll assertion and passed every control.
The post-change engine agrees with Chromium on each one. Both were read with
`Pillow` from a Chromium screenshot and from `build/litebird --render-png` at
800×600, the same top-left origin.

## Verification

- `tests/suites/1710-a-scroll-container-paints-at-its-offset.cpp`: one `TEST`,
  the same geometry as the Chromium measurement, asserted pixel by pixel through
  `DisplayList` and `BitmapRenderer`. Five cases: the scrolled `overflow: hidden`
  port, its border, `overflow: auto`, `overflow: visible`, and the two
  out-of-flow cases.
- The engine test suite (`./build/test_suite`).
- `make render-conformance` and `make reftests` (paint is the surface they grade).
  The results are in the pull request's comments.

## Still open

- **The document's own offset.** `DisplayList` does not translate the page by
  `window.scrollTo`. The windowed shell does (`BrowserShell`, `scroll_tf`), so the
  shell is right and `--render-png` is not. Finding 1710 has the measurement.
- **A sticky shift.** Phase 1367 holds the shift as a layout value and the display
  list does not apply it.
- **`filter` and `contain: paint` containing blocks** for absolute and fixed
  descendants, which the specifications make, and which this change does not.
- **Hit testing and selection** through a scroll translation other than the
  windowed shell's point-to-box code, which reads the offset already.
