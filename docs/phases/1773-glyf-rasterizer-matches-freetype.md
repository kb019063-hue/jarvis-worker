# Phase 1773: the glyf rasterizer is FreeType's, byte for byte

## What was wrong

Finding 517's long investigation had isolated the largest part of the
H3 dialog mismatch to glyph coverage: the engine's rasterizer
sampled four subscanlines vertically with analytic horizontal spans
and rounded the glyph size to an integer, while Chromium 131's
masks — calibrated in the finding against the same embedded font
bytes — equal FreeType 2.13.2's unhinted grayscale masks exactly
(180 of 180 isolated glyph masks). The engine differed from that
oracle on 481 of 616 union-ink bytes at 13px (max delta 31).
Dunlin's experiments had shown that sampling tweaks (more
subscanlines, point quantization, fractional size/phase
approximations) only traded exact bytes for near misses: every
variant lost previously-matching bytes, so none shipped. The
missing piece was the algorithm itself.

## What changed

The glyf path in `src/render/FontRenderer.cpp` now implements
FreeType 2.13's pipeline exactly, in fixed point throughout:

- **Scaling**: size scale by `FT_DivFix` (`((px26 << 16) + (upem >> 1))
  / upem`), points by `FT_MulFix` (`(a*b + 0x8000 - (ab < 0)) >> 16`).
- **Loading**: component matrices applied with `FT_Vector_Transform`
  (two MulFix terms per coordinate), offsets point-matched or
  MulFix-scaled with the hypot rule under `SCALED_COMPONENT_OFFSET`,
  and the simple-glyph phantom translation
  (`-MulFix(xmin - lsb, x_scale)`, x only) that `FT_Load_Glyph`
  performs. Validated point-for-point against FreeType's scaled
  outlines: the 15 H3 label glyphs, three glyphs whose `lsb` differs
  from `xMin` (U+0EB1, U+20D0, U+2422), and twelve composites
  including a nested one (U+1E69) — 0 differing points at 13px and
  16px in a Python simulation of the loader before the C++ port.
- **Rasterization**: a port of `ftgrays.c`'s x86_64 paths —
  coordinates upscaled x4 to 1/256px units, the INT64 cell-walking
  line renderer with its `prod` invariant and `FT_UDIV` reciprocal
  divisions, DDA conic flattening (segment count from the
  second-difference deviation, 64-bit accumulation, `>> 32`
  emission), and the cell sweep with `FT_FILL_RULE` (`area >> 9`,
  negated when negative, clamped to 255). Bitmap bounds follow the
  preset formula over the control box: `bitmap_left = floor(xMin)`,
  `bitmap_top = ceil(yMax)`, width/rows from the ceilings.
- **Implied midpoints** are `(a + b) >> 1` on the scaled points.
  (FreeType's source text reads `/ 2`; the shipped 2.13.2 wheel and
  Chromium 131 both match the arithmetic-shift floor on glyphs with
  negative-sum midpoints — `3`, `5`, `@`, `J`, `g` discriminate —
  so the port follows the measured behaviour.)
- `decoration_lines`' ink-top measurement now counts any coverage
  in the top row instead of a >= 48 threshold tuned to the old
  sampler. Under exact rasterization that row is the ceiling of
  the outline's top, which is the x-height Chromium answers
  (suite 1425 at 24px monospace: 14, not the sampler's 13).

A standalone Python port of the same rasterizer, verified against
FreeType's masks, is kept at
`tools/real_pages/holdout-01/glyph_rasterizer_reference.py`.
CFF outlines keep the previous edge rasterizer, so the CFF/TTF
twin suites (995, 1042, 1097) now assert cross-format geometry
(hull ⊇ extent) and coverage sums within 3% instead of byte
equality; intra-CFF equality is unchanged. Suite 1329's upright
ink-corner assert gained the one-pixel slack its own comment
already budgets for. Native storage of advances, shaping, layout
and the CFF path are otherwise unchanged; bitmap sizes/sizes are
still clamped to the engine's 6..160px and 256px limits.

## Verification

Main was `01681e5b8` (merged into the branch). Save its binary,
then:

```
make -j2 all
make -j2 suite SUITE=tests/suites/1773-glyf-rasterizer-matches-freetype.cpp
python3 -m pip install --target build/python-deps Pillow freetype-py
g++ -std=c++20 -Iinclude tools/real_pages/holdout-01/glyph_coverage_probe.cpp $(find build -mindepth 2 -name '*.o') -o build/glyph-coverage-probe
build/glyph-coverage-probe /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf 13 55 70 64 61 74 65 43 6e 63 6c 6f 66 69 72 6d > build/glyphs-13.json
PYTHONPATH=build/python-deps python3 tools/real_pages/holdout-01/glyph_coverage_oracle.py /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf build/glyphs-13.json
python3 tools/real_pages/holdout-01/glyph_rasterizer_reference.py
```

Results:

- **Glyph oracle: 481 differing bytes -> 0** at 13px for the 15 H3
  label glyphs. Extended check — 215 glyphs (printable ASCII,
  Latin-1, Greek, symbols, composites) at 10/12/13/16/20/24/32/48px
  against FreeType 2.13.2: **0 differing pixels, 0 dimension
  mismatches** (2,576 glyph/size masks).
- **H3 dialog (Chromium 131 pinned harness, interaction 6/6):**
  before/open/after **645 / 6,219 / 645** differing pixels, against
  638 / 6,199 / 638 on the same tree with the old rasterizer (the
  December record was 747 / 4,609 / 747 on an older tree). The
  counts move by rasterizer-swap noise because H3's text is
  13.3333px and the engine still rounds bitmap size and pen x to
  integers — coverage at integer sizes is now exact, but the H3
  gate also needs fractional size/phase, native chrome and the
  select/dialog layout, which remain open (finding 517).
- **Text-only probe** (six rows, Chromium 131): 622 / 269 / 308 /
  1273 / 616 / 622, total 3,710 (December baseline with the old
  rasterizer: 3,896). The remaining difference is the fractional
  size/position handling above.
- **Canvas checker 1607**: candidate byte-identical to main on the
  281-reading font fixture (its 5 `conn-weight calc()` wrongs are
  main's own on this Chromium install), 0 LOST on every fixture,
  all ten pixel pages 0 changed vs main with only the pre-existing
  browser differences (1359: 40, 1345: 32, 1318: 114), navigation
  exact. The `decoration_lines` threshold change moves no canvas
  reading.
- **Full test suite**: all 1,464 engine suites pass as four
  sequential shard processes (366 each; a single-process run in
  this sandbox flakes on worker-reply waits, as in Phase 1607),
  plus the 114-check cross-origin suite. Suites 995/1042/1097
  (cross-format twin coverage), 1329 (ink-corner slack) and 1425
  (x-height measurement) were updated as described above; the new
  1773 suite locks FreeType's exact coverage bytes for fixture
  glyphs and also passes under AddressSanitizer via a one-suite
  harness (the sandbox cannot compile the whole sanitizer test
  binary, as in Phase 1607).

## Cost

Microbench, 21 repetitions each, medians: rasterizing 215 glyphs
at 13px through `glyph_coverage_probe` — main 0.0052s, candidate
0.0056s (+7.75%, on a ~5ms startup-dominated measurement). Whole
text-probe page render (`--render-png button_text_probe.html`, 15
repetitions): main 0.0389s, candidate 0.0325s (−16%, likewise
startup-dominated). The cell-walking rasterizer replaces per-glyph
float flattening plus a 4x-subscanline sweep; glyph bitmaps are
cached as before, so steady-state text cost is the per-glyph
rasterization only. This is not a claim of zero overhead.

## Still open

Measured residuals, in the order finding 517 meets them next:

- **Fractional size and pen phase**: text at 13.3333px (the H3
  labels) still rasterizes at 13px with integer pen x. Chromium
  renders at 853/64px with quarter-pixel phases (its 180-mask
  matrix at 13.3333px and phases 0/.25/.5/.75 equals FreeType's).
  Dunlin's December experiments here were incomplete candidates
  that lost bytes; on top of exact coverage they can be finished.
- **CFF cubic coverage**: CFF/CFF2 faces keep the edge rasterizer
  (float flattening, sampler). Porting the Type 2 interpreter's
  output to the same ftgrays core (cubic binary splits) restores
  cross-format byte equality in suites 995/1042/1097.
- **Native chrome and layout**: the empty native button alone
  differs by 50px, the select's computed height/baseline readings
  diverge (finding 517's standalone controls), and the open dialog
  frame carries ~2,800 differing pixels outside the
  label/button/select rectangles. None of these is coverage.

The [finding 517](../findings/517-chromium-native-control-pixels.md)
record remains open; strict full-RGBA H3 equality is still unmet.
