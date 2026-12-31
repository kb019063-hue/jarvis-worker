# Finding 1710 — a scroll offset was never painted

- **Phase:** [1710 — a scroll container paints its contents at its offset](../phases/1710-a-scroll-container-paints-at-its-offset.md)
- **Suite:** `tests/suites/1710-a-scroll-container-paints-at-its-offset.cpp`
- **Roadmap:** Wave 3 row 19, *Scrolling & positioning corners*
- **Date:** 2026-12-31

## What a page saw

```html
<div id=s style="margin:10px;width:40px;height:40px;border:2px solid #090909;overflow:hidden">
  <div style="height:20px;background:red"></div>
  <div style="height:20px;background:green"></div>
  <div style="height:20px;background:blue"></div>
  <div style="height:20px;background:yellow"></div>
</div>
<script>
  s.scrollTop = 20;   // Chromium 158: the port shows green, then blue. The engine: red, then green.
</script>
```

Since Phase 1355 the box keeps the offset, clamps it, and answers
`getBoundingClientRect` shifted by it. The display list did not read it. A
scroller whose offset was 20 painted its first screenful, so a page that
scrolled a panel, a code block or a list by script showed the top of it again,
while every number the page could read said it had moved.

## Why it survived

Phase 1355 said so in its own header: "the layout does not move; the offset is
*applied* where the box's descendants are measured and painted". Measurement
was done; paint was the half it did not reach, and no check looked at pixels
for a scrolled box. The phase's suite asserted rectangles through JavaScript,
which the shifted `getBoundingClientRect` already satisfied.

## What the browser does

CSSOM View §7 moves what the box holds and not the box. The border and the
background stay on the port (CSS 2.1 §11.1.1 clips the contents, not the
chrome), and the clip stays on the port while the contents move under it.

An out-of-flow descendant is not part of that movement unless its containing
block is inside the box. CSS 2.1 §10.1: an absolutely positioned box is placed
against its nearest positioned ancestor, so one whose ancestors are static is
placed against the page, and the offset does not touch it. A fixed box is
placed against the viewport, so the offset does not touch it either, unless a
transform intervenes. A positioned box is the containing block of its own
absolute descendants, which do move with it.

## Measured

Chromium `HeadlessChrome/158.0.8127.0`, a page of four 40×20 blocks in a 40×40
port with a 2px border and `scrollTop = 20` set by script, read back with
`Pillow` from a screenshot. The engine's numbers are the same page through
`--render-png` at 800×600, before and after this change:

| page | Chromium 158 | the engine before | the engine now |
| :--- | :--- | :--- | :--- |
| `overflow:hidden`, the port's top (14,12) | green | red | **green** |
| `overflow:hidden`, the port's bottom (14,51) | blue | green | **blue** |
| `overflow:hidden`, no red anywhere in the port | yes | no | **yes** |
| `overflow:hidden`, the border at (20,11) and (20,52) | ink | ink | **ink** |
| `overflow:auto`, the port's top (14,12) | green | red | **green** |
| `overflow:visible`, not a scroll container: (14,12) and (14,75) | red, yellow | red, yellow | **red, yellow** |
| abs child, box not positioned, top 40: (14,40) | magenta | magenta | **magenta** |
| abs child, box not positioned: (14,20) is not magenta | yes | yes | **yes** |
| abs child, box `position:relative`, left 14 top 40: (28,32) | magenta | none | **magenta** |
| the same, (28,40) is not magenta | yes | yes | **yes** |

Two things in this table were not what they first looked like. The positioned
case paints at x = 26 and not 14, because `left: 14px` is measured from the
box's padding edge (12): Chromium's `getBoundingClientRect` for the child reads
`x: 26, y: 32`. The suite asserts x = 28, which is inside the 5px square.

## The rule the change makes

Both halves of the offset are needed, and they are not symmetric. The contents
of a clipping box are painted inside a translation by `(-scrollLeft, -scrollTop)`
times the element's zoom. An absolutely positioned or fixed descendant that is
reached in that box's stacking walk and whose containing block lies outside it
is painted inside a compensating translation, so that it is where it would be
without the offset. The compensation is applied where the escape is decided,
in `paint_stacking_contexts`, the one place an out-of-flow child of a clipping
box is reached.

## Still open

- **The document's own offset.** `window.scrollTo` is applied by the windowed
  shell, which translates its own display list (`BrowserShell`, `scroll_tf`),
  and not by `DisplayList`. `--render-png` on a page that calls
  `window.scrollTo(0, 50)` paints the first screenful, as it did before this
  change. Chromium's paint of the same page shows the scrolled one.
- **An escaped box is still clipped by the box it escapes.** An absolutely
  positioned or fixed descendant whose containing block is outside a clipping box
  is placed correctly, but painted inside that box's clip, which CSS does not apply
  to it. Already so before this change; not altered here.
- **A sticky shift is not painted.** A `position: sticky` box holds its shift
  as a layout value (Phase 1367) and the display list does not apply it.
- **`filter` and `contain: paint` as containing blocks.** The rule above takes
  only a transform and a positioned box as the containing block of an absolute
  or fixed descendant. The specifications also make a `filter` or a
  `contain: paint` ancestor one (CSS Filter Effects, CSS Containment); that is
  not measured here and not implemented.
- **Hit testing and selection.** The windowed shell's point-to-box code reads
  the offset (`adjusted_y`); no other hit test was checked.
