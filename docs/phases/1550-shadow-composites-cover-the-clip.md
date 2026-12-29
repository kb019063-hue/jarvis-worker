# Phase 1550: Shadow composites cover the clip

The Phase 1380 whole-clip destination-reading guard stood aside whenever a
shadow colour was set. With `source-in`, `source-out`, `destination-in` or
`destination-atop`, the unshadowed pixels kept the old destination instead of
seeing the empty source. With `copy`, the shadow itself and the old destination
could remain outside the shape.

Chromium 158 applies the shadow and source in separate compositing passes.
For the four Porter–Duff operations each pass operates across the clip, and
the second sees the first's result. On Chromium's `copy` path the shadow is
omitted and the source replaces the clip once. The implementation installs a
snapshot/empty-source guard around each applicable shadow and source replay
instead of around the capture. A visible colour with zero blur and offset has
no shadow pass, but the source is still applied over the clip. Captures with
filters are deliberately unchanged.

## Measurement

`WATCH_STATE=/tmp/1550-watch TRY_LOT=build/litebird tools/watch/try.sh tests/canvas/1550-shadow-composite`
compares 112 readings of HTML and offscreen canvases with Chromium 158. On main
79 differed; this phase mends 57, loses none, and leaves 22. The readings include
the five destination-reading operations and `source-over`/`destination-out`,
shadow/source overlap and separation, zero and off-canvas offsets, clipping,
transparent and translucent paint, destination and global alpha, blur and
filter controls. The remaining differences include blur and clip-edge rounding,
filter capture, and the pre-existing no-shadow fractional-clip case; they are
not claimed fixed.

A second trial, `tests/canvas/1550-shadow-primitives`, asks 90 questions across
fill, stroke, strokeRect, drawImage and text, whole and clipped HTML canvases,
and OffscreenCanvas. It mends 72 of 74 differences with none lost; the two
remaining `copy`/clip edge answers differ by a few colour or alpha units.

`make -j2 suite SUITE=tests/suites/1550-shadow-composite-covers-the-clip.cpp`
checks 77 exact Chromium readings, including visible and zero-offset shadows,
clip boundaries, translucent source/destination, off-canvas shapes, and
controls for operations that do not clear the clip. The Phase 1380 and Phase 391
focused suites also pass.

## Still open

Filter capture remains separate: the current filter/shadow interaction and
whole-clip behavior with active filters are not repaired here. Blur rounding and
fractional clip coverage differ from Chromium, including the pre-existing
unshadowed path. The memory and time cost of bitmap snapshots on large canvases
also remains unmeasured.

The full local run passed: `make -j2 test` (1,333 engine suites and 114
cross-origin checks), render, HTML, JavaScript, DOM, URL, XML and WPT
conformance, tree and XML differentials, media/WebGL (25/25 plus 60/60 demux),
and serial `make -j1 fuzz`. WPT reports 19,030/20,137 with no unlisted
failures. The focused suite passed under address and undefined-behavior
sanitizers with `make -j1 asan-suite 'CXX=g++ --param=ggc-min-expand=5 --param=ggc-min-heapsize=16384' SUITE=tests/suites/1550-shadow-composite-covers-the-clip.cpp`.
