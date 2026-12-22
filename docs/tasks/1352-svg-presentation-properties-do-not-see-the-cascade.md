# SVG presentation properties do not see the cascade

**SVG presentation properties are read from the element's attributes and its
`style` attribute only** (found by Phase 1352,
[phase](../phases/1352-letter-spacing-and-word-spacing-reach-svg-text.md),
[finding](../findings/1352-svg-text-read-neither-word-separation.md)).

`src/render/SvgRenderer.cpp` resolves an SVG element's own `SvgStyle` in
`resolve_element_style`: it walks a fixed list of presentation attributes
(`fill`, `stroke`, `font-size`, `letter-spacing`, …, since Phase 1352) and then
`parse_inline_style_attr` over the `style` attribute. Nothing else. A rule in a
`<style>` block or an external stylesheet is resolved by the document's cascade
into `ComputedStyle` — for every element, SVG ones included — and the SVG
painter never asks for it.

Measured 22 December 2026 on the tree of Phase 1352: a page with
`<style>text { font-size: 40px; letter-spacing: 40px }</style>` and
`<svg><text x="10" y="60">AB</text></svg>` painted `AB` at 16px with no spacing
(ink columns 10–30 in a 60-row band), where Chromium 158.0.0 paints it at 40px
with the spacing (`getComputedTextLength()` 134.813, `letter-spacing` 40px, read
through `tools/watch/chrome.sh`). The same is true of `fill`, `stroke`,
`opacity` and every other presentation attribute: `<text class="heavy">` styles
nothing.

**Still open:** route the SVG style resolution through the element's computed
style — presentation attributes are the lowest-priority "author" declarations,
an inline `style` attribute beats them, and a document rule beats both — while
keeping the SVG-only properties (`fill-rule`, `stroke-dasharray`, `text-anchor`,
`fill`/`stroke` paint servers) that the cascade does not model. The order is
CSS 2.1 §6.4.1's, and the oracle is Chromium: the same page reading the same
`getComputedTextLength()` and the same painted ink.

**A `<style>` rule for `letter-spacing` on SVG text does not change the
inheritance inside the SVG subtree either:** a `<tspan>` starts from its
parent's `SvgStyle`, which is right, but the root of that subtree starts from the
attributes.

## Files

`src/render/SvgRenderer.cpp` (`resolve_element_style`, `TextCollector`,
`render_element`), `include/litebird/render/SvgRenderer.hpp`, `tests/suites/`

## Described in

`docs/phases/1352-letter-spacing-and-word-spacing-reach-svg-text.md` (the
paragraph that records the door as shut), SVG 2 §6.4 (Styling), CSS 2.1 §6.4.1
(cascade order).

## Note

The oracle is a page whose SVG text carries the spacing in a `<style>` block and
which paints it: the engine's PNG columns and Chromium's `getComputedTextLength`.
The decided shape is the smallest step that makes one property work end to end —
`font-size` through the computed style — because the cascade order, the
inheritance and the paint are three questions and only the first one has a
measured answer today.
