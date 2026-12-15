# An inline box's background colour is painted over its line box, and a gradient on it is not painted

**Still open:** an inline box — a real `<span>` and an inline `::before` or
`::after` alike — has its background colour painted over the whole of its
line box, where Chromium 158.0.0 paints the font's content area. In
`font: 16px monospace` with `background: rgb(0,128,0)`, the rows the colour
covers, counted from the top of the line box:

| line-height | Chromium | here |
| :--- | :--- | :--- |
| 16px | −2 to +16 (19 rows) | 0 to +15 (16 rows) |
| 20px | 0 to +18 (19 rows) | 0 to +19 (20 rows) |
| 30px | +5 to +23 (19 rows) | 0 to +29 (30 rows) |
| 40px | +10 to +28 (19 rows) | 0 to +39 (40 rows) |

A gradient on such a box is not painted at all: with
`background: linear-gradient(to right, rgb(255,0,0) 50%, rgb(0,0,255) 50%)`,
or a repeating one, Chromium paints 19 rows over the content area and the
engine paints none, on the span and on the generated box. Measured on 13
December 2026 on this pull request's head and on `main` (`57654dcc`), on the
pages `colour.html` and `grad.html`.

Phase 1106 paints a generated box's `url()` picture over that content area
([phase](../phases/1106-a-generated-box-paints-its-background-picture.md)):
`inline_content_area` in `src/render/PaintCommand.cpp` takes the font's
ascent and descent in whole pixels and stands them half the leading below
the line box's top, which is the table's Chromium column. The colour is
painted from `frag.rect`, the fragment's line-height box, and a gradient
layer is not reached.

## Files

`src/render/PaintCommand.cpp` (the line-fragment painter: the fragment's
`DrawRectCommand`, `inline_content_area`, `paint_generated_pictures`),
`tests/suites/`

## Described in

CSS 2.1 §10.6.1 (the content area of an inline box is the font's ascent and
descent) and §14.2.1 (its background is painted over the content area);
CSS Backgrounds and Borders 3 §2.11.2;
`docs/phases/1106-a-generated-box-paints-its-background-picture.md`, §4

## Note

Found while measuring where the browser paints a generated inline box's
picture: the colour under it was a line box tall in every line-height, and
the gradient of the first host of `inline-extra.html` was not painted. A
gradient layer in `paint_generated_pictures` was tried and taken out again,
because it changed what `main` painted outside the gap; the branch paints
what `main` paints for a gradient, pixel for pixel, on nine hosts.
