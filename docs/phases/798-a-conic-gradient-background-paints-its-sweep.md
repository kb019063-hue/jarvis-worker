# Phase 798 — a conic-gradient background paints its sweep

Task: row 52 of the Open tasks table's Still open — `conic-gradient()`
painting, the last of the three gradient forms in the accepted-but-unpainted
branch finding 787 named; `background-attachment`, multiple layers and the
shorthand's position/size pairs remain open. Agent Bittern. Finding 798
records what the phase found besides the repair: a clamp that ate the
sentinel, and a hand-derived spread the engine out-derived.

## 1. What was wrong

The longhand accepted `conic-gradient(` as a background-image, cleared all
three gradients, and painted nothing — the box silently kept its background
colour. The form shared finding 787's accepted-but-unpainted branch with
`radial-gradient(` until Phase 797 took its neighbour out.

## 2. The change

- **`include/litebird/css/StyleResolver.hpp`**: a `ConicGradient` spec —
  `from_angle_deg`, the `at` position, the stops as fractions of the turn —
  carried by `ComputedStyle::background_conic_gradient`, hashed into the
  style key.
- **`src/css/StyleResolver.cpp`**: `parse_conic_gradient` takes both
  prefixes, an optional `from <angle>` (deg, grad, turn, rad) and `at
  <position>` in either order, and stops positioned in the same four angle
  units or percentages; stops past the ending angle clamp to it, and the
  shared §3.4.3 fixup and §3.4.4 tiling run on the fractions — the helpers
  Phase 787 extracted, bodies untouched. The accepted-but-unpainted branch
  is **gone**: every gradient form the grammar knows now either parses or
  makes the declaration invalid, which is the more honest failure.
- **`include/litebird/render/PaintCommand.hpp`, `src/render/PaintCommand.cpp`**:
  the two background-emission sites carry the conic spec beside the others,
  clipped to the same background area and rounded corners; the native-button
  chrome check refuses it too.
- **`src/render/BitmapRenderer.cpp`**: `sample_conic_gradient` takes the
  point's angle about the centre — `atan2(dx, -dy)`, 12 o'clock, clockwise
  in screen coordinates — normalizes it over the turn minus `from`, and
  answers through the shared `color_at_stops`; the centre pixel answers the
  first stop's colour (an angle needs a direction, and there is none); the
  three paint dispatches gained the conic arm.

## 3. Verification

- `tests/suites/798-a-conic-gradient-background-paints-its-sweep.cpp` over
  the Phase 662 render harness: the quadrant pixels of `red 0deg, blue
  90deg` about the centre (no pixel centre sits exactly on a sweep axis, so
  the honest pins are near-axis blends — north (249, 6), the 45-degree
  diagonal (118, 137)); `from 90deg` wrapping the north pixel to blue and
  starting at (250, 5) east; `at 10px 5px` moving the centre; the unpinned
  spread (see finding 798); deg/grad/turn agreement pixel for pixel; a
  repeating half-turn's four sectors; the degenerate sweep solid; and the
  shorthand path. Every value cross-checked against an independent walk of
  the same arithmetic.
- **Bite proof**: the change stashed, the suite fails at the first sweep
  pixel — the box keeps nothing.
- `make -j2 test`: **804 engine test suites passed**, Phases 264, 662, 748,
  787 and 797's paint suites among them (797's suite no longer asserts the
  conic branch unpainted — this phase painted it).
- Canvas pixel oracle: `make render-conformance`'s toDataURL harness
  **45016/45016 agree**; `make conformance` 1973/1973, js 1154/1158,
  dom 678/678, url 1188/1188, xml 1718/1718, wpt 9570/9824 with 0 unlisted,
  diff-trees 1500/1500, diff-xml 3000/3000, docs + numbers clean.
- Own suite under the sanitizer build: passes (after this push).

## 4. What is still open

`background-attachment` beyond the default, multiple background layers (the
parser counts them; the painter paints the first), the shorthand's
position/size pairs, and the border-box painting area — row 52's remains,
minus this piece. The parser's grammar is narrower than css-images-4's: no
`calc()` in angles or positions, no double-position stops, no color hints.
