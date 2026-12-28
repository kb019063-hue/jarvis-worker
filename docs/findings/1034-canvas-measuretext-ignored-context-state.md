# 1034. Canvas `measureText` ignored its argument and context state

Canvas 2D `measureText()` accepted a missing argument as empty text and used a
host conversion that accepted Symbols. Its snapshot also returned left/right
ink distances from the run's pen origin and kept all baseline distances and
vertical bounds at their alphabetic-baseline values, regardless of
`textAlign` or `textBaseline`.

Phase 1034 requires a DOMString argument, throws for missing input and
Symbols, and reports bounds relative to the alignment point and the active
baseline without changing `width`. It covers HTML and offscreen contexts, the
native context adapter, and the generated TextMetrics browser page. The
[phase](../phases/1034-canvas-measuretext-context-metrics.md) records the
Chromium comparison and regression results.
