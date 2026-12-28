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

## Done in Phase 1180

Fixed in [#1180](https://github.com/kb019063-hue/jarvis-worker/pull/1180)
([phase](../phases/1180-a-real-inline-elements-url-picture-paints-its-band.md),
[finding](../findings/1180-the-pictures-identity-travels-with-the-style.md)).

The layers were already travelling (Phase 1153) but the line painter could not
name the element whose decoded images to paint: a real inline fragment's merged
style is the *enclosing* box's, not its own. `InlineFragment::background_box`
now names that box (`collect_items` sets it where it applies the box's
background), and the painter paints the box's images over the fragments' merged
band, carried across the lines the box wraps into, widened by the padding — the
vertical pads on every line, the start and end pads sliced to the box's first
and last fragments.

Held against Chromium 158.0.0 on 17 December 2026 at 800x600: the single span,
the wrapped span, the positioned layer, the `no-repeat` layer and the padded
span match to the flat tile pixel on the trial pages (`pic.html`, `pic2.html`,
`blocks.html`), and `tools/conformance/diff_render.py` over the 78-page suite is
**78 pages, 0 differ, 0 errors, tolerance 0**. The shared tiler also gained the
positioned-`repeat` phase wrap it was missing, on blocks as well as inlines.

Still open, recorded as findings: a real inline's `background-clip: text`
paints the bare band where Chromium paints the picture through the glyphs; and
`background-position: 25% 75%` on a band whose width lands on a fraction of a
pixel antialiases in Chromium and snaps here — the same rasterizer property
shows on a plain block, so it is not an engine bug.
