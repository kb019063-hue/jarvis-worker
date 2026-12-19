# A generated box that has a transform paints no picture

**Done in Phase 1224**
([phase](../phases/1224-a-generated-box-that-has-a-transform-is-painted-where-the-transform-puts-it.md),
[finding](../findings/1224-a-generated-box-that-has-a-transform-painted-no-picture.md)):
`cascade_pseudo_element` parses the declared `transform` into
`transform_matrix` where the cascade ends, as `resolve_style` does for an
element, so a block, an atomic inline, a flex or grid item, a float and an
absolutely positioned generated box are painted where the transform puts
them: picture, colour, border and text. The row's cell, a 40×24 box 6px in
with `background: url(tile)` and `transform: translate(10px, 8px)`, is 960
pixels of its 80×60 cell from Chromium 158.0.0 on `main` and none on the
head. An inline generated box is a run of text in its host's line, and a box
that is not atomic inline-level is not transformable (CSS Transforms 1 §3):
a transform on it moves nothing, and its picture is painted over the run's
content area where the run stands, as a real inline element's is.

**Still open:** nothing of this row. What the phase found and did not do is
what the engine does for an element as for a generated box:
`transform-origin` is not honoured, so a `scale`, `rotate` or `skew` is
applied about the page's top-left corner; `transform: inherit` is not taken
from the host; and a `transform` that is no value is kept and takes the
place of the declaration before it. The phase write-up has the counts, and a
control that shows each on `main`.

## Files

`src/css/StyleResolver.cpp` (`cascade_pseudo_element`),
`src/render/PaintCommand.cpp` (`box_has_transform`, `paint_role`,
`paint_atom`, `box_background_images`, `paint_inline_contents`),
`src/layout/LayoutTree.cpp` (`generated_box`), `tests/suites/`

## Described in

CSS Transforms 1 §3 (a transform other than `none` paints the box
transformed, about its `transform-origin`; a box that is not atomic
inline-level is not transformable), CSS Pseudo-Elements 4 §2;
`docs/phases/1106-a-generated-box-paints-its-background-picture.md`,
`docs/phases/1224-a-generated-box-that-has-a-transform-is-painted-where-the-transform-puts-it.md`

## Note

How it was: `cascade_pseudo_element` ended with the declarations applied and
returned the style; the two lines that turn `transform_str` into
`transform_matrix` are in `resolve_style`, after the percentage border
radius. Phase 1106 read the declared value in the painter
(`generated_box_declares_transform`) and left the picture out of a box that
declared a transform, because the box was not moved by it. Phase 1224 parses
it for a pseudo-element, and the painter paints every transformable
generated box inside its transform.
