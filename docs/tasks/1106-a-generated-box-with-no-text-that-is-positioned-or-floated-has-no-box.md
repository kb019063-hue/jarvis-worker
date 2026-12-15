# A generated box with no text that is absolutely positioned or floated has no box unless it is `display: block`

**Still open:** a host at (6, 6) that is `position: relative`, with
`.h::before { content: ""; position: absolute; left: 6px; top: 6px; width:
40px; height: 24px; background: rgb(255, 0, 0) }`, and the same with `float:
left` in place of the position. Chromium 158.0.0 paints a 40×24 red box for
each. The engine paints none: `--dump-layout` shows the host and no box
inside it. With `display: block` beside the position or the float the box is
there on both, 40×24. Measured on 14 December 2026 on this pull request's
head, whose layout tree is `main`'s there (`c898ef39`); the browser's boxes
are the landing session's cells of 13 December, alone on `main` `84b312a`
(rows 3 and 6 of the page `gen`, comment 7676098453 on pull request 1106),
where 28 cells of that page are as far from the browser on the head as on
`main`.

## Files

`src/css/StyleResolver.cpp` (`cascade_pseudo_element`: the blockification of
an out-of-flow or floated inline box is in `resolve_style`, after the
cascade), `src/layout/LayoutTree.cpp` (`generated_box`: an inline box with no
text in it is not generated outside a flex or grid container),
`tests/suites/`

## Described in

CSS Display 3 §2.7 (an out-of-flow or floated box is blockified); CSS
Pseudo-Elements 4 §2;
`docs/phases/1106-a-generated-box-paints-its-background-picture.md`

## Note

`resolve_style` turns the `display` of an out-of-flow or floated box that is
`inline` or `inline-block` into `block` once the cascade is over;
`cascade_pseudo_element` returns the style as the declarations left it, so
the generated box's `display` stays `inline`, `generated_box` takes the
inline branch, and a box with no text in it is not generated. A
`display: table` one with no text is a table box 40px wide and 0px high: a
table box's height is not laid out
(docs/tasks/990-a-table-box-takes-no-height.md).
