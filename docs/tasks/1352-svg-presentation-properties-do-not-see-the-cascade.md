# SVG presentation properties do not see the cascade

**SVG presentation properties used to be read from the element's attributes
and its `style` attribute only** (Phase 1352,
[phase](../phases/1352-letter-spacing-and-word-spacing-reach-svg-text.md),
[finding](../findings/1352-svg-text-read-neither-word-separation.md)). Phase
1366 routed **`font-size`** through the document cascade in the SVG painter;
`text`, `tspan`, `textPath`, groups and `<use>` now share that computed size
([phase](../phases/1366-svg-font-size-follows-the-document-cascade.md),
[finding](../findings/1366-svg-font-size-did-not-follow-the-document-cascade.md)).
Phase 1428 routes **`letter-spacing` and `word-spacing`** through that cascade,
including inheritance into `<tspan>` and `<textPath>`, precedence over SVG
presentation hints, and the same values in the text box and computed style
([phase](../phases/1428-svg-text-spacing-follows-the-document-cascade.md),
[finding](../findings/1428-svg-text-spacing-did-not-follow-the-document-cascade.md)).

The original oracle was `<style>text { font-size: 40px; letter-spacing: 40px
}</style>` and `<svg><text x="10" y="60">AB</text></svg>`: Chromium 158.0.0
reported 40px, 40px spacing and `getComputedTextLength()` 134.813; the engine
painted 16px with no spacing. Both properties are now routed; the geometry
and spacing paths remain separate from `getComputedTextLength()`, which is
not implemented here.

Phase 1431 routes **`fill` and `stroke`** through the document cascade without
losing SVG paint servers. Presentation attributes precede author rules; normal
inline beats normal stylesheet declarations, and `!important` reverses that
order. Paint inheritance and `currentColor` reach descendants and use instances
([phase](../phases/1431-svg-fill-and-stroke-follow-the-document-cascade.md),
[finding](../findings/1431-svg-fill-and-stroke-did-not-follow-the-document-cascade.md)).

**Still open:** route the other SVG presentation properties (including
`opacity`) through the same cascade, keeping SVG-only properties that
`ComputedStyle` does not model.

## Files

`src/render/SvgRenderer.cpp` (`resolve_element_style`, `TextCollector`,
`render_element`), `src/css/CssParser.cpp` (anonymous layer identity),
`src/js/DomStyleBindings.cpp` (computed style),
`include/litebird/render/SvgRenderer.hpp`, `tests/suites/`

## Described in

`docs/phases/1352-letter-spacing-and-word-spacing-reach-svg-text.md`,
`docs/phases/1366-svg-font-size-follows-the-document-cascade.md`,
`docs/phases/1428-svg-text-spacing-follows-the-document-cascade.md`,
`docs/phases/1431-svg-fill-and-stroke-follow-the-document-cascade.md`, SVG 2 §6.4
(Styling), CSS Cascade 5 §6.1.

## Note

Use the same two-property oracle when routing spacing: compare the engine's PNG
columns with Chromium's `getComputedTextLength()` and painted ink.
