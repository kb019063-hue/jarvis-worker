# Phase 1724: A discarded HTML canvas forgets its current path

An HTML canvas retained from an iframe kept its *existing* current path after
that iframe's document was discarded. Chromium 158 returns false when the old
path is tested; here a saved or borrowed `closePath()` could even close it.
Phase 1318 already stopped subsequent coordinate operations from recording
on a discarded HTML context, but did not discard the path built earlier.

At the existing document-disposal notification, the native context's current
path is cleared along with the already-reset drawing fields. The existing weak
lifetime registry keeps its ownership behavior: a canvas adopted before
its original document is discarded remains live, and one adopted afterwards
does not recover its old path. Offscreen contexts are independent of document
disposal. This is not a general repair of retained canvas operations.

## Verification

With a baseline in `$WATCH_STATE/pm/litebird` and this build in `TRY_LOT`,
`tools/watch/try.sh tests/canvas/1724-retained-path-boundaries` compares 85
readings against Chromium 158: main differed on 10, eight mended, none LOST,
and two remain. It checks `beginPath` and `closePath` descriptors, brands,
saved and borrowed methods, attached and removed HTML and offscreen contexts,
adoption before/after disposal, path fill and stroke hit-testing, and restore.
The remaining two are `isPointInPath` using a separately supplied `Path2D`
on a discarded HTML context: Chromium answers false, this engine true.
They are not fixed or hidden by clearing the current path.

`NODE_PATH="$PWD/build/reference/node_modules" LD_LIBRARY_PATH="$PWD/build/reference/lib/lib" node tests/canvas/1724-navigation.cjs`
confirms the browser's pre/post-navigation path readings: HTML `true,false`,
offscreen `true,true`. `make suite SUITE=tests/suites/1724-retained-canvas-current-path.cpp`
pins 83 matching trial readings and checks native retained contexts after
navigation and collection. Suites 1169, 1251, 1258, 1272, 1282, 1300 and
1318 pass individually.

`PYTHONPATH=build/python python3 tests/canvas/check_1318.py --main /tmp/1724-watch/pm/litebird --candidate build/litebird`
passes the prior lifetime and geometry controls with zero LOST (including
17 removed-frame, 269 coordinate and 113 lifetime readings), plus seven
480,000-pixel controls with no pixel changed and zero LOST. Pillow is needed
in `build/python`; Chromium is installed by `tools/watch/chrome.sh`.

## Still open

Explicit `Path2D` hit-testing after HTML document disposal, other retained
path operations and other retained-object lifetime defects remain open; the
change does not claim to fix them.

All 1,432 engine suites passed in eleven serial stretches with
`LITEBIRD_SUITE_SHARD=K/11` for K = 0 through 10 and
`LITEBIRD_SUITE_CUTS=service_workers_update_their_scripts,both_contexts_set_text_align_baseline,websocket_handshake_security_and_secure_transport,inner_html_of_an_xml_document_is_xml,deep_nesting_never_exhausts_the_native_stack,dom_trees_of_any_depth_can_be_walked_and_released,html_parser_void_element_with_a_slash_closes_nothing_else,svg_real_world_paths_arcs_gradients_use_clip_and_guards,text_codecs_are_installed_in_a_worker_scope,module_worker_static_graph_loading_and_refusal`,
plus 114 `build/cross_origin_test` checks. Render, HTML, JS, DOM, URL, XML
and WPT conformance, tree and XML differentials, media/WebGL (25/25 and
539/539 demux) and serial `make -j1 fuzz` passed. WPT reports 19,863/20,837
with no unlisted failures. The focused suite passed under address and
undefined-behavior sanitizers with `make -j1 asan-suite
'CXX=g++ --param=ggc-min-expand=5 --param=ggc-min-heapsize=16384'
SUITE=tests/suites/1724-retained-canvas-current-path.cpp`.
