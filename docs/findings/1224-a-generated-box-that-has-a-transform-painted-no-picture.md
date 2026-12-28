# Finding 1224 — a generated box that had a transform painted no picture

**Status: fixed** for a generated box of its own — a block, an atomic inline,
a flex or grid item, a float, an absolutely positioned box — and for an
inline generated box, which is not transformable and paints its picture
where the run stands. What is left is what the engine does for an element
too: `transform-origin` is not honoured, `transform: inherit` is not taken
from the host, and a `transform` that is no value is kept.

**Severity:** every `::before` and `::after` box with a `transform` other
than `none` was painted where it would stand without one, and since Phase
1106 it painted no `url()` picture at all. The row's cell — a 40×24 box 6px
in, `background: url(tile)`, `transform: translate(10px, 8px)` — is 960
pixels of 80×60 from Chromium 158.0.0 on `main` (`b04dd268`), which paints
nothing where the browser paints the picture from (16, 14) to (55, 37).

**Found by:** the landing session, on 13 December 2026, on the page `gen2`
of pull request 1106 (comment 7676098453): the first head of that pull
request painted the picture where the box would stand without the transform,
1,184 pixels from the browser where `main` was 960 away with no picture. It
filed the row whose file is
`docs/tasks/1106-a-generated-box-that-has-a-transform-paints-no-picture.md`.
This is that pull request.

**What changed:** `cascade_pseudo_element` in `src/css/StyleResolver.cpp`
parses the declared `transform` into `transform_matrix` where the cascade
ends, as `resolve_style` does for an element. In `src/render/PaintCommand.cpp`
`box_background_images` answers a generated box from its style whatever
transform it has; `paint_role` makes a transformed box a stacking context and
`paint_atom` pushes its matrix; and an inline generated box, which is a run
of text in its host's line and not transformable (CSS Transforms 1 §3),
stays in the line's inline content and has its picture painted where the run
stands, as a real inline element's is. The phase is
[`docs/phases/1224-a-generated-box-that-has-a-transform-is-painted-where-the-transform-puts-it.md`](../phases/1224-a-generated-box-that-has-a-transform-is-painted-where-the-transform-puts-it.md).

**Measured:** against Chromium 158.0.0 on 19 December 2026, beside `main`'s
binary of `b04dd268`, on the landing session's pages of generated boxes. The
row's cell goes from 960 pixels to none. `gen3` (50 cells): 6 mended, 1
nearer, 19 as far, 1 farther, none lost; `gen2` (40 cells): 1 mended, none
lost; `gen` (100 cells) and the control `gen3e` (50 cells, a real element):
the same picture as `main` in every cell. On a control of 69 `transform`
values the generated box is pixel for pixel the real element in all 69 and
differs from the browser by as many pixels as a real element on `main` does;
beside `main`'s generated box 22 are mended, 1 nearer, 32 as far and 14
farther, each of the 14 a fault `main` shows for an element. `make -j2 test`
is 1093 suites with the cross-origin suite's 114 checks.
