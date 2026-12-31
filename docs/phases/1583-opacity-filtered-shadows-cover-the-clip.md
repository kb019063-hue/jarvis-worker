# Phase 1583: Opacity-filtered shadows cover the clip

Phase 1550 left filters and shadows together outside its clip-wide compositor.
For example, with a green offset shadow and `filter = 'opacity(0%)'`, a
`copy` draw left the green shadow and the old red background where Chromium
158 clears the clip. Even under `source-over` the invisible filtered source
still cast a visible shadow here.

This phase handles the bounded case of **one `opacity()` filter**. The filtered
source plane is prepared first; the same opacity is applied to captured source
alpha, including off-canvas source pixels, before casting the shadow. Its
shadow and source replay independently use the existing clip-wide destination
snapshot guards. The no-filter `copy` special case is retained; with an opacity
filter the passes remain distinct, including at partial clips. Other filters and
chains keep their previous implementation.

## Verification

`WATCH_STATE=/tmp/1583-watch TRY_LOT=build/litebird tools/watch/try.sh tests/canvas/1583-filter-shadow`
compares 616 readings against Chromium 158. Main differed on 441; 145 mended,
zero LOST and 296 remain. It covers the five destination-reading operators and
`source-over`/`destination-out`, `opacity(0%)`, `opacity(50%)` and
`opacity(100%)`, other filters, overlap, zero offset, clipping, fractional
clips, HTML and OffscreenCanvas, partially transparent paint and global alpha,
and sources outside both canvas edges. Remaining differences include opacity
rounding, fractional clip edges, and other filters/chains; they are not claimed
fixed.

The Phase 1550 trials were run against the same main and candidate binaries:
`1550-shadow-composite` mends 2 with zero LOST across 112 readings, and
`1550-shadow-primitives` loses none of 90. The focused
`make -j2 suite SUITE=tests/suites/1583-opacity-filtered-shadow-composites.cpp`
checks 178 exact Chromium answers, including both canvas kinds, clipped draws,
transparent and off-canvas sources, and non-destination-reading controls.
Suites 1550, 1380, 406, 391 and 700 also pass individually.

## Still open

Filter chains and filters other than a single opacity function still use the
previous shadow path, including neighbor-reading blur, drop-shadow and SVG
filters. Opacity and partially covered clip rounding still differ in some
cases. The separate whole-bitmap snapshot cost is unmeasured.

The full local run passed `make -j2 test` (1,350 engine suites, 114
cross-origin checks), render, HTML, JavaScript, DOM, URL, XML and WPT
conformance, tree and XML differentials, media/WebGL (25/25 and 146/146 demux),
and serial `make -j1 fuzz`. WPT reported 19,685/20,800 with no unlisted
failures. The focused suite passed under address and undefined-behavior
sanitizers with `make -j1 asan-suite 'CXX=g++ --param=ggc-min-expand=5 --param=ggc-min-heapsize=16384' SUITE=tests/suites/1583-opacity-filtered-shadow-composites.cpp`.
