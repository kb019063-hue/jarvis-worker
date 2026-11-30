# Phase 612 — the terminal's dotted pattern is fixed to the box

**Finding:** [`docs/findings/612-the-terminal-dotted-was-screen-relative.md`](../findings/612-the-terminal-dotted-was-screen-relative.md)

Row 48 of "Open tasks" has said since Phase 512 that the terminal backend
approximates the compound styles in glyphs and that `dotted` differs in
detail between the two backends: circles in the bitmap, per-edge marks in
the terminal. Two of those details were not the medium's fault.

## What was wrong

The terminal's `visit_outline` left every other cell empty for a dashed or
dotted edge, counting from the absolute column: `c % 2` for a horizontal
edge, `r % 2` for a vertical one. The bitmap backend starts its first dash
or dot at the box's own edge, so the pattern is a property of the box. The
terminal's was a property of where the box happened to sit: the same box
drew a different pattern at an even column than at an odd one, and the
pattern shifted by a cell on every scroll, because the parity it counted
from moved with the screen and not with the box.

And the glyph for `dotted` was the box-drawing quadruple dash (┈), which
renders as a row of short dashes. The bitmap draws circles for `dotted`, so
in a terminal `dotted` and `dashed` were both rows of dashes with gaps —
hard to tell apart, and neither of them dots.

## What changed

`src/render/TerminalRenderer.cpp`, in `visit_outline` and the two glyph
functions:

- The gap now counts from the box's edge: `(c - first_col) % 2` and
  `(r - first_row) % 2`. The first mark is one cell in from the corner
  whatever column the box sits in, the same count of marks at an even
  column as at an odd one, and the pattern rides with the box when it
  scrolls. This is the bitmap's positioning, in cells.
- `dotted` is a middle dot (·) on both orientations, not the quadruple
  dash. It reads as dots, as the bitmap's circles do, and is distinct from
  `dashed`'s ┄.

`dashed` keeps its dash glyph and gains the same box-relative counting.
`solid`, `double` and the shading styles are untouched, as is the bitmap
backend.

## The suite

`tests/suites/612-terminal-dotted-is-box-relative.cpp` builds a
`DrawBorderCommand` and renders it to a `TerminalRenderer`, reading the
grid as text:

- `dotted` draws the middle dot and not the quadruple dash, with one empty
  cell between dots;
- `dashed` still draws dashes and no dots, so the two are distinct;
- the same `dotted` border at an even column and at an odd one begins with
  the corner and a dot one cell later in both, and draws the same number
  of dots — the pattern is the box's, not the screen's;
- `dashed` is box-relative the same way;
- `solid` is a continuous line, the control.

## Checks

```
make test                638/638 suites
make render-conformance  71/72 pages with the one recorded AVIF known failure
                         (72 of 72 accounted for); 41/41 body-origin pages;
                         45016/45016 canvas checks
make check-docs / check-numbers / check_rows   ok
```
