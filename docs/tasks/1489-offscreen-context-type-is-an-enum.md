# OffscreenCanvas.getContext accepts an invalid context type

Chromium 158 throws `TypeError` for
`new OffscreenCanvas(3, 2).getContext('no-such-context')`: its argument is an
`OffscreenRenderingContextType` enum. On the Phase 1489 baseline this engine
returns null instead. The HTML canvas method's string argument is a separate
interface and must not be changed by assuming the same conversion for it.

**Still open:** implement and measure the OffscreenCanvas enum conversion,
including missing, undefined, case, object-to-string side effects, and valid
but unsupported context names. Preserve the already-selected-context rules.
The Phase 1489 trial catches and ignores the conversion error so that it can
measure `convertToBlob()` independently.

## Files

`src/js/DomHtmlBindings.cpp`, `tests/dom/1489-offscreen-context.js`.

## Described in

[Phase 1489](../phases/1489-offscreen-blob-needs-a-context.md), HTML
`OffscreenCanvas.getContext` and Web IDL enum conversion.

## Note

Ask Chromium and the engine through the same matrix before changing behavior;
`getContext` might return null for a valid but unsupported enum even though
an invalid enum throws.
