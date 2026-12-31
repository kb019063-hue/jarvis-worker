# Finding 1762: A discarded canvas hit a supplied path

After an iframe was removed, `isPointInPath(path, x, y)` on its retained HTML
context still evaluated a separately supplied `Path2D`. Chromium 158 returned
false. OffscreenCanvas retained the hit in both engines. The legacy bridge
also bypassed JS numeric conversion, so argument `valueOf` callbacks could
neither throw nor remove the iframe before the test.

[Phase 1762](../phases/1762-a-discarded-canvas-does-not-hit-a-supplied-path.md)
checks document lifetime after numeric conversion. A 231-reading trial mends
81, loses none and leaves 32 differences in invalid-rule and error-realm
handling. The broader retained-object work stays in the
[task](../tasks/1169-a-removed-frames-html-canvas-keeps-recording-paths.md).
