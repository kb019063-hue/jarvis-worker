# A generated box with no text that is absolutely positioned or floated has no box unless it is `display: block`

A host at (6, 6) that is `position: relative`, with `.h::before { content: "";
position: absolute; left: 6px; top: 6px; width: 40px; height: 24px;
background: rgb(255, 0, 0) }`, and the same with `float: left` in place of the
position, painted no box in the engine: `--dump-layout` showed the host and
no box inside it. Chromium 158.0.0 paints a 40×24 red box for each. With
`display: block` beside the position or the float the box was there on both,
40×24. Measured on 14 December 2026 on Phase 1106's head, whose layout tree
is `main`'s there (`c898ef39`); the browser's boxes are the landing session's
cells of 13 December, alone on `main` `84b312a` (rows 3 and 6 of the page
`gen`, comment 7676098453 on pull request 1106), where 28 cells of that page
were as far from the browser on the head as on `main`.

**Done in Phase 1129** ([phase](../phases/1129-a-generated-box-with-no-text-that-is-floated-or-positioned-has-a-box.md),
[finding](../findings/1129-a-generated-box-with-no-text-that-is-floated-or-positioned-had-no-box.md)):
`resolve_pseudo_element` blockifies an out-of-flow or floated box whose
`display` is `inline` or `inline-block` once the pseudo-element's cascade is
over, as `resolve_style` does for an element, so `generated_box` takes its
block branch and generates the box with no text in it. The two boxes above
are 40×24 at (12, 12) and (6, 6), as the browser paints them, and 19 cells of
rows 3 and 6 are mended or nearer the browser, with none farther. What is
left is `main`'s own, in two rows that stand: an out-of-flow box with no
offsets inside a line is at its containing block's origin
([task 873](873-an-absolutely-positioned-box-among-text.md)), and a float
inside an inline box is not laid out
([task 990](990-a-float-inside-an-inline-box-is-not-laid-out.md)).

## Files

`src/css/StyleResolver.cpp` (`resolve_pseudo_element`: the blockification of
an out-of-flow or floated inline box is in `resolve_style`, after the
cascade), `src/layout/LayoutTree.cpp` (`generated_box`: an inline box with no
text in it is not generated outside a flex or grid container),
`tests/suites/1129-a-generated-box-with-no-text-that-is-floated-or-positioned-has-a-box.cpp`

## Described in

CSS Display 3 §2.7 (an out-of-flow or floated box is blockified); CSS
Pseudo-Elements 4 §2;
[Phase 1129](../phases/1129-a-generated-box-with-no-text-that-is-floated-or-positioned-has-a-box.md),
[finding 1129](../findings/1129-a-generated-box-with-no-text-that-is-floated-or-positioned-had-no-box.md),
`docs/phases/1106-a-generated-box-paints-its-background-picture.md`

## Note

`resolve_style` turns the `display` of an out-of-flow or floated box that is
`inline` or `inline-block` into `block` once the cascade is over;
`cascade_pseudo_element` returns the style as the declarations left it, so
the generated box's `display` stayed `inline`, `generated_box` took the
inline branch, and a box with no text in it was not generated. Phase 1129
blockifies in `resolve_pseudo_element`, after the cascade, which
`resolve_backdrop` does not share. A `display: table` one with no text is a
table box 40px wide and 0px high: a table box's height is not laid out
(docs/tasks/990-a-table-box-takes-no-height.md).
