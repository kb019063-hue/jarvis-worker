# A real inline element's `url()` background picture is not painted

**Still open:** `<span style="background: url(…) repeat">ab cd ef gh</span>`
in a 60px host in `font: 16px/20px monospace` paints no picture in the
engine. Chromium 158.0.0 paints the 8×8 tile over the content area of both
of the span's fragments — rows 325 to 343 and rows 345 to 363 of an 800×600
picture, columns 5 to 52, the second line's tile carried on by the width of
the first — where the engine shows the host's cell colour. Measured on 13
December 2026 on this pull request's head and on `main` (`57654dcc`), on the
page `inline-wrap.html`: 1,236 pixels that are a flat tile or cell colour in
both pictures differ, all of them in those two lines.

Phase 1106 paints a generated box's picture
([phase](../phases/1106-a-generated-box-paints-its-background-picture.md),
[finding](../findings/1106-a-generated-box-painted-no-background-picture.md)):
a `::before` or `::after` whose style names a `url()` layer carries its
decoded images in its style, and the line painter paints them over the
content area of its fragments. A real inline element's images are in the
element, read through the box's node as a block's are, and the line-fragment
painter has no path from a fragment's node to its element's images.

## Files

`src/render/PaintCommand.cpp` (the line-fragment painter, where
`paint_generated_pictures` is), `src/layout/LayoutTree.cpp`
(`load_background_image_for_element`), `tests/suites/`

## Described in

CSS Backgrounds and Borders 3 §2.11.2 and CSS 2.1 §10.6.1 (an inline box's
background is painted over its content area, and positioned in the whole of
its fragments);
`docs/phases/1106-a-generated-box-paints-its-background-picture.md`, §4

## Note

Found on the page `inline-wrap.html` of 13 December 2026, whose last host is
a real `<span>` beside five hosts with a generated box. The geometry is the
generated box's, measured on that page: the font's ascent and descent in
whole pixels (19px at 16px), half the leading above and below, the picture
of a line that wraps carried on by the widths of the lines before it.
