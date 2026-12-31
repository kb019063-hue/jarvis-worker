# Phase 1654: Chained color-filtered shadows cover the clip

Phase 1629 applies shadow and source as separate clip-wide operations for one
alpha-preserving color filter. Two such filters fell back to the old path:
`brightness(0%) invert(100%)` with `copy`, a green canvas shadow and a blue
rectangle left the destination red outside the source; Chromium clears the
clip and draws the white source.

`replay_captured` now recognizes a nonempty chain consisting entirely of
`brightness`, `contrast`, `grayscale`, `sepia`, `invert`, `hue-rotate` and
`saturate`. Every function preserves the source alpha, so the original captured
silhouette still casts the shadow. The existing independent shadow and source
composition passes can therefore each read the result of the previous pass.
Any chain containing opacity, a spatial filter or an SVG primitive remains on
its previous path; a single opacity filter keeps its existing handling.

## Verification

`WATCH_STATE=/tmp/1654-watch TRY_LOT=build/litebird tools/watch/try.sh tests/canvas/1654-chain-shadow`
compares 1,078 readings with Chromium 158. On the baseline 713 differed; the
change mends 345, loses no matches and leaves 368 differences. It tests two and
three color functions, order-sensitive chains, five destination-reading and two
other operators, overlap, clip and fractional clip, both canvas types,
partially transparent source and global alpha, off-canvas sources, and opacity,
spatial, single-filter and no-filter controls. Remaining differences include
spatial/opacity chains, fractional clip edges and color rounding.

`tools/watch/try.sh tests/canvas/1654-chain-primitives` under the same baseline
and lot compares 90 further readings of fill, stroke, strokeRect, drawImage and
text: 65 mended, zero LOST and 13 left. Text rasterization and clipped image
edges differ independently. The Phase 1629, 1583 and both 1550 browser trials
all lose zero matches. `make suite SUITE=tests/suites/1654-chained-color-filtered-shadow.cpp`
passes 495 exact Chromium readings, including all 345 newly matching answers
and 150 unchanged controls. The 1629, 1583, 1550 and 1380 suites also pass.

## Still open

Chains with opacity, SVG primitives or spatial filters, color and opacity
rounding, partially covered clip edges and snapshot cost remain open. This
change does not claim to address the differences left by the trials.

All 1,404 engine suites passed in nine serial stretches (using
`LITEBIRD_SUITE_SHARD=K/9`, K = 0 through 8, and
`LITEBIRD_SUITE_CUTS=websocket_handshake_security_and_secure_transport,inner_html_of_an_xml_document_is_xml,deep_nesting_never_exhausts_the_native_stack,dom_trees_of_any_depth_can_be_walked_and_released,html_parser_void_element_with_a_slash_closes_nothing_else,svg_real_world_paths_arcs_gradients_use_clip_and_guards,text_codecs_are_installed_in_a_worker_scope,module_worker_static_graph_loading_and_refusal`),
plus 114 `build/cross_origin_test` checks. Render, HTML, JS, DOM, URL, XML
and WPT conformance, tree and XML differentials, media/WebGL (25/25 and
209/209 demux) and serial `make -j1 fuzz` passed. WPT reports
19,828/20,800 with no unlisted failures. The focused suite passed under
address and undefined-behavior sanitizers using `make -j1 asan-suite
'CXX=g++ --param=ggc-min-expand=5 --param=ggc-min-heapsize=16384'
SUITE=tests/suites/1654-chained-color-filtered-shadow.cpp`.
