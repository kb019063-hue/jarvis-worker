# Phase 850 — a terminal corner splits along the diagonal

**Finding:** [`docs/findings/850-a-terminal-corner-split-with-its-horizontal-edge.md`](../findings/850-a-terminal-corner-split-with-its-horizontal-edge.md)

Phase 834 gave the terminal's shaded edges their two tones and left the
corners with the horizontal edge's arrangement: a `groove` corner was the top
edge's half block laid out horizontally, whatever the vertical edge that met
it there would have said. The bitmap divides a corner along the diagonal
between the two edges — Phase 597's miter join — and hands each half the tone
of the edge that continues into it, so the terminal corner was the one cell
of the box that still ignored the join.

## What changed

`src/render/TerminalRenderer.cpp`:

- **`visit_outline`'s paint callback carries the meeting edge**: the four
  edge runs pass the same side twice, and each corner passes the horizontal
  edge that owns it *and* the vertical one that meets it there, so a corner
  cell knows both bands.
- **`outline_glyph_corner` takes both edges' styles**: a `groove`/`ridge`
  corner draws the triangle whose painted half faces the box's interior
  (`◢ ◣ ◥ ◤`, one per corner) — the owning edge's inner tone goes in the
  foreground there and its outer tone in the background, so the corner splits
  along the diagonal, outer out, inner in. An `inset`/`outset` corner whose
  two halves would take the same tone (`inset`'s top-left and bottom-right,
  `outset`'s too) keeps the box glyph `┏ ┓ ┗ ┛` in that one tone,
  foreground-only ink as before; a *mixed* corner draws the triangle whose
  painted half is the horizontal edge's, with the vertical edge's tone in the
  background — the miter join's rule, one tone per half.
- **The paint handler derives both halves' tones** the way Phase 512 derives
  the edges': halfway to black on the dark side, halfway to white on the
  light one. `double`, `solid` and the rest keep the glyphs and colours they
  always had; the corner is still the horizontal edge's to own.

## The one-cell compromise, stated

The bitmap's corner holds four tones: each half of a `groove`/`ridge` corner
is itself a two-tone band (the top edge's pair above the diagonal, the left
edge's below it — reversed for the edges that are not the dark side). One
terminal cell holds two colours. This phase shows the *owning horizontal
edge's* pair along the diagonal, so a `groove` corner reads outer-dark-out,
inner-light-in all round the box — true of the whole corner for its top and
left edges, and of the corner's outer half only where the bottom or right
edge owns it. Where the two edges are of different families (`groove` meeting
`outset`, say) the vertical half takes the vertical edge's own band colour.
The task file says what this closes and what no one-cell border can say.

## The suite

`tests/suites/850-terminal-corners-split-along-the-diagonal.cpp` reads the
four corners of `groove`, `ridge`, `inset`, `outset`, `solid` and `double`
out of the ANSI stream and holds each to its glyph and its two colours: the
interior triangles with the owning edge's pair, the mixed `inset`/`outset`
corners with each half's own tone, the uniform ones with the box glyph, and
the untoned styles untouched. Suites 646 and 834 held the corners to the
horizontal edge's arrangement; their corner expectations follow the diagonal
now.

## Checks

```
make test    832 suites (831 on main, and this one new)
```
