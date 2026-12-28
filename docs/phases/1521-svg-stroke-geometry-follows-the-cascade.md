# Phase 1521: SVG stroke geometry and fill-rule follow the cascade

The stroke-geometry remainder of the SVG presentation-properties row
since Phase 1352
([task](../tasks/1352-svg-presentation-properties-do-not-see-the-cascade.md),
[finding 1521](../findings/1521-svg-stroke-geometry-ignored-the-stylesheet.md)).
Phases 1366, 1428, 1431 and 1471 routed font-size, the word separations,
fill/stroke/color and the opacity family through the painter's own
document cascade; this phase admits the six properties that were still
read from attributes and inline style only.

## What was wrong

`resolve_element_style` applied `stroke-width`, `stroke-linecap`,
`stroke-linejoin`, `stroke-miterlimit`, `stroke-dashoffset` and
`fill-rule` from the presentation attributes and the `style` attribute.
A stylesheet could not change them at all — measured on the claim base
(`87cac35`) through BMP renders: `rect{stroke-width:18}` over a
`stroke-width="2"` attribute left the 2px stroke standing,
`line{stroke-linecap:round}` left the square cap, `stroke-linejoin:bevel`
kept the miter tip, `stroke-miterlimit:1` kept the miter,
`fill-rule:evenodd` left the same-direction overlap filled and
`stroke-dashoffset:5` left the dash unshifted. Their correct values per
CSS Fill and Stroke and SVG 2 cascade over the hints exactly as fill
does; the painter simply never asked.

## The fix

All in `src/render/SvgRenderer.cpp`, extending the probe machinery of
Phases 1431/1471 from the paint servers and opacities to:

- `stroke-width` and `stroke-dashoffset` (lengths), canonicalised to px
  in `resolve_paints` against the element's font size (em), the root
  size (rem), sibling position and the viewport's normalised diagonal
  (%), through the shared calc evaluator — the same context the opacity
  family evaluates in, plus the diagonal the cascade now stores from its
  constructor viewport. Negative widths are invalid, as on the attribute
  path.
- `stroke-miterlimit` (a number, at least 1), canonicalised the same way.
- `stroke-linecap`, `stroke-linejoin` and `fill-rule` (keywords),
  validated against their grammars and stored as written.

Each property gets its probe, value and per-layer bucket custom
properties (`--litebird-svg-…-1521`), a reset in the probe layer, hint
reading through the existing `paint_hint` (the attribute, validated by
the new syntax gates), and admission to `svg_paint_property`, which is
what skips the attribute when a cascade is present and injects the
probes into adjusted sheets and the inline-style guard — including the
two `all:` expansions. All six are inherited: an unwon property takes
the parent's computed string, `unset` is inherit, `initial` the initial
above, and `revert-layer` rolls through the buckets as fill does.
Variables substitute before the grammar is checked, as for opacity.

One mend rides along: suite 1471's `all:initial`/`all:unset` cases
sampled the stroke at a point only the attribute's 6px width reaches;
with `all:` now honestly resetting stroke-width to 1px, those two cases
pin `stroke-width:6` after the `all:` (their subject is the opacities).

## Evidence

- Suite `1521-svg-stroke-geometry-follows-the-cascade.cpp`: red with
  `SvgRenderer.cpp` restored to the base (the first stroke-width
  assertion fails), green here. It carries all six properties against
  hints, precedence (inline over stylesheet, `!important` over inline),
  bogus values, calc/var/em/% lengths, inheritance, `unset`/`initial`,
  `all:unset`, and the hint-beats-inheritance rule for linecap.
- CLI BMP probes before/after on the six shapes: every stylesheet pixel
  flips as Chromium's cascade requires; attribute-only controls and the
  inline control are identical before and after.
- `make test`: **1,307 engine suites + 114 cross-origin checks**, all
  passing (suite 1471 mended as above).

## Still open

- `stroke-dasharray` stays attribute-and-inline only: its list grammar
  (lengths and percentages, `none`) wants the same canonicalisation as a
  list, a step past this phase's scalars.
- `display` and `visibility` on SVG elements still ignore the stylesheet
  (the painter reads them from attributes and inline style). `display`
  pruning interacts with subtree rendering, and `visibility` with the
  inherited computed style the painter does not otherwise consult for
  shapes; each wants its own measurement.
- A percentage stroke length under a nested `<svg>` resolves against the
  root viewport's diagonal, the only one the cascade stores; the
  attribute path used the element's own viewport. Nested-viewport
  percentages under the cascade are the residue.
