# Finding 1639 — SVG `stroke-dasharray` did not follow the document cascade

**Severity:** conformance and visible rendering. An SVG stylesheet could not
change a dash pattern that was supplied as a presentation attribute, and the
computed-style reader could disagree with the painter.

[Task 1352](../tasks/1352-svg-presentation-properties-do-not-see-the-cascade.md)
had already routed the other SVG paint properties through the document
cascade. `stroke-dasharray` was still handled by the attribute/inline path in
`SvgRenderer.cpp`, and its old scalar list handling did not implement the
property's comma/whitespace list grammar or expose a computed list to script.

Phase 1639 moves the property into the renderer's existing probe cascade and
adds the corresponding SVG hints and computed-list handling in
`DomStyleBindings.cpp`. Presentation attributes remain lower-priority hints;
inheritance, variables, comments, `all:` and layer rollback use the same
cascade rules as the other paint properties. Numbers and absolute lengths
compute to px, percentages remain percentages in computed style and resolve
against the root SVG viewport's normalized diagonal for painting.

The grammar distinguishes a negative top-level literal, which invalidates the
list, from negative terms in a valid math function. The latter are evaluated
under the property's non-negative range: pure results clamp to zero, while a
mixed length/percentage calculation can remain symbolic in computed style and
clamp its used value for painting. A single all-zero list renders solid rather
than falling back to an earlier dash pattern.

The focused suite
`tests/suites/1639-svg-stroke-dasharray-follows-the-cascade.cpp` passes, as do
the related SVG suites 1366, 1428, 1431, 1471, 1521 and 1595. The aggregate
unit run did not complete because of unrelated, order-dependent WebSocket
failures; each named WebSocket suite passed alone, so no full-suite green is
claimed. No reference-browser differential was available.

The remaining task-1352 work is percentage stroke lengths under a nested
`<svg>`, which still need that nested viewport's own basis.
