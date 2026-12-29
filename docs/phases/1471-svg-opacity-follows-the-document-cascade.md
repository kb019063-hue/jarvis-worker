# Phase 1471: SVG opacity follows the document cascade

Roadmap: Wave 1, row 1's text list; the opacity part of
[task 1352](../tasks/1352-svg-presentation-properties-do-not-see-the-cascade.md).
Failing [finding 1471](../findings/1471-svg-opacity-did-not-follow-the-document-cascade.md).

## What was wrong

`SvgRenderer` applied `opacity`, `fill-opacity` and `stroke-opacity` from SVG
presentation attributes and inline style only. A stylesheet could not change
an SVG element's opacity, and an inline value could beat a stylesheet
`!important`. The renderer also multiplied opacity down the SVG tree before
painting, so overlapping children of a translucent group became individually
translucent and a translucent shape's fill and stroke were separately faded.
The DOM computed style did not read SVG opacity hints or recognize the two
paint-opacity properties as inherited.

## What changed

- `src/render/SvgRenderer.cpp` routes `opacity`, `fill-opacity` and
  `stroke-opacity` through the existing render-local document cascade with
  separate probes. Presentation attributes are below author declarations;
  normal inline beats a normal stylesheet, important declarations reverse
  priority, and layer rollback can restore a lower declaration or hint.
  Variables are substituted before the opacity grammar is checked; invalid
  substituted values take the property default or its inherited value.
- Number and percentage values, CSS-wide keywords, and math (including
  `sibling-index()`, `sibling-count()` and dimension quotients) work for all
  three properties. `opacity` is non-inherited; `fill-opacity` and
  `stroke-opacity` inherit. The root SVG, nested SVG, groups, shapes, text,
  referenced elements and symbols resolve through the same cascade.
- SVG opacity is applied once to an element's completed rendering, with
  source-over compositing from a reserved offscreen pixel layer. A translucent
  group no longer makes each overlapping child translucent separately, and
  fill and stroke are composed before the element opacity is applied. Text
  spans keep a layer across runs split by positioning, while sibling spans
  remain separate. The paint opacities remain separate inherited values;
  gradients and their alpha are preserved. When no layer can be reserved,
  the renderer retains the previous multiplicative fallback rather than
  exceeding the raster budget.
- `src/js/DomStyleBindings.cpp` adds the two paint opacities as inherited
  properties, validates their numbers/percentages and math, and reads SVG
  presentation hints below author declarations. Its computed style and
  `revert-layer` paths use the same opacity properties as the painter.
- `tests/suites/1471-svg-opacity-follows-the-document-cascade.cpp` checks
  rendered pixels and DOM computed style for precedence, hints, inheritance,
  CSS-wide values, layers and rollback, variables, math, group overlap, text,
  and `<use>` instances.

## How it was verified

    make -j2 all
        Build complete: build/litebird
    make -j2 suite SUITE=tests/suites/1471-svg-opacity-follows-the-document-cascade.cpp
        1 suite passed, each alone
    make -j2 test
        All 1281 engine test suites passed; 114 cross-origin checks, 0 failures

A Chromium 158 trial compared computed values on current `main` and this
branch: 48 lines, 22 mended, 0 lost. It covers precedence, hints, inheritance,
layers, rollback, variables, live style changes, percentage math, sibling math
and dimension quotients; the branch agreed with Chromium on every line.

## Still open

The remaining SVG presentation properties in task 1352 are still separate
work. This phase does not introduce a general SVG compositing/filter stack or
change other paint properties.
