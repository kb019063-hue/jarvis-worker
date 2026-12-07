# Finding 843 — Canvas `filter` did not resolve SVG URL references

Status: **resolved for a bounded single-Gaussian-blur SVG subset** by Phase 843, `docs/phases/843-canvas-filter-url-references.md`.

## The finding

`CanvasRenderingContext2D.filter` already supported the CSS filter functions through a whole-value parser and captured-buffer replay, but rejected `url()` references. A Canvas context associated with a connected canvas element had no route from the URL fragment to a same-document SVG `<filter>`.

## Why it mattered

Pages could not use even the small SVG filter case that maps directly to an existing Canvas operation. A broad implementation without an SVG filter graph would risk silently misrendering effects it did not understand, and a global ID lookup could resolve an unrelated document's element.

## The fix

Phase 843 resolves only a local `url(#id)` against the connected owner element's own document. It accepts exactly one SVG `<feGaussianBlur>` in an SVG `<filter>`, compiles the scalar standard deviation to the existing Gaussian blur operation, and preserves the existing capture/replay path. Unsupported, unresolved, malformed, detached, or wrong-namespace references are rejected as whole values, leaving the previous Canvas filter in place. URL fragment case is preserved; existing function filters remain unchanged.

## What remains

Other SVG filter primitives and graph features remain unimplemented. See the Phase 843 boundary for the unsupported cases.
