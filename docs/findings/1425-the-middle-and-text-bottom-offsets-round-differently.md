# The middle and text-bottom offsets round differently

**Finding 1425.** Two things made a picture on `middle` or `text-bottom` a pixel off Chromium 158,
and the text baseline a pixel off at three sizes.

First, the engine did not give these pictures a place of their own. A picture on the baseline
(Phase 1386) is a box of the line with its extent above the baseline. A `middle` or `text-bottom`
picture was only centred in the line or put on its bottom, so it never lifted the line's
descent, and its position ignored the baseline. Chromium places `middle` so that the midpoint is
half an x-height above the baseline, and `text-bottom` so that the bottom is the font's descent
below it. The x-height at 16px is 9 and at 10px 6; the descent is 4 and 2. The engine already had
both: `FontRenderer::decoration_lines` measures the x-height from the raster the glyphs are drawn
from and gives exactly Chromium's values at every size tried (5, 5, 6, 6, 7, 7, 8, 9, 9, 10, 11,
14, 18, 22). The `middle` offset is then `h/2 + x/2` above the baseline, the `text-bottom` offset
`h - round(descent)`.

Second, the text baseline of a line was taken from the raw ascent and descent, and Chromium rounds
each to a whole pixel first, then takes the half-leading. The two agree at most sizes, because the
raw values round to the same pixels, but not all: DejaVu Sans Mono at 14px/20px has an ascent of
13.00 and a descent of 3.30, which give 14 where Chromium's 13 and 3 give 15. The same was true at
20px/24px (18 against 19) and 40px/52px (39 against 40). The baseline sits under every line of
text, so this was not a picture problem alone; the picture only showed it at these sizes. The fix
is in `css_baseline_offset`, the function layout and the painter both read.

Neither cause was visible in the existing suites, which have no picture on `middle` or
`text-bottom` at those sizes. The suite (`tests/suites/1425-…cpp`) is the check: all 256 lines agree
with Chromium 158, and the reftests, the reference diff and the unit suites show no change beyond
the new suite.

What is not known: whether Chromium's x-height in another font is the glyph's raster top. This
engine's x-height is the raster's, and it matched at every size listed for DejaVu Sans Mono (the
only monospace face in this sandbox). Another face would need its own check.

A later check, against the landing session's trial, found that the font for the x-height and the
descent is the parent box's, not the picture's (CSS 2.1 §10.8.1). A picture with its own
`font-size` in a 16px line is placed by the 16px font. `replaced_image_ascent` now reads the
parent's style and keeps the picture's `vertical-align`. The trial's three cases then give 21 / 0
(`text-bottom`), 20.5 / 0.5 and 40 / 12 (`middle`), which is the landing browser's reading. The
reference Chromium in this sandbox reads 20.625 / 0.625 and 12.25 on those pages, but only where the
default font family is used; with `monospace` the two agree exactly. The default face is not the
probe's face, so that gap is a font difference and is not modelled.
