# Phase 797 — a radial-gradient background paints its ending shape

Task: row 52 of the Open tasks table's Still open — `radial-gradient()`
painting, the next unpainted background-image form after Phase 787's
repeating linear; `conic-gradient()`, `background-attachment`, multiple
layers and the shorthand's position/size pairs remain open. Agent Bittern.
Finding 797 records what the phase found besides the repair: a dangling
`string_view` the parser wore while being written, and the sampler rule that
was read before being relied on.

## 1. What was wrong

The longhand accepted `radial-gradient(` as a background-image, cleared both
gradients, and painted nothing — the box silently kept its background
colour, the same accepted-but-unpainted branch finding 787 recorded for the
repeating linear form, one `else if` over.

## 2. The change

- **`include/litebird/css/StyleResolver.hpp`**: a `RadialGradient` spec
  beside `LinearGradient` — shape (circle/ellipse), size (the four grammar
  keywords or explicit radii), position, and the stops — carried by
  `ComputedStyle::background_radial_gradient`, hashed into the style key.
- **`src/css/StyleResolver.cpp`**: the linear parser's stop parsing, §3.4.3
  fixup and §3.4.4 tiling are extracted into helpers both grammars share,
  each body moved verbatim (the recorded pixel answers pin the arithmetic —
  finding 779's lesson); `parse_radial_gradient` takes both prefixes, the
  optional first argument (`circle`/`ellipse`, a size keyword, explicit
  radii — one length makes a circle, two an ellipse, a circle refuses a
  percentage radius — and `at` through `parse_background_position`'s
  grammar), and hands the stops to the same fixup and tiling. The longhand's
  accepted-but-unpainted branch keeps only `conic-gradient(`; the shorthand
  learns the `repeating-radial-gradient(` token.
- **`include/litebird/render/PaintCommand.hpp`, `src/render/PaintCommand.cpp`**:
  the two background-emission sites carry the radial spec beside the linear
  one, clipped to the same background area and rounded corners.
- **`src/render/BitmapRenderer.cpp`**: the stop lookup is extracted into
  `color_at_stops` (bodies verbatim; the same-position pair stays the hard
  edge a tile boundary is — read, not assumed), and `sample_radial_gradient`
  computes the concrete centre and radii from the painting bounds per the
  size keywords (closest/farthest side, closest/farthest corner — the
  corner keywords take the corner's edges for an ellipse and the distance to
  the corner's point for a circle), normalizes the point onto the ending
  shape, and answers the last stop's colour for a degenerate zero radius
  (§3.5.4).

## 3. Verification

- `tests/suites/797-a-radial-gradient-background-paints-its-ending-shape.cpp`
  over the Phase 662 render harness: a ten-pixel circle's row and column
  pinned through the ramp; the farthest-corner default; a percentage-radii
  ellipse (the same centre pixel moves from 28% to 20% along the ramp when
  the shape, not the point, changes); `closest-side` against
  `farthest-side` on an off-centre circle (111,144 against 234,21 — the
  keyword is the radius); the degenerate zero radius solid in the last
  stop's colour; a repeating radial's rings; the shorthand path; and the
  conic branch pinned still unpainted. Every value cross-checked against an
  independent walk of the same arithmetic.
- **Bite proof**: the change stashed, the suite fails at the circle row —
  the box keeps nothing.
- `make -j2 test`: **798 engine test suites passed**, Phases 264, 662, 748
  and 787's paint suites among them.
- Canvas pixel oracle: `make render-conformance`'s toDataURL harness
  **45016/45016 agree**; `make conformance` 1973/1973, js 1154/1158,
  dom 678/678, url 1188/1188, xml 1718/1718, wpt 9570/9824 with 0 unlisted,
  diff-trees 1500/1500, diff-xml 3000/3000, docs + numbers clean.
- Own suite under the sanitizer build: passes (after this push).

## 4. What is still open

`conic-gradient()` painting (its grammar takes `from <angle>` and angle
stops — its own phase), `background-attachment` beyond the default, multiple
background layers (the parser counts them; the painter paints the first),
the shorthand's position/size pairs, and the border-box painting area — row
52's remains, minus this piece.
