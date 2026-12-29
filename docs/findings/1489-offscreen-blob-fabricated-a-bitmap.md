# Finding 1489: OffscreenCanvas serialization fabricated a bitmap

A fresh nonzero `OffscreenCanvas` had no rendering context, but
`convertToBlob()` manufactured a transparent bitmap and fulfilled its Promise.
Chromium 158 rejects the same request with `InvalidStateError`. A zero-sized
fresh canvas is instead an `IndexSizeError`: size precedes context state.

Phase 1489 checks for the context after size and serializes only the context's
bitmap. The four-reading browser trial mended both observed differences,
without losing either correct reading; a nine-line asynchronous comparison
also covers context creation, resizing and successful PNG encoding.
See [the phase](../phases/1489-offscreen-blob-needs-a-context.md) and
[the task](../tasks/path2d-exists-since-phase-426.md).
