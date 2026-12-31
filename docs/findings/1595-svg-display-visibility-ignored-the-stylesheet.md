# Finding 1595 — SVG display and visibility ignored the stylesheet

**Severity:** conformance, visible in any SVG whose stylesheet sets `display`
or `visibility`: the painted result and `getComputedStyle` could retain the
presentation attribute's value instead of the cascade's value.

[Task 1352](../tasks/1352-svg-presentation-properties-do-not-see-the-cascade.md)
had already routed the SVG font, spacing, paint and opacity properties through
the document cascade. `display` and `visibility` were still read from the
element's attributes and inline `style` only in `SvgRenderer.cpp`. The
script-facing SVG hint list in `DomStyleBindings.cpp` omitted them too. Thus a
rule such as `rect { display:none }` or `g { visibility:hidden }` did not reach
the painter, and an attribute-only hint was not faithfully exposed to script.

Phase 1595 admits both properties to the renderer's existing probe cascade,
including per-layer rollback, `all:`, variables and CSS-wide keywords. `display`
uses its initial value when it does not inherit and prunes a `none` subtree;
`visibility` inherits and can be overridden by a descendant. The same resolved
values reach root and nested SVG, ordinary `<use>` targets and the special
`<symbol>` instance path. The computed-style reader now includes both hints and
their rollback behavior.

The regression suite checks pixels and computed style for precedence,
inheritance, invalid values, variables, CSS-wide keywords, layers and rollback,
plus root SVG and `<use>`/`<symbol>` behavior. The focused suite and all seven
related SVG suites pass. `make -j1 test` passes all **1,364 engine suites** and
**114 cross-origin checks**. No reference browser was available for a separate
Chromium comparison.

The remaining task-1352 work is separate: `stroke-dasharray` list
canonicalisation and percentage stroke lengths under a nested `<svg>`.
