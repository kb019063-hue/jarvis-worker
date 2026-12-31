# Finding 1700 — the percentage basis was the root's diagonal, not the viewport's

**Severity:** visible rendering and conformance. Every percentage stroke
length inside a nested `<svg>` was painted at the root viewport's scale: a
`stroke-width: 50%` inside a 40×40 viewport drew a 50.91-unit stroke where the
standard asks for 20, and a dash phase and dash list were off by the same
factor.

[Task 1352](../tasks/1352-svg-presentation-properties-do-not-see-the-cascade.md)
routed the SVG paint properties through the document cascade phase by phase,
and [finding 1521](../findings/1521-the-stroke-geometry-ignored-the-stylesheet.md)
built the percentage basis when it did `stroke-width` and `stroke-dashoffset`:
the normalised diagonal `sqrt(w² + h²) / sqrt(2)` of the viewport — and the
cascade holds **one**, the outermost `<svg>`'s. Its own comment recorded the
consequence: "a nested `<svg>`'s own diagonal is not known here (finding
1521)". Phase 1639 then routed `stroke-dasharray` through the same basis, so
the same defect reached the dash list.

SVG 2 §7.10 asks for the *current* viewport, and a nested `<svg>` that
establishes one makes it. The painter already had the machinery to answer what
that viewport is — `svg_viewport_of`, which resolves each `<svg>`'s
`width`/`height` against the enclosing viewport and replaces them with its
`viewBox` — because `width="50%"` on a child means the same thing to layout and
hit-testing. The cascade was simply built before the element being resolved
was known.

Phase 1700 gives the cascade a basis per element, `basis_for`, which walks to
the nearest enclosing `<svg>`, asks `svg_viewport_of` for its coordinate
system, and caches it per `<svg>`; the outermost `<svg>` keeps the basis the
cascade was built with, so every number Phase 1521 measured stands. The basis
is computed lazily, at the first value that is a percentage or a math
function, because a plain number or px length needs none of it and the walk is
per element.

Measured by painting, six documents and ten pixels
(`tests/suites/1700-svg-percentage-lengths-under-a-nested-svg.cpp`), one of
them the same `50%` offset written twice — as the nested basis resolves it and
as the root's — so the answer is shown to be the first and not the second. The
suite fails on the base at its first discriminating pixel and passes after.

Left open, and said in the phase: a `<use>` instance of a `<symbol>` gets its
viewport from the instance, which is not a DOM ancestor, so percentages inside
it still resolve against the `<svg>` holding the symbol.
