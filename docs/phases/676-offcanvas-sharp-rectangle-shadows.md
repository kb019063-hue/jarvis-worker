# Phase 676: a sharp rectangle can cast a shadow into the canvas

The capture clipped source pixels at the canvas boundary before translating
shadow alpha, so a solid rectangle at x=-8 with width 4 and shadow offset
x=10 could not cast its shadow at x=2..5. This slice handles **solid,
integer-coordinate `fillRect` with identity transform, zero blur, no filter,
and integer offsets**. For destinations in the canvas, it records the source
alpha whose corresponding source coordinate is outside it; the existing
capture still handles the in-canvas part. The two sets are disjoint, and are
composited with the clip on output before replaying the source. Alpha includes
paint and global alpha exactly once. No allocation depends on offset magnitude:
the extra buffer is canvas-sized, created only when a contribution is found.
Coordinates and offsets must be at most 100 million in magnitude. A separate
bounds check avoids narrowing an out-of-range shadow offset in the existing
in-canvas path.

The focused suite failed on the original tree and passes here, covering both
canvas types, all edges, clip, alpha, mixed outside/inside sources, negative
sizes, large offsets and cleared state. The Skia (not browser) oracle
`NODE_PATH=$PWD/build/canvas-oracle/node_modules python3
 tools/conformance/verify_canvas_offscreen_shadow.py` compares all pixels in
32 cases, including backgrounds and transparency: 32/32 match. Install its
independent renderer with `npm install --prefix build/canvas-oracle
@napi-rs/canvas`.

**Still open:** this is deliberately not a general enlarged capture: blurred
shadows, non-identity transforms, fractional geometry or offsets, gradients,
patterns, filters, paths, images and text can still lose off-canvas sources.
Existing capture/blur buffers remain canvas-sized; large coordinates outside the
special-case bound are also unchanged. Fractional offset and blur behavior are
not claimed here. Phase 417 already added the seven text properties the old
shadow task note described as missing.
