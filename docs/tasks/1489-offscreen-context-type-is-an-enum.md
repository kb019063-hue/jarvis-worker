# OffscreenCanvas.getContext accepts an invalid context type

Chromium 158 throws `TypeError` for
`new OffscreenCanvas(3, 2).getContext('no-such-context')`: its argument is an
`OffscreenRenderingContextType` enum. On the Phase 1489 baseline this engine
returns null instead. The HTML canvas method's string argument is a separate
interface and must not be changed by assuming the same conversion for it.

**Done in Phase 1523** ([phase](../phases/1523-offscreen-context-type-is-an-enum.md), [finding](../findings/1523-offscreen-context-type-was-not-an-enum.md)): OffscreenCanvas now converts and validates the enum case-sensitively before context selection, including on a canvas that already has a context. Valid but unimplemented context kinds return null without taking a context. The HTML canvas string path is unchanged. The separate bitmaprenderer implementation remains tracked in the canvas interface task; WebGPU is a roadmap non-goal.

## Files

`src/js/DomHtmlBindings.cpp`, `tests/dom/1489-offscreen-context.js`.

## Described in

[Phase 1489](../phases/1489-offscreen-blob-needs-a-context.md), HTML
`OffscreenCanvas.getContext` and Web IDL enum conversion.

## Note

Ask Chromium and the engine through the same matrix before changing behavior;
`getContext` might return null for a valid but unsupported enum even though
an invalid enum throws.
