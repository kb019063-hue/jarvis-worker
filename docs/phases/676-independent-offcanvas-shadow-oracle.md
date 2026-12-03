# Phase 676: independently check off-canvas shadows

The capture and blur implementation belongs to PR 677. This phase adds an
independent Skia pixel comparison and a focused in-canvas regression suite,
not a competing capture implementation. The oracle exercises HTML and
OffscreenCanvas, wholly and partly off-canvas rectangles, negative dimensions,
clips, source and global alpha, backgrounds, large offset cancellation,
transformed rectangles, filled and stroked paths, and images. Eight further
cases compare each engine's own blurred shadow against the same geometry on a
larger translated canvas; this avoids assuming Skia's blur kernel is identical.

Install the independent oracle with `npm install --prefix build/canvas-oracle
@napi-rs/canvas`, then run `NODE_PATH=$PWD/build/canvas-oracle/node_modules
python3 tools/conformance/verify_canvas_offscreen_shadow.py`. Skia is not a
browser. On this phase's base, **16/64** cases agree and the command exits 1:
the failures are the existing loss of off-canvas sources, not normalized away.
The standalone suite tests off-canvas shadows, clipping, overlapping source,
alpha, large offsets and buffer reset in both canvas types; it fails on the
pre-677 base and passes with Phase 677.

At #677 head `0f0d50f`, building its Canvas2D source and passing that executable
with `--binary`, **62/64** cases agree; the two failing cases are the same
distant rectangle with a compensating large offset, once per canvas type.
This was reported to #677 and the landing watch held that head. Phase 677
fixed the large-offset issue and merged; after merging main, **64/64** cases
agree. The oracle is a diagnostic, not a CI check that expects a broken
answer: it returns nonzero for any difference.

Validation: `make -j2 asan-suite
SUITE=tests/suites/676-offcanvas-sharp-rect-shadow.cpp` passed on the pre-merge
in-canvas suite; after merging Phase 677 the off-canvas suite also passes
normally. Before the merge, forcing the clip into the capture instead of output
made that earlier suite fail at the shadow pixel. Local `make test` passed 699 suites
and 114 cross-origin checks; tree conformance 1973/1973, JS 1153/1158, DOM
678/678, URL 1188/1188, XML 1718/1718, WPT 9570/9824 with no unlisted
failures. Differential trees, differential XML, fuzz, render conformance,
docs and numbers checks passed. Full sanitizer and deep jobs are CI's.
