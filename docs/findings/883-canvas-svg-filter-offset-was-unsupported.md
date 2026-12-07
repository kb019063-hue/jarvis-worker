# Finding 883 — Canvas SVG URL filters rejected `feOffset`

Status: **resolved for a bounded single-primitive `feOffset` subset** by Phase 883, `docs/phases/883-canvas-filter-svg-offset.md`.

## The finding

Phase 843 made Canvas `filter: url(#id)` resolve a connected same-document SVG `<filter>` containing one `<feGaussianBlur>`. A filter containing one `<feOffset>` was still rejected, even when its integer translation and `SourceGraphic` input could use the existing capture-and-replay path.

## Why it mattered

Pages using the elementary SVG offset primitive could not use the newly available local URL-reference path. Accepting an unimplemented primitive partially or ignoring unsupported inputs would instead create a misleading, incorrectly rendered result.

## The fix

The bounded resolver now accepts one connected SVG `<feOffset>` with integer `dx`/`dy`, omitted values defaulting to zero, and only the default input or `in="SourceGraphic"`. The image-filter operation translates the captured pixels and treats samples beyond the bounded raster plane as transparent. Unsupported attributes, inputs, number forms, chains and references still fail closed without replacing the active filter. The existing Gaussian-blur and CSS function pipelines remain intact.

## What remains

SVG filter graphs, chains, other primitives, floating-point offset lengths, named results and external URLs remain unsupported.
