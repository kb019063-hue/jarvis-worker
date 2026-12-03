# Finding 676: compare off-canvas capture to an independent renderer

A Skia pixel comparison found that the general off-canvas shadow capture in
PR 677 head `0f0d50f` loses a distant rectangle whose large offset moves its
shadow onto the canvas. The phase notes give the command, scope, and current
result. Skia is an independent rendering engine, not a browser.
