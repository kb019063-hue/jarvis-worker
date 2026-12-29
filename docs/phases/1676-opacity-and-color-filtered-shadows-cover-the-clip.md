# Phase 1676: Opacity and color-filtered shadows cover the clip

Phase 1654 covers chains of alpha-preserving color filters and a shadow. A
chain combining `opacity()` with those filters fell back to the old
covered-pixels-only composition: with `opacity(0%) invert(100%)`, `copy` and
a canvas shadow on a red destination, Chromium clears the clip, but this
engine left red and even drew the unfiltered shadow.

`replay_captured` now recognizes a nonempty chain with at most one opacity
and otherwise exclusively `brightness`, `contrast`, `grayscale`, `sepia`,
`invert`, `hue-rotate` or `saturate`. The color functions preserve captured
alpha, while the opacity scales that alpha for the shadow, including source
pixels outside the canvas. The existing shadow and source passes then
composite separately over the clip. Chains containing multiple opacities,
spatial filters or SVG primitives stay on their previous path.

## Verification

With a baseline in `$WATCH_STATE/pm/litebird` and this build in `TRY_LOT`,
`tools/watch/try.sh tests/canvas/1676-opacity-chain` compares 924 readings
with Chromium 158: 691 differed on baseline, 317 mended, zero LOST and 374
remain. It varies opacity and filter order, compositing operator, overlap,
clipping, both canvas types, off-canvas source, source/global alpha, and
multiple-opacity, spatial, single-filter and no-filter controls. Remaining
differences include opacity/color rounding and fractional clip edges.

`tools/watch/try.sh tests/canvas/1676-opacity-primitives` compares 90 more
readings across fill, stroke, strokeRect, drawImage and text: 30 mended,
zero LOST and 60 remain. The 1654 chain trial mends 74 more with zero LOST;
its primitive trial and the 1629, 1583 and both 1550 trials lose no matches.
`make suite SUITE=tests/suites/1676-opacity-color-chain-shadow.cpp` passes
467 exact Chromium readings, including every newly matching answer in the
main trial and 150 unchanged controls. The 1654, 1629, 1583, 1550 and 1380
suites also pass.

## Still open

Chains with multiple opacities, spatial filters or SVG primitives, color and
opacity rounding, partially covered clip edges and snapshot cost remain open.
The trial's remaining differences are not claimed as fixed.

All 1,422 engine suites passed in eleven serial stretches with
`LITEBIRD_SUITE_SHARD=K/11` for K = 0 through 10 and
`LITEBIRD_SUITE_CUTS=service_workers_update_their_scripts,both_contexts_set_text_align_baseline,websocket_handshake_security_and_secure_transport,inner_html_of_an_xml_document_is_xml,deep_nesting_never_exhausts_the_native_stack,dom_trees_of_any_depth_can_be_walked_and_released,html_parser_void_element_with_a_slash_closes_nothing_else,svg_real_world_paths_arcs_gradients_use_clip_and_guards,text_codecs_are_installed_in_a_worker_scope,module_worker_static_graph_loading_and_refusal`,
plus 114 `build/cross_origin_test` checks. An earlier 0/9 stretch failed
`service_workers_update_their_scripts` on `cc=1`; the same suite passed
alone and in the single-suite stretch. The first failure remains reported,
not counted as a pass.

Render, HTML, JS, DOM, URL, XML and WPT conformance, tree and XML
differentials, media/WebGL (25/25 and 271/271 demux) and serial `make -j1
fuzz` passed. WPT reports 19,863/20,837 with no unlisted failures. The focused
suite passed under address and undefined-behavior sanitizers with `make -j1
asan-suite 'CXX=g++ --param=ggc-min-expand=5 --param=ggc-min-heapsize=16384'
SUITE=tests/suites/1676-opacity-color-chain-shadow.cpp`.
