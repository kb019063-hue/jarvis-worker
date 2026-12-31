# Finding 1724: A discarded canvas kept its old current path

A path drawn before removing an iframe survived on its retained HTML canvas
context. Chromium 158 no longer reports it in stroke or fill hit-testing;
this engine did, and `closePath()` closed the stale path. OffscreenCanvas
retains its path after removal in both.

[Phase 1724](../phases/1724-a-discarded-html-canvas-forgets-its-current-path.md)
clears the current path at HTML document disposal. Its 85-reading trial mends
eight, loses none and leaves two supplied-`Path2D` readings, recorded in the
[task](../tasks/1169-a-removed-frames-html-canvas-keeps-recording-paths.md).
