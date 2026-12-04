# Phase 787 — a repeating-linear-gradient background repeats its stops

Task: row 52 of the Open tasks table's Still open —
`repeating-linear-gradient()` painting, one of the unpainted background-image
forms beside `radial-gradient()`, `conic-gradient()`, `background-attachment`
and multiple layers, which stay open. Agent Bittern. Finding 787 records the
shape of the gap: the value parsed, resolved and hashed and painted nothing —
the quietest failure a painter can have — and one suspicion about the
sampler's same-position stops that was checked rather than assumed.

## 1. What was wrong

The longhand handler recognised `repeating-linear-gradient(`, set
`has_background_image` — and cleared both the gradient and the URL, painting
nothing: a page with a repeating-gradient stripe background got the page's
background colour. The shorthand's expander kept the token whole, so the
value was never obviously broken — it parsed, resolved and vanished at paint.

## 2. The change

`src/css/StyleResolver.cpp`, in `parse_linear_gradient` and the
`background-image` longhand:

- **Both prefixes parse through the one grammar.** The repeating form's
  argument grammar is the plain form's whole (CSS Images 3 §3.4.4) — only
  the prefix differs — so `parse_linear_gradient` takes either prefix and
  remembers which it saw.
- **The repetition is baked into the stop list at resolve time.** After the
  §3.4.3 stop fixup (which the plain form already ran), the stops tile at the
  period *last stop minus first stop*: copies shifted by whole periods cover
  the gradient line, and consecutive tiles abut exactly because a tile's
  last stop sits at the position the next tile's first stop is shifted to.
  A zero or negative period — every stop pinned to one position — is a
  solid paint of the last stop's colour, written as two stops so the painter
  sees an ordinary gradient. The painter, the paint command and the style
  hash are untouched: `sample_linear_gradient`'s own clamping of the line's
  ends gives the extremes the first and last stop colours, as the
  specification has it, and a same-position stop pair reads as the hard
  edge the tile boundary is.
- The longhand's "recognised, accepted, and not yet painted" branch keeps
  only `radial-gradient(` and `conic-gradient(`.

## 3. Verification

- `tests/suites/787-a-repeating-linear-gradient-background-repeats-its-stops.cpp`,
  over the Phase 662 render harness: red→blue over a quarter of a 40-pixel
  box reads (242, 13), (217, 38), …, (13, 242) across each ten-pixel period
  and starts over — pixel *x* answers what pixel *x* + 10 does, every one of
  the forty pinned to the centres' blends, cross-checked against an
  independent walk of the same arithmetic; the plain gradient with the same
  stops agrees on the first period and clamps to blue after it, which is the
  difference the repetition makes; every stop pinned to one position paints
  the last stop's colour solid; the default 180° repeats down a tall box the
  same way; uneven stops (red 0%, green 10%, blue 25%) tile the three-stop
  run whole, with both segments' blends pinned; and the `background:`
  shorthand paints the same fill as the longhand.
- **Bite proof**: the parse change stashed, the suite fails at the first
  repeating pixel — the longhand's old branch drops the gradient and the box
  keeps nothing.
- `make -j2 test`: **796 engine test suites passed**, including Phase 662's
  background suites and Phase 264's gradient suite.
- Canvas pixel oracle: `make render-conformance`'s toDataURL harness
  **45016/45016 agree**; `make conformance` 1973/1973, js 1154/1158,
  dom 678/678, url 1188/1188, xml 1718/1718, wpt 9570/9824 with 0 unlisted,
  diff-trees 1500/1500, diff-xml 3000/3000, docs + numbers clean.
- Own suite under the sanitizer build: passes (after this push).

## 4. What is still open

`radial-gradient()` and `conic-gradient()` painting, `background-attachment`
beyond the default, multiple background layers (the parser counts them; the
painter paints the first), the shorthand's position/size pairs, and the
border-box painting area — row 52's remains, minus this piece.
