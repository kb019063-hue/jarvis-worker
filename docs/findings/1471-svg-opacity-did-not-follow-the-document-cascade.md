# Finding 1471: SVG opacity did not follow the document cascade

[Task 1352](../tasks/1352-svg-presentation-properties-do-not-see-the-cascade.md)
recorded the separate SVG style path. The painter copied `opacity`,
`fill-opacity` and `stroke-opacity` from presentation attributes and inline
style only. Stylesheets were ignored; an inline value could not lose to
stylesheet `!important`; the DOM did not expose SVG hints for the properties
or mark paint opacity inherited. The renderer also multiplied opacity at each
ancestor and applied it separately to a shape's fill and stroke, changing
translucent overlapping children.

Phase 1471 carries the three declarations through the existing renderer-local
cascade, preserving SVG hints, priority and layer rollback. `opacity` is
non-inherited and a single layer per element or group; a text span keeps
its layer across runs split by positioning. `fill-opacity` and
`stroke-opacity` are inherited and remain separate from element opacity.
Computed style uses the same hints and property rules. The suite checks
stylesheet and inline precedence, inheritance, CSS-wide values, layers,
variables, math (including dimension quotients), group overlap, text and
`<use>`.

Run the rendering and DOM suite with:

    make -j2 suite SUITE=tests/suites/1471-svg-opacity-follows-the-document-cascade.cpp
        1 suite passed, each alone

Chromium 158's computed-style trial against current `main` reported 48 lines:
22 mended on this branch and 0 lost. It includes precedence, inheritance,
rollback, variables, live style changes, percentage math, sibling math and
dimension quotients.

Remaining SVG presentation properties are separate work. This finding is
fixed in [Phase 1471](../phases/1471-svg-opacity-follows-the-document-cascade.md).
