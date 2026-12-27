# Phase 1472: Canvas serialization falls back to PNG

Canvas serialization rejected an unrecognized or unsupported requested type,
although HTML's serialization algorithm falls back to PNG. `toDataURL` gave
`data:,`, `toBlob` gave null, and `OffscreenCanvas.convertToBlob` rejected.
Even `image/png` with a parameter was serialized with the parameter in the
result, unlike the browser.

All three doors now encode PNG, the only encoder available here, whenever no
other encoder is available. Argument string conversion still runs; the HTML
canvas origin-clean check and the existing failure paths for empty or over-budget
bitmaps and genuine encoding failure are unchanged. The old regression suites
which expected rejection now check the fallback, including both worker kinds.
The independent render-conformance oracle checks that unsupported requests equal
the same decoded PNG; zero dimensions still require `data:,`.

## Verification

`WATCH_STATE=/tmp/1472-watch TRY_LOT=build/litebird tools/watch/try.sh tests/dom/1472-canvas-encoding`,
with a baseline binary in `/tmp/1472-watch/pm/litebird`, compares 23 readings
against Chromium 158: 14 mended, 0 lost, 0 left. The independent page covers
unknown, malformed, empty, case-varied, parameterized and default types, an
empty bitmap, and equality of the returned PNG data URLs.

`make -j2 suite SUITE=tests/suites/1472-canvas-encoding-fallback.cpp` passes:
it checks decoded PNG pixel values, data URLs and blobs, asynchronous callbacks,
OffscreenCanvas promises, PNG signatures, zero dimensions with a context, and
conversion side effects. Chromium 158 also returned PNG blobs and signatures
for four unsupported or parameterized types in both Blob doors. The pre-existing Blob, worker, origin-clean and zero-size suites remain
part of `make test`.

## Still open

JPEG and WebP encoders and quality handling are not implemented: requesting
those formats falls back to PNG here, whereas browsers can encode them. Cached
Path2D flattening also remains open. Chromium rejects `convertToBlob` without a
rendering context with `InvalidStateError`; this pre-existing discrepancy is
not repaired here.

The full local verification passed: `make -j2 test` (1,268 engine suites and
114 cross-origin checks); `make -j2 conformance js-conformance dom-conformance
url-conformance xml-conformance wpt diff-trees diff-xml` (run one target at a
time); and `make -j1 fuzz`. The WPT run was 11,513/11,770 with no unlisted
failures. `make -j2 render-conformance` passed 94/94 and 41/41 reftest pages,
plus 45,016/45,016 canvas checks after updating the fallback oracle. The targeted sanitizer suite passed with
`make -j1 asan-suite 'CXX=g++ --param=ggc-min-expand=5 --param=ggc-min-heapsize=16384' SUITE=tests/suites/1472-canvas-encoding-fallback.cpp`.
The compiler garbage-collection parameters kept the test runner build within
this sandbox's memory limit; they do not alter the tested program.
