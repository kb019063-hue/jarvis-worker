# Finding 676: compare off-canvas capture to an independent renderer

A Skia pixel comparison finds that current canvas-sized capture loses
shadows from off-canvas sources (16/64 independent checks agree), and that
the general capture in PR 677 head `0f0d50f` still loses a distant rectangle
whose large offset moves its shadow onto the canvas (62/64). Phase 677 fixed
it before merging, and the resulting engine agrees on 64/64. The phase notes give the command, scope, and current results. Skia is an independent
rendering engine, not a browser. No rendering fix is claimed in this phase.
