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
The standalone suite tests in-canvas source, output clipping, overlap and
alpha in both canvas types and passes on the base.

At #677 head `0f0d50f`, building its Canvas2D source and passing that executable
with `--binary`, **62/64** cases agree; the two failing cases are the same
distant rectangle with a compensating large offset, once per canvas type.
This was reported to #677 and the landing watch held that head. No claim is
made that #677 has been fixed or merged. The oracle is a diagnostic, not a CI
check that expects a broken answer: it returns nonzero for any difference.
