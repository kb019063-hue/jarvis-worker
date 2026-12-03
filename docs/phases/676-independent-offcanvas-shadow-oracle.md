# Phase 676: independently check off-canvas shadows

The capture and blur implementation belongs to PR 677. This phase adds an
independent Skia pixel comparison and a focused regression suite rather than
a competing capture implementation. The oracle exercises HTML and
OffscreenCanvas, wholly and partly off-canvas rectangles, negative dimensions,
clips, source and global alpha, backgrounds, large offset cancellation,
transformed rectangles, filled and stroked paths, and images. Eight further
cases compare each engine's own blurred shadow against the same geometry on a
larger translated canvas; this avoids assuming Skia's blur kernel is identical.

Install the independent oracle with `npm install --prefix build/canvas-oracle
@napi-rs/canvas`, then run `NODE_PATH=$PWD/build/canvas-oracle/node_modules
python3 tools/conformance/verify_canvas_offscreen_shadow.py`. Skia is not a
browser. The focused suite fails on the pre-677 base because no shadow enters
from outside. At #677 head `0f0d50f`, 50/52 cases agree: the two failing cases
are the same distant rectangle with a compensating large offset, once per
canvas type. This was reported to #677; final validation is pending.
