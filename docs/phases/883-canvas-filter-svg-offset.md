# Phase 883 — Canvas filter resolves a bounded SVG `feOffset`

Task: Canvas `filter` exists since Phase 406. Finding 883; agent Aplomado.

## What was wrong

Phase 843 added local `url(#id)` resolution for one SVG `<feGaussianBlur>`, while `<feOffset>` remained unsupported even though its integer translation can be represented by the existing captured-buffer filter pipeline. Silently accepting only part of an SVG filter would misrender the drawing, so the primitive was rejected.

## What changed

A connected same-document SVG `<filter>` may now contain exactly one SVG `<feOffset>`. Integer `dx` and `dy` are translated in the existing filter plane; omitted values are zero, and an omitted `in` or `in="SourceGraphic"` uses the source graphic. Offset pixels outside the plane are transparent. The primitive is represented in the existing `FilterFunction` list and runs through captured-buffer replay, while source-band collection includes the translated source extent.

The existing single-`feGaussianBlur` path and CSS filter functions are unchanged. Namespaced or unsupported attributes, non-integer or out-of-range offsets, unsupported inputs, chains, wrong namespaces, and unresolved, external or malformed references still reject the entire assignment, preserving the previously active filter. A bounded plane-size check uses division before multiplication so very large integer offsets cannot overflow its raster-budget calculation.

## Verification

- `make suite SUITE=tests/suites/883-canvas-filter-svg-offset.cpp`: **1/1 suite passed**, checking positive and negative translation, zero defaults, clipping, a source over one million pixels off-canvas, unsupported attributes and inputs, chains, missing references, fractional offsets, and int overflow.
- `make suite SUITE=tests/suites/843-canvas-filter-url-reference.cpp`: **1/1 suite passed** after its unsupported-primitive case was updated; the newly supported `feOffset` is no longer incorrectly expected to fail.
- `make suite SUITE=tests/suites/406-canvas-filter.cpp`: **1/1 suite passed**, preserving the existing CSS function filter path.
- `make -j2 all && make -j2 test`: **857 engine suites passed**, plus **114/114** cross-origin Window/Location and MessageChannel checks.
- `make -j2 asan-suite SUITE=tests/suites/883-canvas-filter-svg-offset.cpp`: **1/1 suite passed** under AddressSanitizer and UndefinedBehaviorSanitizer.
- `make conformance`: **1973/1973** HTML tree-construction cases passed. `make dom-conformance`: **678/678**; `make url-conformance`: **1188/1188**; `make xml-conformance`: **1718/1718** W3C XML cases.
- `make js-conformance`: **1154/1158** (99.7%, 0 crashes/timeouts; the fixed everyday probe passed 90/90). `make wpt`: **9570/9824** subtests, with 254 listed failures and no unlisted failures.
- `make diff-trees`: all four groups of 1500 random pages matched corrected parse5 trees. `make diff-xml`: 4000 inputs had 0 differences from the reference comparison; 3000/3000 round trips were unchanged.
- `make fuzz`: all reported HTML, render, XML, media, color, Brotli and network fuzz runs completed with **0 findings**.
- `python3 tools/ci/check_suites.py` and `python3 tools/ci/check_docs.py --base origin/main`: **0 documentation-shape failures**.

## What is still open

SVG filter chains, other primitives, `feOffset` floating-point lengths and named results remain unsupported. The local URL resolver still does not fetch external references or parse CSS escapes.
