# Phase 1792: `isPointInPath` validates its fill rule

`isPointInPath` ignored unrecognised fill rules and objects convertible to a
rule; a retained HTML context even skipped rule conversion altogether after
its document was discarded. Both the explicit `Path2D` and current-path
overloads now convert coordinates in order, convert the optional rule with
JavaScript ToString, and accept only `nonzero` and `evenodd`. Omitted or
`undefined` rules default to `nonzero`. An invalid value throws `TypeError`;
a conversion callback's exception propagates. Rule conversion happens before
checking document disposal and before non-finite geometry is discarded.
`fill` and `clip` are unchanged.

## Independent check

`WATCH_STATE=/tmp/1792-watch TRY_LOT=build/litebird bash tools/watch/try.sh tests/canvas/1792-hit-test-fill-rule`
compared Chromium 158, the saved main binary in `/tmp/1792-watch/pm/litebird`,
and this build: 145 readings, 104 mended, zero LOST, none still different.
The trial covers HTML and offscreen contexts, live and discarded frames,
both overloads, valid/invalid/boxed/object/Symbol rules, thrown conversions,
conversion order, non-finite coordinates and removal inside a rule callback.
`make suite SUITE=tests/suites/1792-hit-test-fill-rule.cpp` pins the answers.

The earlier Phase 1762 trial mends its 16 invalid-rule readings with zero
LOST, leaving 16 error-realm differences. Phase 1724's 85, Phase 1154's 143,
and Phase 1401's 78 readings have zero losses; Phase 1318 retains its three
known differences among 308 readings, zero LOST. Suites 1762, 1724, 1318,
1169, 426, 443, 499, 941 and 1401 pass individually.

`PYTHONPATH=build/python python3 tests/canvas/check_1318.py --main /tmp/1792-watch/pm/litebird --candidate build/litebird`
passes the historical controls with no LOST, including 17 removed-frame,
269 coordinate and 113 lifetime readings and seven 480,000-pixel pages with
no changed pixels (Pillow is installed in `build/python`).

All 1,482 engine suites passed in eleven serial stretches using
`LITEBIRD_SUITE_SHARD=K/11` for K = 0 through 10 with
`LITEBIRD_SUITE_CUTS=service_workers_update_their_scripts,both_contexts_set_text_align_baseline,websocket_handshake_security_and_secure_transport,inner_html_of_an_xml_document_is_xml,deep_nesting_never_exhausts_the_native_stack,dom_trees_of_any_depth_can_be_walked_and_released,html_parser_void_element_with_a_slash_closes_nothing_else,svg_real_world_paths_arcs_gradients_use_clip_and_guards,text_codecs_are_installed_in_a_worker_scope,module_worker_static_graph_loading_and_refusal`.
Cross-origin passed 114 checks. Render, general, JS, DOM, URL and XML
conformance, WPT, tree/XML differentials, media/WebGL (38/38 and 548/548
demux), and serial `make -j1 fuzz` passed. WPT reports 20,326/20,856
with zero unlisted failures. `diff-xml` initially needed `lxml`; it passed
after installing that dependency in `build/python`. The focused suite also
passed address/undefined-behavior sanitizers with `make -j1 asan-suite
'CXX=g++ --param=ggc-min-expand=5 --param=ggc-min-heapsize=16384'
SUITE=tests/suites/1792-hit-test-fill-rule.cpp`.

## Still open

Conversion-generated error realms, missing required arguments,
shared-prototype/receiver semantics, other canvas APIs' fill-rule validation,
and other retained-object behavior are not repaired by this change.
