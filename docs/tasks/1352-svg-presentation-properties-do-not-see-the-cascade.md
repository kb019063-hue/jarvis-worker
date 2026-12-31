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

Phase 1471 routes **`opacity`, `fill-opacity` and `stroke-opacity`** through
the document cascade. `opacity` is non-inherited and applied once to the whole
element or group; the two paint opacities inherit. Presentation hints remain
below author declarations, including rollback, and computed style exposes the
same values ([phase](../phases/1471-svg-opacity-follows-the-document-cascade.md),
[finding](../findings/1471-svg-opacity-did-not-follow-the-document-cascade.md)).

**Phase 1521 routes the stroke geometry and `fill-rule`** ([phase](../phases/1521-svg-stroke-geometry-follows-the-cascade.md), [finding](../findings/1521-svg-stroke-geometry-ignored-the-stylesheet.md)): `stroke-width`, `stroke-dashoffset` (lengths canonicalised to px against font, root and the viewport diagonal), `stroke-miterlimit` (a number), `stroke-linecap`, `stroke-linejoin` and `fill-rule` (keywords) join the probe machinery — hints below author rules, `all:` expanded, inheritance and rollback as for fill. Suite 1471's two `all:` cases pin `stroke-width:6` after the `all:`, since `all:` now honestly resets the width to 1px under them.

**Phase 1595 routes `display` and `visibility`** ([phase](../phases/1595-svg-display-visibility-follow-the-cascade.md), [finding](../findings/1595-svg-display-visibility-ignored-the-stylesheet.md)): both properties join the painter's probe cascade and the script-facing SVG hint cascade, with non-inherited `display`, inherited `visibility`, layer rollback, root SVG and `<use>`/`<symbol>` coverage.

**Phase 1639 routes `stroke-dasharray`** ([phase](../phases/1639-svg-stroke-dasharray-follows-the-cascade.md), [finding](../findings/1639-svg-stroke-dasharray-did-not-follow-the-document-cascade.md)): its comma/whitespace list grammar, computed list, variables, comments, inheritance, `all:` and layer rollback now join the painter and script-facing cascades, with presentation attributes retained as lower-priority hints. Negative literals are invalid; evaluated math is clamped to the permitted non-negative range.

**Done in Phase 1700** ([phase](../phases/1700-a-nested-svgs-own-diagonal-is-the-percentage-basis-inside-it.md),
[finding](../findings/1700-the-percentage-basis-was-the-roots-diagonal.md)): percentage stroke
lengths under a nested `<svg>` now resolve against that viewport's own normalised
diagonal. `SvgFontCascade::basis_for` walks to the nearest enclosing `<svg>`, asks
`svg_viewport_of` for the coordinate system it establishes (`width`/`height` against
the enclosing viewport, or its `viewBox`) and caches it per `<svg>`; the outermost
`<svg>` keeps the basis the cascade was built with, so Phase 1521's answers stand.
The suite paints six documents and ten pixels, and it fails on the base at the first
one that separates the two bases. Still open, and not this task's: a `<use>` instance
of a `<symbol>`, whose viewport is the instance's and not a DOM ancestor's.

## Files

`src/render/SvgRenderer.cpp` (`resolve_element_style`, `TextCollector`,
`render_element`), `src/css/CssParser.cpp` (anonymous layer identity),
`src/js/DomStyleBindings.cpp` (computed style),
`include/litebird/render/SvgRenderer.hpp`, `tests/suites/`

## Described in

`docs/phases/1352-letter-spacing-and-word-spacing-reach-svg-text.md`,
`docs/phases/1366-svg-font-size-follows-the-document-cascade.md`,
`docs/phases/1428-svg-text-spacing-follows-the-document-cascade.md`,
`docs/phases/1431-svg-fill-and-stroke-follow-the-document-cascade.md`,
`docs/phases/1471-svg-opacity-follows-the-document-cascade.md`,
`docs/phases/1595-svg-display-visibility-follow-the-cascade.md`,
`docs/findings/1595-svg-display-visibility-ignored-the-stylesheet.md`,
`docs/phases/1639-svg-stroke-dasharray-follows-the-cascade.md`,
`docs/findings/1639-svg-stroke-dasharray-did-not-follow-the-document-cascade.md`,
SVG 2 §6.4 (Styling), §14.5 (opacity), CSS Cascade 5 §6.1.

## Note

Use the same two-property oracle when routing spacing: compare the engine's PNG
columns with Chromium's `getComputedTextLength()` and painted ink.
