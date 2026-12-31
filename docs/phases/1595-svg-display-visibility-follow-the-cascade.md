# Phase 1595: SVG display and visibility follow the document cascade

Roadmap: Wave 1, row 1; the remaining `display` and `visibility` part of
[task 1352](../tasks/1352-svg-presentation-properties-do-not-see-the-cascade.md)
(row 152). Failing
[finding 1595](../findings/1595-svg-display-visibility-ignored-the-stylesheet.md).

## What was wrong

`resolve_element_style` applied SVG `display` and `visibility` from presentation
attributes and the inline `style` attribute only. A stylesheet rule therefore
could not hide an SVG element or change its inherited visibility. The DOM
computed-style reader had the same gap: its SVG presentation-hint list contained
the text spacing and opacity properties, but not these two, so an attribute-only
hint was not exposed by `getComputedStyle` either.

The two properties need different subtree behavior. `display` is not inherited;
`display:none` removes an element and its subtree, while `visibility` inherits
and a descendant can explicitly make itself visible again. The root SVG and the
special `<use>`/`<symbol>` instance path had to use the same resolved values as
ordinary shapes rather than retaining their old attribute-only path.

## What changed

- `src/render/SvgRenderer.cpp` admits `display` and `visibility` to the existing
  render-local document cascade. They receive probe, computed-value and
  per-layer bucket custom properties, are validated with the shared CSS keyword
  grammar, and are included in both `all:` expansions and the temporary inline
  declaration guard. Presentation attributes remain below author declarations;
  normal inline precedence, `!important`, variables, CSS-wide keywords and
  `revert-layer` use the same resolver as the earlier SVG paint phases.
- `resolve_paints` resolves `display` with the initial value as its non-inherited
  fallback and `visibility` with the parent's computed value as its inherited
  fallback. The painter prunes a resolved `display:none` subtree and applies the
  resolved visibility to shapes and text. Root SVG and nested SVG use that style;
  a referenced `<symbol>` now also honors its own `display:none` before its
  children are instantiated. A `<use>` host's visibility is inherited by the
  referenced tree, while the referenced element can override it.
- `src/js/DomStyleBindings.cpp` adds both properties to the SVG presentation
  hint list and to the hint-aware `revert-layer` rollback. Their attributes now
  participate in the script-facing cascade with the same precedence and grammar
  as the painter, and invalid hints do not replace a valid fallback.
- `tests/suites/1595-svg-display-visibility-follow-the-cascade.cpp` covers pixel
  output and computed style for stylesheet/inline/important precedence,
  inheritance, invalid values, variables, CSS-wide keywords, layers and
  rollback, the temporary inline guard, root SVG, ordinary `<use>` targets and
  `<symbol>` instances.

## Evidence

- `make -j2 suite SUITE=tests/suites/1595-svg-display-visibility-follow-the-cascade.cpp`
  — **1 suite passed, each alone**.
- The related suites 943, 1352, 1366, 1428, 1431, 1471 and 1521 each passed
  when run separately.
- `make -j1 test` — **all 1,364 engine test suites passed successfully**;
  **114 cross-origin checks, 0 failures**.
- Both modified C++ translation units pass `g++ -std=c++20 -O0 -Wall -Wextra
  -Iinclude -fsyntax-only`; `git diff --check` passes.

No reference browser was available in this sandbox, so this phase does not
claim a Chromium differential run. The committed regression coverage is the
pixel and computed-style suite above.

## Still open

This phase does not change the other clauses of task 1352. In particular,
`stroke-dasharray` still needs list canonicalisation, and percentage stroke
lengths under a nested `<svg>` still need the nested viewport's own basis. The
landed spacing, font-size, fill/stroke, opacity and stroke-geometry phases are
not repeated here.
