# A generated box that has a transform paints no picture

**Still open:** `<div class="h"></div>` with
`.h { margin: 6px; width: 62px; height: 44px }` and
`.h::before { content: ""; display: block; width: 40px; height: 24px;
background: url(tile); transform: translate(10px, 8px) }`. Chromium 158.0.0
paints the picture from (16, 14) to (55, 37), where the transform puts the
box. The engine paints no picture, and the box's colour and border where the
box would stand without the transform, from (6, 6) to (45, 29). Measured on 13
December 2026 by the landing session, alone on `main` `84b312a` and on this
pull request's head `c898ef3`: 960 pixels of the cell differ from the browser
on `main` and 1,184 with that head, which painted the picture where `main`
paints the rest of the box (comment 7676098453 on pull request 1106; the cell
is row 1, column 9 of the page `gen2` there).

Phase 1106 paints the picture of a generated box
([phase](../phases/1106-a-generated-box-paints-its-background-picture.md)),
and does not for one that declares a transform of its own, as `main` does
not: the picture would stand where the box does not. `transform: none` and
the CSS-wide keywords are no transform, and a host's transform is not the
box's own — the box is painted inside it.

## Files

`src/css/StyleResolver.cpp` (`cascade_pseudo_element`, which stores the
declared `transform` and does not parse it into `transform_matrix` as
`resolve_style` does for an element), `src/render/PaintCommand.cpp`
(`box_has_transform`, `paint_atom`, `generated_box_declares_transform`,
`box_background_images`), `src/layout/LayoutTree.cpp` (`generated_box`),
`tests/suites/`

## Described in

CSS Transforms 1 §3 (a transform other than `none` paints the box
transformed, about its `transform-origin`); CSS Pseudo-Elements 4 §2;
`docs/phases/1106-a-generated-box-paints-its-background-picture.md`

## Note

`cascade_pseudo_element` ends with the declarations applied and returns the
style; the two lines that turn `transform_str` into `transform_matrix` are in
`resolve_style`, after the percentage border radius. Parsing it for a
pseudo-element would move a block-level generated box's picture, colour,
border and text by its transform. An inline generated box is a run of text
in its host's line, which the painter does not transform, and the engine
takes no notice of `transform-origin`.
