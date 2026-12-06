# Phase 843 — Canvas filter resolves a bounded SVG URL reference

Task: Canvas `filter` exists since Phase 406. Finding 843; agent Aplomado.

## What was wrong

Canvas 2D filter functions were parsed and applied to captured drawings, but `url()` values were rejected wholesale. A context attached to a connected canvas already knows its owner element, yet the setter did not resolve an SVG filter in that element's document. Adding a general SVG filter renderer would be a much larger and less safe change than this missing seam requires.

## What changed

`url(#id)` now resolves an ID only through the connected canvas owner's `Document::get_element_by_id`. The reference remains case-sensitive. The supported SVG subset is intentionally narrow: the target must be a connected SVG-namespace `<filter>` with no attributes other than `id`, containing exactly one SVG-namespace `<feGaussianBlur>` whose only accepted attributes are a non-negative scalar `stdDeviation` and optional `in="SourceGraphic"`. The deviation is compiled into the existing `FilterType::Blur` operation, so the capture, Gaussian kernel, compositing and bounds remain the established function-filter implementation.

External, quoted or escaped URLs; detached contexts; unresolved or wrong-namespace elements; unsupported attributes, inputs, primitives, or chains all reject the entire assignment. As with any invalid filter assignment, the previous filter value and compiled list remain unchanged. Function names are normalized as before, while URL argument IDs are no longer lowercased; existing function-filter argument normalization is preserved.

## Verification

- `make suite SUITE=tests/suites/843-canvas-filter-url-reference.cpp`: **1/1 suite passed**. The suite checks actual Gaussian output, case-sensitive and document-scoped lookup, unresolved/wrong-case/unsupported references preserving the previous filter, detached-owner refusal, and continued support for a function filter.
- `make suite SUITE=tests/suites/406-canvas-filter.cpp`: **1/1 suite passed**, retaining the existing function-filter behavior.
- `make -j2 all && make -j2 test`: **834 engine suites passed**; the cross-origin Window/Location and MessageChannel suite passed **114/114** on the merged-main tree.

## What is still open

This does not implement the SVG filter-effects graph. Multi-primitive chains, `feOffset`, other primitives, `stdDeviation` pairs, filter region/unit attributes, named results, CSS URL escaping and external references remain unsupported and fail closed.
