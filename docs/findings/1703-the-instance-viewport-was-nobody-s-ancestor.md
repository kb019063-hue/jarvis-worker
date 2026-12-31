# Finding 1703 — the instance's viewport was nobody's ancestor

**Severity:** visible rendering. A percentage stroke length declared in a
stylesheet inside a `<use>` instance was painted at the wrong scale — 50.91
units where the symbol's viewport asks for 10, or 5 where a resized `<svg>`
instance asks for 20 — while the same length written as an **attribute** in
the same document was right.

[Phase 1700](../phases/1700-a-nested-svgs-own-diagonal-is-the-percentage-basis-inside-it.md)
taught the SVG painter's cascade that the percentage basis of a stroke length
is the normalised diagonal of the viewport the element draws in, and answered
"which viewport" by walking the DOM to the nearest enclosing `<svg>`. That is
the viewport for a nested `<svg>`, because the viewport *is* an ancestor. It
is not the viewport for a `<use>` instance: the instance's `width`/`height`
and the referenced `<symbol>`'s `viewBox` describe a user space that no
ancestor of the painted children names. Phase 1700 wrote the gap down where it
stopped and filed it as
[task 1703](../tasks/1703-a-use-instances-viewport-is-the-percentage-basis-inside-it.md).

The tell was already in the file. `render_element` passes `ref_size` — the
diagonal of the viewport it is painting into — to `apply_style_property` and
`parse_inline_style_attr`, which is why the *attribute* path has always
answered an instance correctly: `stroke-width="50%"` on a rect inside a
`<symbol>` is 10 units, as SVG 2 asks. Only the stylesheet path went through
`SvgFontCascade`, and the cascade had no way to be told what the painter knew.

Phase 1703 hands it over as a value: `SvgViewportBasis{ref_w, ref_h,
ref_size}` from `render_element` (and from `TextCollector` for text),
threaded through `resolve_element_style`, `apply_svg_font_cascade`,
`resolve`, `resolve_element` and `resolve_paints`. The DOM walk survives for
the script-facing computed-style reader and the bbox helpers, which have no
paint context — that is the honest division: the painter answers where it
paints, and the tree answers where nothing is painted.

Measured by painting: five documents in
`tests/suites/1703-a-use-instances-viewport-is-the-percentage-basis-inside-it.cpp`,
including the attribute path compared pixel for pixel against the stylesheet
one over a whole scanline, and the root-viewport case that must not move. The
suite fails on the base at its first discriminating pixel.
