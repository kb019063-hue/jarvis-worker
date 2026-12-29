# Phase 1629: Color-filtered shadows cover the clip

Phase 1583 handled a single opacity filter but left other filtered shadow draws
on the covered-pixels-only path. With an opaque red destination, an offset
green shadow, `filter = 'brightness(0%)'` and `source-in`, pixels outside the
shape and shadow stayed red here; Chromium 158 clears the clip and then
composites the filtered source against the shadow result.

This phase handles a **single pointwise alpha-preserving color filter**:
`brightness`, `contrast`, `grayscale`, `sepia`, `invert`, `hue-rotate` or
`saturate`. Filtering the source changes its RGB, not its alpha or the canvas
shadow color; the shadow is cast from that unchanged alpha, and shadow and
source are independently composited over the clip. The existing no-filter and
single-opacity paths remain intact. Spatial filters, SVG primitives and filter
chains retain their previous path.

## Verification

`WATCH_STATE=/tmp/1629-watch TRY_LOT=build/litebird tools/watch/try.sh tests/canvas/1629-filter-shadow`
compares 1,001 readings against Chromium 158. Main differed on 593; 351 mended,
zero LOST and 242 remain. It covers the five destination-reading operators and
`source-over`/`destination-out`, all seven color filter types, opacity and
spatial filter controls, shadow overlap, clipping, fractional clips, HTML and
OffscreenCanvas, partially transparent paint and global alpha, and off-canvas
sources. The remaining differences include spatial filters, fractional clip
edges and filter rounding.

The previous trial `tests/canvas/1583-filter-shadow` mends 90 of 296 differing
answers, with zero LOST over 616 readings; the 112- and 90-reading Phase 1550
trials lose none. The focused
`make -j2 suite SUITE=tests/suites/1629-color-filtered-shadow-composites.cpp`
checks 221 exact browser readings, including clipping, both canvas kinds,
transparent and off-canvas sources, and unchanged composite operators. Suites
1583, 1550, 1380, 406, 391 and 700 also pass individually.

## Still open

Spatial filters, SVG filter primitives and filter chains still use the previous
shadow path. Color-filter rounding, opacity rounding and partially covered clip
edges still differ in some cases. The separate whole-bitmap snapshot cost is
unmeasured.

The local regression run passed all 1,384 engine suites in nine serial
stretches and 114 cross-origin checks. For reproducibility, set
`LITEBIRD_SUITE_CUTS` to
`websocket_handshake_security_and_secure_transport,inner_html_of_an_xml_document_is_xml,deep_nesting_never_exhausts_the_native_stack,dom_trees_of_any_depth_can_be_walked_and_released,html_parser_void_element_with_a_slash_closes_nothing_else,svg_real_world_paths_arcs_gradients_use_clip_and_guards,text_codecs_are_installed_in_a_worker_scope,module_worker_static_graph_loading_and_refusal`
and run `LITEBIRD_SUITE_SHARD=K/9 ./build/test_suite` for K from 0 through 8,
then `./build/cross_origin_test`. Two monolithic `make test` runs failed on
different legacy worker waits after the process grew near the sandbox memory
limit; both suites passed alone. An earlier equal stretch failed in the legacy
WebSocket handshake with `std::system_error`; that suite also passed alone.
The serial cuts preserve and report those failures rather than claiming the
monolithic runs passed.

Render, HTML, JS, DOM, URL, XML and WPT conformance, tree and XML
differentials, media/WebGL (25/25, plus 209/209 demux), and serial
`make -j1 fuzz` passed. WPT reports 19,735/20,800 with no unlisted failures.
The focused suite passed with address and undefined-behavior sanitizers using
`make -j1 asan-suite 'CXX=g++ --param=ggc-min-expand=5 --param=ggc-min-heapsize=16384' SUITE=tests/suites/1629-color-filtered-shadow-composites.cpp`.
