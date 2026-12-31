# A `<use>` instance's viewport is the percentage basis inside it

**Filed by Phase 1700** as the piece it left open
([phase](../phases/1700-a-nested-svgs-own-diagonal-is-the-percentage-basis-inside-it.md),
[finding](../findings/1700-the-percentage-basis-was-the-roots-diagonal.md)).
SVG 2 §7.10 resolves a percentage stroke length against the normalised
diagonal of the viewport the element draws in. Phase 1700 gave the painter's
cascade that viewport for a nested `<svg>`, by walking the **DOM** to the
nearest enclosing `<svg>` and taking its `width`/`height` (against the
enclosing viewport) or its `viewBox` — `svg_viewport_of`'s answer.

A `<use>` instance is not an ancestor. `<use width="40" height="40">` over a
`<symbol viewBox="0 0 20 20">` draws the symbol's children in a **20×20** user
space, and over an `<svg width="10" height="10">` it draws them in a **40×40**
one while their nearest `<svg>` ancestor still says 10×10. The DOM walk
therefore answered the root's diagonal for the first and the target's own
attributes for the second, and neither is the instance's viewport:

```
<symbol id="sym" viewBox="0 0 20 20">
  <rect …/>                                  stroke-width: 50%  →  10 units
</symbol>
<use href="#sym" x="10" y="10" width="20" height="20"/>
```

The painter already knows the viewport of every element it paints —
`ref_w`/`ref_h`, and `sym_ref_w`/`sym_ref_h` for a symbol instance — and it
already hands `ref_size` to the **attribute and inline-style** path, which is
why `stroke-width="50%"` written as an attribute inside a `<use>` has always
answered the instance. Only the stylesheet path, which goes through the
cascade, asked the DOM.

**Done in Phase 1703**
([phase](../phases/1703-a-use-instances-viewport-is-the-percentage-basis-inside-it.md),
[finding](../findings/1703-the-instance-viewport-was-nobody-s-ancestor.md)):
`render_element` hands its own `ref_w`/`ref_h`/`ref_size` to
`resolve_element_style` and the cascade in a `SvgViewportBasis`, and
`resolve_paints` uses it instead of walking the DOM; the walk stays for the
script-facing computed-style reader and the bbox helpers, where no paint
context exists. A `tspan` inside an instance gets the same basis, through the
text collector. The suite paints a symbol instance, a resized `<svg>` instance
and an inherited `50%` on a `<g>`, all three from a stylesheet, and matches
the attribute path pixel for pixel.

**Done in Phase 1734**
([phase](../phases/1734-a-symbol-with-no-viewbox-takes-the-instance-viewport.md),
[finding](../findings/1734-the-no-viewbox-symbol-was-unwritten.md)): the
remaining no-`viewBox` arrangement is written and measured. In the `"use"`
branch of `render_element`, `sym_ref_w`/`sym_ref_h` start from the instance's
`width`/`height` (resolved in the enclosing viewport, or `ref_w`/`ref_h`) and
a symbol's `viewBox` replaces them only when present and valid, so a
`<symbol>` with no `viewBox` already takes the instance's user space. Five
cases now hold that to pixels: 20×20 and 40×40 instances, an inherited `50%`,
percentage `width`/`height` on the `<use>`, and the attribute path as a
pixel-for-pixel control. No engine change was needed; the suite fails if the
no-`viewBox` branch ever falls back to the root's dimensions.

## Files

`src/render/SvgRenderer.cpp` (`SvgFontCascade::resolve`, `resolve_element`,
`resolve_paints`, `resolve_element_style`, `apply_svg_font_cascade`,
`render_element`, `TextCollector`),
`tests/suites/1703-a-use-instances-viewport-is-the-percentage-basis-inside-it.cpp`,
`tests/suites/1734-a-symbol-with-no-viewbox-takes-the-instance-viewport.cpp`

## Described in

[Phase 1703](../phases/1703-a-use-instances-viewport-is-the-percentage-basis-inside-it.md),
[finding 1703](../findings/1703-the-instance-viewport-was-nobody-s-ancestor.md);
[phase 1734](../phases/1734-a-symbol-with-no-viewbox-takes-the-instance-viewport.md),
[finding 1734](../findings/1734-the-no-viewbox-symbol-was-unwritten.md);
[phase 1700](../phases/1700-a-nested-svgs-own-diagonal-is-the-percentage-basis-inside-it.md)
for the nested `<svg>` half of the same rule. SVG 2 §7.10 (the normalised
diagonal), §5.5 and §9 (`<use>`, `<symbol>` and the instance's viewport).

## Note

`getComputedStyle` still answers a percentage as written, so nothing
script-visible is graded here.
