# Phase 764 — a pattern's tile follows the CTM

Task: row 59 of the Open tasks table's Still open, as recorded when Phase 752
landed: a pattern's *placement* diverges from the browsers — the tile follows
the CTM in Chrome and tiled in device space here. Agent Bittern. Finding 764
records what the phase found besides the repair: the suites had encoded the
divergence they watched, and the two suite-shape traps that come with
watching a filter at all.

## 1. What was wrong

Until now a pattern's tile was sampled as `pattern->transform.inverse()` of
the raw device point: the tile was placed in device space, so a fill under
`scale(4, 4)` drew the tile sixteen times at its original size where Chrome
magnifies it fourfold — HTML §4.12.5.1 makes a pattern fill subject to the
CTM, and every browser tiles the pattern through it. The divergence was
deliberately left open by Phase 752 (which fixed the *sampling*: the
footprint, the quality selection and the stencil — see finding 752), because
it changes what every pattern assertion under a transformed CTM means.

## 2. The change

`src/render/Canvas2D.cpp`, declared in
`include/litebird/render/Canvas2D.hpp`:

- **The placement is the composition.** A tile point is now
  `inv(CTM ∘ pattern->transform)` of the device point, and `sample_at_device`
  takes that composed inverse from its call sites as a
  `TransformMatrix2D` — one device pixel covers, in tile space, the
  parallelogram the composite inverse carries the unit axes to, and the
  per-axis footprints are its column lengths, exactly as in Phase 752 but
  for the matrix that actually places the tile. The quality selection is
  untouched in form: 1:1 composite footprint is exact under every quality,
  `medium`/`high` box a downscale, `high` bicubic an upscale, `low` bilinear,
  and stencils still read through the repetition rule.
- **The call sites own the composition.** The two `fill_rect` fast paths run
  only under an identity CTM, so their placement inverse is the pattern's own
  transform's, hoisted out of the pixel loop. `rasterize_paths` (fills under
  a real CTM, and strokes) passes
  `pattern->transform.inverse().multiply(grad_inv_ctm)` — the pattern's
  inverse applied after the CTM's — and leaves the sample point in device
  space; the gradient branch keeps its own user-space mapping untouched.

`tests/suites/382-image-smoothing.cpp` part 5 flips back to asserting that
the settings *differ* on a CTM-magnified fill — the assertion it made before
Phase 752, which was then true only because the clamp streak faked a
difference, and false under Phase 752's device-space placement (where the
suite asserted equality instead). Under this phase the difference is real
for the reason the spec gives: the tile's red/green edge lands at device
x = 8, and the readback was extended to ten pixels so it shows. Phase 752's
suite keeps its identity and `setTransform` cases; its scaled- and
sheared-CTM cases moved here, where they assert the new semantics.

## 3. Verification

- `tests/suites/764-a-patterns-tile-follows-the-ctm.cpp`: `scale(4, 4)`
  magnifies the tile (row-for-row blends cross-checked against an
  independent walk of the same filter; `high` bicubic differs; smoothing off
  answers nearest 4-pixel blocks); `translate(3, 1)` shifts the tiling's
  phase — the fill equals the identity fill walked three pixels west and one
  north, wrapped; `scale(0.5, 0.5)` greys to 128 under both `low` and
  `medium` — the device centre lands on a tile *corner*, where the bilinear
  tent and the box weigh the same four pixels equally — and with a
  quarter-pixel phase the two part ways on a one-white-pixel tile: the box
  answers the white pixel's area, 255/4 → 64, the tent answers 128;
  `scale(4, 4)` with the pattern's own `setTransform(0.25)` cancels to an
  exact 1:1 checkerboard under `high`; and a quarter turn turns the tile,
  exact, its phase asserted. Fill rects cover the canvas whole — a partially
  covered pixel blends with the background and no longer shows the filter's
  answer, which bit twice here.
- **Bite proof**: the engine change stashed, the suite fails at the
  magnified case (the reverted engine prints the device-space tiling); the
  rewritten part 5 of 382 also fails on the pre-764 engine, whose row agrees
  under both settings.
- `make -j2 test`: **773 engine test suites passed** — including Phase 370's
  repetition suites and Phase 701's transformed `drawImage`, both untouched.
- Canvas pixel oracle: `make render-conformance`'s toDataURL harness
  **45016/45016 agree**; reftests stay at their recorded triaged backlog.
- `make conformance` 1973/1973, js 1154/1158, dom 678/678, url 1188/1188,
  xml 1718/1718, wpt 9570/9824 with 0 unlisted, diff-trees 1500/1500,
  diff-xml 3000/3000 — nothing outside the pattern path moved.
- Own suite under the sanitizer build: passes (after this push).

## 4. What is still open

- Footprints wider than the 64-tile-pixel bound on an axis still clamp; the
  honest answer past the bound is a mip level.
- `drawImage`'s rotation/shear path and over-64 footprints remain Phase
  701's.
- A shear's footprint is a parallelogram no axis-aligned filter covers
  exactly; the column-length measure stays a bounded over-measure, now of
  the composite.
- No browser-equivalence claim is made for any filtered value or for the
  placement beyond the spec's structure: the numbers are the filters' own
  arithmetic, cross-checked against an independent walk of the same
  arithmetic, not against Chrome's pixels.
