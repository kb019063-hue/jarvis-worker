# Finding 808 — the lowercased piece, and the background that painted nowhere

Status: **resolved** by Phase 808
(`docs/phases/808-a-background-image-paints-its-layers-bottom-to-top.md`):
background-image paints its layers, the pieces split as written, and the
propagated stack reaches the canvas. Two things the phase found while
writing it, and two notes.

## The finding, first part: the lowercased piece

The layer rewrite split `background-image`'s value into comma pieces from
`val_lower` — the whole value lowercased for keyword matching, as most of
this parser's dispatch does. But a piece can be a data URI, and a data
URI's base64 payload is case-sensitive: lowercasing it changes the bytes,
the decode fails, and the layer silently paints nothing — suite 662's
rounded-tile pin went white on an image that had painted for seven phases.
The old single-value code had dodged this by testing the prefix on
`val_lower` and passing the original `val` to the url parser; per-piece
code must do the same — split the value as written, lower a copy per piece
for the keyword tests, and hand the url parser the original. The same trap
waits for any list-valued property that can carry a data URI (`list-style-image`,
`cursor`, `src` in `@font-face`), so the rule is repo-level: **lowercase for
matching, never for the value**.

## The finding, second part: the background that painted nowhere

The canvas propagation (CSS Backgrounds 3 §2.14.2) marked the html or body
box `background_propagated` whenever the element had any background, but
carried only the colour and a *linear* gradient onto the canvas — a radial,
conic or url background on html or body was marked propagated and painted
nowhere: the canvas said "taken", and nothing took it. The phase's rewrite
propagates the whole layer stack, and the suite pins the tell: a body
radial gradient with a margin paints the margin red, where the body box
paints nothing and only the canvas can.

## Notes

- LayoutBox has a byte budget (`static_assert(sizeof(LayoutBox) < 400)`,
  tests/suites/423) that refuses new fields: the layer vector on every box
  tripped it immediately, and the answer was a shared pointer only the
  propagating root allocates. The budget is doing its job — check it before
  adding fields, not after.
- The suite's first draft pinned a "solid disc" as `radial-gradient(circle
  closest-side, #ff0000 100%, #ff0000)` — the last stop's colour continues
  beyond the ending shape, so that is red everywhere, not a disc. The
  bounded form needs a transparent final stop (`#ff0000 90%, transparent
  100%`), and the pins must sit inside the bounded radius. The task row's
  standing caution, again: the hand-written expectation was wrong where the
  engine was right.

## The fix

Phase 808, section 2. Verified by `make -j2 suite
SUITE=tests/suites/808-a-background-image-paints-its-layers-bottom-to-top.cpp`
— it prints `PASSED`; reversing the emission loop's order fails it at the
order pin, and the lowercased split (reproduced mid-phase) failed 662's
tile pin at white.

## What it still costs

`background-attachment` and the shorthand's position/size pairs remain row
52's; `background-clip: text` still paints the padding box; position, size
and repeat are single-valued fields applied to every layer, so a
multi-layer page cannot position its layers differently yet. The url
layers' tiles on the canvas take the source box's border box as their
positioning area — right for a root element the size of the initial
containing block, approximate otherwise.
