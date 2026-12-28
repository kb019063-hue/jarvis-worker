# Copy under a rect clip is sampled at quarter points, and clear keeps its half

**Phase 1374** takes the remainder Phase 1334 named: a pattern sampled at
a clip edge, where Chromium blends the neighbouring texel into the edge
pixel and this engine sampled the pixel centre; `drawImage` under a clip
with `copy`, wrong where the same sampling under `source-over` was exact;
and `clear`'s half-coverage alpha, 127 here against Chromium's 128.
Measured against Chromium 158, all three are one mechanism each.
[`tests/suites/1374-canvas-copy-tent-sampling-and-clear-rounding.cpp`](../../tests/suites/1374-canvas-copy-tent-sampling-and-clear-rounding.cpp)
pins the 69 cells of its 77-cell probe that agree byte for byte.

**Under `copy` beneath a single-rectangle clip that does not cover the
whole canvas, the browser does not evaluate anything at the pixel
centre.** The source — solid, pattern or image — is sampled at the
pixel's four quarter points (±0.25), averaged premultiplied, weighted by
the clip's coverage at each point. The coverage itself is a tent-filter
ramp, 0.5 + d − d|d|/2 in the signed distance from the pixel centre to
each edge: a solid at half alpha reads 112 one pixel inside an integer
clip edge (7/8, not the box coverage's 128) and a shape edge inside the
clip spills 16 one pixel outside it. Three refinements the measurements
forced:

- The source's total coverage is the tent of the **intersection** rect,
  while the copy blend's destination share is driven by the clip rect's
  tent alone — so a shape edge and a clip edge cutting the same pixel
  (2.25 against 2.5) keep both ramps in the source scale, and the
  destination is kept by the clip's share only. Coincident edges ramp
  once, not twice: a shape edge on the clip edge reads 112, not 98.
- A **clip edge never spills**: outside it the coverage is zero even a
  quarter pixel from the edge (a clip at L=6.25 leaves the pixel centred
  at 5.5 untouched, where a two-sided ramp would give it 4). A shape
  edge strictly inside the clip does spill.
- At a corner the coverage sits a few counts above the tent product, by
  (1−tx)(1−ty) times the squared larger box-coverage fraction, where the
  pixel overlaps the rect on both axes (100 at a (5,5) corner under
  nominal 128, against the product's 98; 64 at a (5,5.5) corner, against
  60 from the plain box fraction).

Two paints are exempt, both measured. **Gradients** keep centre sampling
and geometric clip coverage even here: a hard stop at a pixel centre
stays hard under copy+rect-clip (pure red, pure blue, no blend), a kink's
peak stays pure, and a gradient at a clip edge reads full alpha inside
and zero outside. **Mask clips** (any clip that is not a single rect)
keep geometric coverage and centre sampling — a diagonal clip leaves
pattern texels pure deep inside where a rect clip blends them 3:1 — as
does a rect clip that covers the whole canvas. The tent path therefore
keys on `m_clip_is_single_rect` and the clip not covering the canvas,
and applies to solid and pattern rect fills and to identity-transform
`drawImage` (integral and fractional destinations). One sampler hid the
pattern half of it: at a 1:1 footprint the pattern sampler snapped every
sample to the nearest texel, which is the centre answer only because
centres land on texel centres; quarter points now filter at the point
(bilinear, Catmull-Rom at `high`), through `sample_subsampled`.

**`clear` keeps the exact fraction.** Its keep was the byte
255 − shape_coverage, so a pixel at half coverage kept 127/255 of its
alpha where the fraction kept is 1/2. Shape coverage from any rect edge
is already quantised to sixteenths (`rect_aa_coverage`, the clip mask),
so the keep is reconstructed as the exact sixteenth where the byte sits
on that grid and applied in float, round-half-even at both the scaling
and the unpremultiply. Against a fine sweep (coverage 1/16…15/16 over an
opaque and a translucent destination) that matches every point but two
red channels of the opaque destination.

## Measurement

`tests/suites/1374-canvas-copy-tent-sampling-and-clear-rounding.cpp`
holds the 69 byte-exact cells (fresh canvas per cell, Chromium 158's own
answers). Worst straight-channel delta per probe script, before →
after: the solid/pattern/image clip ramps and canvas-edge tent (script
10's geometries) 28 → 1; the pattern scale sweep, clip corners, image
tops and clear sweep (script 9) 64 → 16, the 16 being one named clear
cell below and 0 on twenty-six of its twenty-eight; the path-clip and
smoothing-off probes (script 11) 128 → 1; and the Phase 1334 residual
cells re-run (scripted PATCLIP/IMGCLIP/CLEAR/COPYSCH) 50 → 10, the 10
being COPYSCH's blue channel below. Suites 406, 535, 571, 391, 557,
614, 620, 676, 677, 237, 280, 1001, 1037, 1068, 1246, 1260, 1319 and
1334 pass (1334 with one cell unpinned, below).

Still open, itemised: the pattern-at-a-clip-edge and upscaled-image
edge pixels read one to five premultiplied units off (byte rounding in
the subsample average against the browser's float resolve); copy with
shape and clip edges cutting one pixel reads up to 10 off in one blue
channel (the destination share's byte form against its float pipeline);
a clip corner whose pixel centre lies outside on both axes reads 8
against the browser's 16; and `clear`'s red channel at keep 1/16 and
5/16 over the opaque destination reads 191 and 198 against its 207 and
201 — a premultiplied count's rounding. Suite 1334's
`COVdiag|S1|clear` is unpinned by this phase: there the browser's
*path* coverage at a half pixel reads 127 (its rasteriser's byte) where
its *rect* coverage reads 128, and one compositor cannot answer both
from the same coverage byte — the float keep above answers the rect
cells (twenty-six of the sweep, and every `CLEAR|` cell) and leaves the
diagonal one at 128 against its pinned 127. Broader SVG filter
primitives remain unsupported, as the task row has always said.

Finding: `docs/findings/1374-the-clip-edge-was-a-box-ramp-and-clear-kept-127-of-255.md`.
Task: `docs/tasks/canvas-filter-exists-since-phase-406.md` (row 80 remainder).
