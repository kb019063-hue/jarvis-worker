# Phase 834 — the terminal splits a shaded border into its two tones

**Finding:** [`docs/findings/834-both-members-of-a-shaded-pair-drew-alike-in-a-terminal.md`](../findings/834-both-members-of-a-shaded-pair-drew-alike-in-a-terminal.md)

Phase 646 gave the terminal's `groove`, `ridge`, `inset` and `outset` their own
glyphs, and recorded the limit honestly: a cell holds one character, so the
two tones the bitmap splits a band into could not both show, and the two
members of each pair drew the same ink — `░` for `groove` and `ridge`, the
heavy `━ ┃ ┏ ┓ ┗ ┛` for `inset` and `outset`, tinted with neither.

## What changed

`src/render/TerminalRenderer.cpp`:

- **A cell carries two colours, and now the shaded styles use both.** The
  glyph functions are side-aware: a `groove` or `ridge` edge draws a half
  block — `▄` on a top edge, `▀` on a bottom edge, `▐` on a left edge, `▌`
  on a right one — chosen so the *inner* half of the band is the half the
  glyph paints in the foreground, and the *outer* half is the half the
  background colour shows through. The tones come from the same derivation
  the bitmap uses (Phase 512): halfway towards black on the dark side,
  halfway towards white on the light one, `dark_side` true for the top and
  left edges — `groove`'s outer half dark and inner light there, `ridge` the
  exact inverse, bottom and right reversed. The foreground is composited
  over the background it sits on, as the bitmap composites the inner half
  over the outer one.
- **`inset` and `outset` keep the heavy lines and are tinted per edge**, as
  the bitmap tints the whole band: `inset`'s top and left are darkened and
  their bottom and right lightened, `outset` the reverse, instead of both
  drawing in the edge's own colour. Weight had been the only difference
  from `solid` before Phase 646; tone was the difference the bitmap had and
  the terminal did not.
- **A corner takes the horizontal edge that owns it** (the same rule the
  paint order always used): its glyph and its two tones are the top or
  bottom edge's. The bitmap divides a corner along the diagonal (Phase
  597's miter join); one cell cannot, and that stays open as its own row.

## The suite

`tests/suites/834-terminal-shaded-borders-split-in-two-tones.cpp` parses the
ANSI stream the renderer answers — what a terminal would actually show — and
asserts, on a red 96×32 box:

- every border cell of a `groove` top edge is `▄` with background (127,0,0)
  and foreground (255,127,127);
- a `ridge` top edge is the same glyph with the tones the other way round,
  and the two streams differ;
- `groove`'s bottom edge is `▀` with outer light, inner dark; its left edge
  is `▐` and its right edge `▌`, each taking its side's tones;
- `inset`'s top edge is `━` darkened and `outset`'s lightened over the page
  background, the plain glyphs still equal — only the tone separates them;
- a corner takes its horizontal edge's glyph and tones;
- `solid` is untouched in glyph and colour.

`tests/suites/646-terminal-shaded-borders-have-glyphs.cpp` held the pair
alike as its honest clause; its shade assertion now expects the half block
and its comment says where the tones went.

## Checks

```
make test    829 suites (828 on main, and this one new)
```

`make conformance` 1,973/1,973, `make js-conformance` 1,154/1,158, `make
dom-conformance` 678/678, `make url-conformance` 1,188/1,188, `make
xml-conformance` 1,718/1,718, `make wpt` 9,570/9,824 with the same 254
listed failures as `main`, `make diff-trees` 1,500/1,500, `make diff-xml`
3,000/3,000 — none moved: the change paints no page this corpus measures.
`make fuzz` needs the sanitizer build and is CI's.
