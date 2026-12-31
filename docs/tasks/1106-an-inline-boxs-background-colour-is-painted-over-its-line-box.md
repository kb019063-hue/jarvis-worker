# An inline box's background colour is painted over its line box, and a gradient on it is not painted — **done in Phase 1153**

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

**Done in Phase 1153**
([phase](../phases/1153-an-inline-boxs-background-is-its-content-area-and-its-gradient-paints.md),
[finding](../findings/1153-the-ramp-is-measured-not-derived.md)): the painter
paints the own colour over `inline_content_area` — the table's Chromium
column, which the function already computed — at the space path and the word
path, and the gradient layers, which layout never folded into a descendant
fragment's style at all (`collect_items` merged only the colour, the radius,
the decoration and the border), now travel and paint once per line over the
box's band, merged out of its fragments' content areas. A box that wraps is
one strip: each line samples the ramp of the whole stacked strip — the
lines' widths as the browser snaps them, whole pixels — clipped to its band,
and a sample that lands exactly on a stop takes the later stop's colour, as
the hard edge belongs to the later stop. Chromium 158 puts the red|blue edge
of a 50% hard stop on `ab cd ef / gh ij` at x62.5 of 77+48, six pixels
before the first line ends, paints the boundary pixel blue, and paints the
second line blue from edge to edge. A generated inline box's
gradient paints the same way, carried across its lines like its pictures.
The suite is
`tests/suites/1153-an-inline-boxs-background-colour-is-its-content-area-and-its-gradient-paints.cpp`;
the trial's four colour cells, a span's gradient, a `::before`'s gradient, a
wrapped span and a multi-word span all match Chromium's flat pixels exactly,
and the 78-page render diff loses none. Still open in this family: a real
inline element's `url()` picture
([task 1106](1106-a-real-inline-elements-url-picture-is-not-painted.md));
`repeating-linear-gradient` rasterizes no gradient pixels anywhere, on plain
blocks too. [Phase 1497](../phases/1497-wrapped-inline-gradient-strip-height.md)
measured the remaining wrapped-strip height: vertical and angled ramps use
the current line band's height and vertical origin, while the stacked width
and horizontal carry continue across lines.
