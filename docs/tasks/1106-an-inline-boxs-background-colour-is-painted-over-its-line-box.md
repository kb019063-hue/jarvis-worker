# An inline box's background colour is painted over its line box, and a gradient on it is not painted — **done in Phase 1153**

**Measured again on 27 December 2026, and no longer open.** The defect this
row was opened for — an inline box's background colour painted over its whole
line box instead of the font's content area — is gone: four hosts of `a span's`
`background: rgb(0,128,0)` in `font: 16px monospace`, one line-height each,
read off the rendered PNG at x5, put the colour on **19 rows in every cell, at
the offsets Chromium's column below names** (the line box's top is the div's
content top, the divs 40px apart):

| line-height | Chromium 158 | this engine, 27 December 2026 |
| :--- | :--- | :--- |
| 16px | −2 to +17 (19 rows) | rows 38 to 56, the content top at 40 |
| 20px | 0 to +18 (19 rows) | rows 96 to 114, the content top at 96 |
| 30px | +5 to +23 (19 rows) | rows 161 to 179, the content top at 156 |
| 40px | +10 to +28 (19 rows) | rows 236 to 254, the content top at 226 |

The table that stood here until then — `0 to +15 (16 rows)`, `0 to +19 (20)`,
`0 to +29 (30)`, `0 to +39 (40)` — was the measurement of 13 December 2026 on
`57654dcc`, before Phase 1153, and it outlived the fix by two weeks. A
gradient on such a box paints too: `linear-gradient(to right, rgb(255,0,0) 50%,
rgb(0,0,255) 50%)` and `repeating-linear-gradient(to right, rgb(255,0,0) 0%,
rgb(0,0,255) 25%)` both paint their bands across the content area, on a span
and on a generated box alike.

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
([task 1106](1106-a-real-inline-elements-url-picture-is-not-painted.md)); and,
of gradients, only their length form — a stop whose position is not a
percentage drops the whole layer, repeating or not, on a plain block as much as
on an inline box ([task 1753](1753-a-gradient-stop-in-lengths-paints-nothing.md)).
The sentence that stood here, "`repeating-linear-gradient` rasterizes no
gradient pixels anywhere, on plain blocks too", was wrong: a repeating gradient
of percentage stops paints its stripes on `main` on 27 December 2026, measured
on the four stripe hosts of that task. [Phase 1497](../phases/1497-wrapped-inline-gradient-strip-height.md)
measured the remaining wrapped-strip height: vertical and angled ramps use
the current line band's height and vertical origin, while the stacked width
and horizontal carry continue across lines.
