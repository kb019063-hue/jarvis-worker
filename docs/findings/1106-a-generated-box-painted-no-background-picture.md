# Finding 1106 — a generated box painted no background picture

**Status: fixed** for the `url()` layers of a generated box, its own or
inherited, on a box of its own and on an inline box. What is left of an
inline box's background is in three rows of `AGENTS.md`, each with a file
`docs/tasks/1106-….md`.

**Severity:** every `::before` and `::after` box with a `url()` background
image painted no picture, on `main` (`57654dcc`) as with Phase 990, which
gave the box its background colour and its gradient: the element's own
picture showed through the box. On the landing session's `single.html` 270
pixels of 800×600 differed from Chromium 158.0.0, every one of them a tile
pixel where the browser has the host's cell colour.

**Found by:** the landing session, on 13 December 2026, on Phase 990's
page of generated boxes (#990, comment 7665098221), which landed at 03:46
UTC; it ruled that the unpainted picture was `main`'s fault and
was to be mended in a pull request of its own. This is that pull request.

**What changed:** a generated box whose style names a `url()` layer carries
its decoded images in its style — `ComputedStylePool::intern_generated` in
`include/litebird/css/StyleResolver.hpp` and `src/css/StyleResolver.cpp`, a
style of its own for the pool's lifetime — and `generated_box` in
`src/layout/LayoutTree.cpp` gives it one. The painter reads them from the
style when the box has no node (`box_background_images` in
`src/render/PaintCommand.cpp`), so a block, an atomic inline, a flex or grid
item and an absolutely positioned generated box paint their layers as any
box does; in a line, `paint_generated_pictures` paints them over the font's
content area, in the whole of the box's fragments on the line, each fragment
clipping the picture, a box that wraps carrying its picture on from one line
to the next. `LayoutBox` and `Element` are untouched. The phase is
[`docs/phases/1106-a-generated-box-paints-its-background-picture.md`](../phases/1106-a-generated-box-paints-its-background-picture.md).

**Measured:** on twelve pages at 800×600 against Chromium 158.0.0, the
pixels that are a flat tile or cell colour in both pictures and differ fall
from 51,456 on `main` to 3,064 on this branch, and those 3,064 are four gaps
that are not the picture of a generated box: a real `<span>`'s picture, a
gradient on an inline box, the line breaking after a generated box's text,
and a line box 1.078px too tall. `make -j2 test` is 1001 suites with the
cross-origin suite's 114 checks, and the fifteen gates are where §3 of the
phase says.
