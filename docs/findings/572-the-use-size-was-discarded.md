# Finding 572: the use size was discarded

A `<use width="40" height="20">` referencing a 20 by 10 SVG painted the
source at 20 by 10 although Chromium painted it at 40 by 20. The nested-SVG
painter never received the instance dimensions. Phase 572 passes those
per-axis overrides into that path. Its [phase](../phases/572-the-viewport-that-did-not-resize.md)
records the pixel differential and what remains open.
