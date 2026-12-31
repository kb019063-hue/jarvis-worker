# Phase 1762: A discarded canvas does not hit a supplied path

Phase 1724 cleared an HTML canvas's current path when its document was
discarded. The legacy `isPointInPath(path, x, y)` closure still evaluated a
separate `Path2D`: Chromium 158 returned false after removal while this engine
returned true. Offscreen contexts retained their ability to hit the path.

The native context now remembers HTML-document disposal independently of
bitmap reset or resize. The explicit-`Path2D` bridge converts x and y in
order through the JS numeric conversion, then checks that lifetime before
hit-testing. Thus a `valueOf` may discard the frame or throw before the
result is decided. Contexts already in a discarded HTML document are marked
at association; moving a canvas out before disposal retains it, and adopting
it afterwards or resizing does not revive it. This change does not migrate
the legacy method to the context prototypes or claim general canvas lifetime
support.

## Verification

With a baseline in `$WATCH_STATE/pm/litebird` and this build in `TRY_LOT`,
`tools/watch/try.sh tests/canvas/1762-discarded-path2d` compares 231
readings with Chromium 158: 113 differed on baseline, 81 mended, none LOST,
and 32 remain. It checks both canvas kinds, kept/removed/adopted contexts,
saved/direct calls, transformed geometry, fill rules, outside/nonfinite
points, numeric conversion order and throws, removal during conversion and
resize after removal. The remaining 32 are invalid fill-rule handling and
the error realm of a Symbol conversion; they are not claimed fixed.

The previous `tests/canvas/1724-retained-path-boundaries` trial now mends its
two remaining answers, zero LOST; the Phase 1318 roundRect, Phase 1401 reset
and Phase 1154 boundary trials lose none. `NODE_PATH="$PWD/build/reference/node_modules" LD_LIBRARY_PATH="$PWD/build/reference/lib/lib" node tests/canvas/1762-navigation.cjs`
checks Chromium's pre/post-navigation answers: HTML `true,false`, offscreen
`true,true`. `make suite SUITE=tests/suites/1762-discarded-path2d-hit-test.cpp`
pins 199 matching trial readings, plus removal and GC during conversion and
native navigation/GC checks. Suites 1724, 1318, 1169, 426, 443, 499, 941
and 1401 pass individually.

`PYTHONPATH=build/python python3 tests/canvas/check_1318.py --main /tmp/1762-watch/pm/litebird --candidate build/litebird`
passes the historical lifecycle/geometry controls with no LOST, including
17 removed-frame, 269 coordinate and 113 lifetime readings, and seven
480,000-pixel pages with no pixel changed. Pillow is needed in `build/python`;
`tools/watch/chrome.sh` installs Chromium.

## Still open

Invalid fill rules, the error realm, shared-prototype/receiver semantics,
current-path argument conversion, other Path2D APIs and other retained-object
operations remain open. The lifetime flag here guards only explicit-Path2D
hit-testing; it is not a general canvas context-loss implementation.

All 1,455 engine suites passed in eleven serial stretches with
`LITEBIRD_SUITE_SHARD=K/11` for K = 0 through 10 and
`LITEBIRD_SUITE_CUTS=service_workers_update_their_scripts,both_contexts_set_text_align_baseline,websocket_handshake_security_and_secure_transport,inner_html_of_an_xml_document_is_xml,deep_nesting_never_exhausts_the_native_stack,dom_trees_of_any_depth_can_be_walked_and_released,html_parser_void_element_with_a_slash_closes_nothing_else,svg_real_world_paths_arcs_gradients_use_clip_and_guards,text_codecs_are_installed_in_a_worker_scope,module_worker_static_graph_loading_and_refusal`,
plus 114 `build/cross_origin_test` checks. Render, HTML, JS, DOM, URL, XML
and WPT conformance, tree and XML differentials, media/WebGL (25/25 and
539/539 demux), and serial `make -j1 fuzz` passed. WPT reports 20,315/20,837
with no unlisted failures. The focused suite passed under address and
undefined-behavior sanitizers with `make -j1 asan-suite
'CXX=g++ --param=ggc-min-expand=5 --param=ggc-min-heapsize=16384'
SUITE=tests/suites/1762-discarded-path2d-hit-test.cpp`.
