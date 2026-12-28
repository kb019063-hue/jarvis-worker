# Phase 646 — the terminal draws shaded borders with their own glyphs

**Finding:** [`docs/findings/646-the-terminal-drew-shaded-borders-as-solid.md`](../findings/646-the-terminal-drew-shaded-borders-as-solid.md)

Phase 512 made the bitmap backend paint every border style: `groove` and
`ridge` split a band into two tones, `inset` and `outset` tint an edge.
The terminal backend, which has one glyph per cell, was never given
anything for those four, and drew them as `solid` — `-`, `|` and `+`.

## What changed

`src/render/TerminalRenderer.cpp`, the outline glyph functions:

- **`groove` and `ridge`** draw `░` (a shade block) on every cell of an
  edge, corners included.
- **`inset` and `outset`** draw the heavy lines `━` and `┃`, with the
  corners `┏ ┓ ┗ ┛`. Heavy against the light `-` and `|` of `solid` is the
  closest a single cell comes to the bitmap's tone difference.

The members of each pair draw the same glyph. A cell holds one character,
so the two tones of `groove` (or of `inset`) cannot both show. The bitmap
keeps them apart; the terminal does not, and the row says so.

## The suite

`tests/suites/646-terminal-shaded-borders-have-glyphs.cpp`:

- `groove`'s top edge is twelve `░` and no `-`;
- `ridge` draws the same shade;
- `inset` and `outset` draw `┏━━━━━━━━━━┓` over `┗━━━━━━━━━━┛`;
- `inset`'s side is `┃` on a taller box;
- `solid` is untouched (`+----------+`), and `groove` and `inset` each
  differ from it.

## Checks

```
make test    656/656 suites
```
