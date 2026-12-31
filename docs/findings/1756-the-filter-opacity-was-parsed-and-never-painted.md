# Finding 1756 — The `filter: opacity()` was parsed and never painted

- **Phase:** [1756 — `filter: opacity()` paints its box](../phases/1756-filter-opacity-paints-its-box.md)
- **Task:** [`scale`, `clip-path`, `filter` and `mask` change nothing in the picture](../tasks/1123-scale-clip-path-filter-and-mask-change-nothing-in-the-picture.md)
- **Date:** 2026-12-31

## Root cause

The task's table (AGENTS.md row 938) names `filter: opacity(0)` as a rule that
should change nothing in the picture: Chromium 158 paints 960 pixels of a
960-pixel box under it, and this engine painted all of them.

The declaration was not dropped at parse time. `StyleResolver::parse_css_filters`
(`src/css/StyleResolver.cpp`) built a `FilterFunction{FilterType::Opacity,
amount}` for the number and percentage forms and stored it in
`ComputedStyle::filters`. Nothing in the paint path ever read that vector:
`src/render/PaintCommand.cpp`'s `paint_atom` pushed a group opacity for the
`opacity` *property* only, and `grep` for `filters` across `src/render/` finds
Canvas2D and the SVG image-filter path — the box painter is not among them.
So the value was computed and stored, and then the painter walked past it.

## Resolution

Phase 1756 adds the missing read. `filter_opacity()` composes the `opacity()`
functions of the list into one group opacity (CSS Filter Effects 1 section
1.1), `paint_atom` pushes it multiplied by the `opacity` property as the
box's group opacity, and `paint_role` treats a filter group below full opacity
as a stacking context, as the property does. A new pixel suite
(`tests/suites/1756-filter-opacity-paints-its-box.cpp`) pins the five
arrangements — zero, number and percentage amounts, a list of two functions,
composition with the property, descendants in one composite, and paint order
against a positioned sibling — against the engine's own `opacity` property as
the oracle, and was red on base at its first assertion before the change.
