# Finding 517 — native-control pixels are painted by Chromium's platform theme

**Severity:** open — visual conformance; strict pixel-equality target not met.

## What was wrong

The H3 dialog holdout includes native buttons and a select. Matching their
computed CSS values and approximating their chrome with ordinary CSS borders or
text glyphs did not reproduce Chromium's rasterized output. This matters even
after the modal interaction itself passes: the H3 open-state image still differs
by 2,987 pixels at 800×600.

## What the source shows

Research against Chromium tag `131.0.6778.0`:

- Blink's `third_party/blink/renderer/core/html/resources/html.css` defines
  control defaults and layout. For buttons it uses a 2px outset `ButtonBorder`,
  `ButtonFace`/`ButtonText`, 1px vertical and 6px horizontal padding, and
  `border-box`. Selects use a 1px border, zero radius, and `border-box`.
- `third_party/blink/renderer/platform/theme/web_theme_engine_default.cc`
  maps Blink button and menu-list parts to native-theme paint parameters.
- `ui/native_theme/native_theme_base.cc` paints a button with an antialiased,
  rounded 1px border/fill, and paints the select chevron as an antialiased
  stroked path.

Therefore the UA stylesheet explains the control's layout and defaults, but not
all of its pixels. The border/fill and arrow are drawn by dedicated theme paint
routines. A CSS box border and a font glyph are not equivalent renderings of
those operations.

## Attempt and measurement

A temporary rounded native-button stroke approximation was tested and reverted:
H3 changed from **730 / 2,987 / 730** (before / open / after) to **747 / 3,103 /
747**, a regression. Do not reapply that approximation. Explicit DejaVu Sans
selection changed zero pixels; Tinos substitution and fractional-area border
antialiasing also regressed the open-state error (8,961 and 3,368 respectively)
and were discarded. Matching the select to a 122px border-box width and its
adjacent label gap did improve the result, but did not reach equality.

## Verification

- Source reviewed at the three Chromium 131 URLs listed above.
- Frozen H3 holdout at 800×600: interaction gate passes; latest measured AE is
  **730 before / 2,987 open / 730 after**.
- `make test`: **554 engine suites + 114 cross-origin checks** passed (PR #517
  validation).

## Still open

Strict full-RGBA equality remains unmet. The exact remaining contribution of
native-theme controls has not been isolated from other pixels in the open-state
image. Closing the gap likely requires a pixel-grounded implementation of the
relevant theme paint behavior, followed by repeated holdout comparison; no
parity claim is made here.

## Phase-independent diagnostic on `cff89a38` (4 December)

The H3-only runners and `pixel_diagnostic.py` now permit a fresh, exact-RGBA
comparison and count differences within Chromium's own element rectangles.
This is **not** a rendering fix, and a pixel inside an element's rectangle is
not proof that the element painted it: shifted geometry, text, background and
antialiasing can all contribute. Rectangles are rounded outward and overlap;
region counts must not be added. The outside count is outside their *union*.

On the clean engine tree `cff89a38` (claim commit `7b28196` is empty), Linux,
800×600, the frozen MDN revision and fresh HeadlessChrome 131.0.6778.0:

| H3 frame | different RGBA pixels | in Chromium update-button rectangle | in dialog rectangle | outside all rectangles |
|---|---:|---:|---:|---:|
| before | 747 | 747 | 0 | 0 |
| open | 4,609 | 747 | 3,414 | 448 |
| after | 747 | 747 | 0 | 0 |

In the open frame, the nested rectangles count 173 in the select, 483 in
Cancel, 561 in Confirm, and 1,059 in the label. The reference dialog rectangle
contains all four and overlaps their counts. All 4,609 differences affect RGB;
none affect alpha. Both H3 interaction checks pass (six native observations,
including real clicks, return value and focus); the fresh reference frames are
byte-for-byte equal in pixel content to all three committed Chromium 131 frames
in `results-rerun06/oracle-frames/`. These numbers are not comparable as a
measured change against the old 730/2,987/730 without repeating the old tree
in this environment. The strict full-frame gate is still **not met**.

Reproduce (the H3-only capture uses the pinned GitHub revision; the full capture
script in the holdout README is an alternative):

```sh
R=build/holdout; H=tools/real_pages/holdout-01
mkdir -p "$R/sites/H3/htmldialogelement-basic" "$R/run" "$R/runtime"
gh api 'repos/mdn/dom-examples/contents/htmldialogelement-basic/index.html?ref=a2c57197c219bd1c87d48aa901f4c2a24b249658' --jq .content | base64 -d > "$R/sites/H3/htmldialogelement-basic/index.html"
printf a2c57197c219bd1c87d48aa901f4c2a24b249658 > "$R/sites/H3/.revision"
python3 -m pip install --target build/python-deps Pillow
npm install --prefix "$R/node" --no-save @sparticuz/chromium@131.0.1 puppeteer-core@23.11.1
node -e "const z=require('zlib'),f=require('fs');f.writeFileSync(process.argv[2],z.brotliDecompressSync(f.readFileSync(process.argv[1])))" "$R/node/node_modules/@sparticuz/chromium/bin/al2023.tar.br" "$R/runtime/libs.tar"
tar xf "$R/runtime/libs.tar" -C "$R/runtime"
make -j2 all
g++ -std=c++20 -Iinclude "$H/drive.cpp" $(find build -mindepth 2 -name '*.o') -o "$R/driver"
python3 "$H/h3_native.py" "$R/sites/H3" "$R/run" "$R/driver"
NODE_PATH="$PWD/$R/node/node_modules" LD_LIBRARY_PATH="$PWD/$R/runtime/lib" node "$H/h3_reference_regions.cjs" "$R/sites/H3" "$R/run"
PYTHONPATH="$PWD/build/python-deps" python3 "$H/test_pixel_diagnostic.py"
for stage in before open after; do
  PYTHONPATH="$PWD/build/python-deps" python3 "$H/pixel_diagnostic.py" "$R/run/H3-ref-$stage.png" "$R/run/H3-lite-$stage.png" --regions "$R/run/h3-regions.json"
done
```

The diagnostic rejects unequal image sizes and malformed rectangles and never
uses a tolerance or ignores alpha. It reports the union separately, rather
than silently double-counting overlapping regions. It does not compare a
browser's own and Litebird's element geometry or attribute cause; it narrows
where to investigate next without claiming a native-theme defect is isolated.

## Isolating the button and rejecting a snap shortcut (5 December)

On engine `b6b27a14`, the frozen H3 replay again answers **747 / 4,609 /
747** differing pixels (before/open/after), with all six interaction checks
passing. Chromium 131's DevTools `CSS.getPlatformFontsForNode` identifies the
labeled button's actual face as DejaVu Sans, the same primary font file the
engine uses on this host; that alone does not show identical glyph rasterizing.

A separate empty-button control has Chromium's border box at
`(8,8,112.921875,21)`. A corresponding Litebird empty button's border box is
`(8,8,112.921875,21)` (the two fixture CSS widths differ because Chromium uses
border-box for native buttons while the engine's UA sizing here is
content-box). Their 800×600 RGBA frames differ by **50 pixels**, all within
that box. This does not prove that exactly 697 of H3's 747 pixels are text:
coverage and geometry overlap; it shows chrome by itself is not the whole
labeled-button difference. It does not establish a general font-raster cause.

An experimental change snapped both the button's background and border edges
to integer CSS pixels before emitting the display commands. H3's mismatch fell
from **747 / 4,609 / 747** to **713 / 4,558 / 713** and the equal-sized empty
button from 50 to 16. But an independent seven-row native-button probe found a
small, fractional-width 12px-high control worsened **150 → 152** differing
pixels, even though three fractional-position rows improved. The candidate was
**reverted**, not shipped: snapping in CSS space may also mishandle device
transforms and does not solve antialiased corners or text. Neither the example
nor this guard claims general parity across native controls.

`tools/real_pages/holdout-01/native_button_probe.html` and
`native_button_reference.cjs` make the same seven isolated witnesses; compare
three 800×600 screenshots with `native_button_compare.py REFERENCE BASELINE
CANDIDATE`. It rejects a regression in any row or outside the rows even when
other rows improve. It is diagnostic only, not a replacement for H3's exact
full-frame acceptance gate. `PYTHONPATH=build/python-deps python3
tools/real_pages/holdout-01/test_native_button_compare.py` exercises unchanged,
per-row, outside, alpha-only and wrong-size controls. To make a reference, use
#780's pinned Chromium 131 setup, then
`NODE_PATH="$PWD/build/holdout/node/node_modules" LD_LIBRARY_PATH="$PWD/build/holdout/runtime/lib" node tools/real_pages/holdout-01/native_button_reference.cjs build/holdout/run/button-reference.png`.
For example, with the baseline and candidate holdout drivers built separately,
copy the fixture into the H3 capture root and replay it with each driver:

```sh
H=tools/real_pages/holdout-01; R=build/holdout
cp "$H/native_button_probe.html" "$R/sites/H3/button-probe.html"
"$R/driver-baseline" "$PWD/$R/sites/H3" button-probe.html "$PWD/$R/run/baseline-" </dev/null
"$R/driver-candidate" "$PWD/$R/sites/H3" button-probe.html "$PWD/$R/run/candidate-" </dev/null
PYTHONPATH="$PWD/build/python-deps" python3 "$H/native_button_compare.py" "$R/run/button-reference.png" "$R/run/baseline-before.png" "$R/run/candidate-before.png"
```

Build both drivers from their respective trees as in the preceding H3 recipe.
The seven row windows intentionally overlap neither each other nor the outside;
they detect regional regressions, not pixel equality inside a row.

## Text-only control (6 December)

The text-only probe removes native buttons entirely. Its six absolutely
positioned 300×25 blocks paint black or gray text on an opaque `#efefef`
canvas, with explicit `13.3333px/20px Arial, sans-serif`; three use H3's
button labels, one a longer alphabet/digit control, one a half-pixel x origin,
and one a lighter text color. At 800×600 Chromium 131 reports DejaVu Sans for
the first block through `CSS.getPlatformFontsForNode`; the engine on this
host has DejaVu Sans as its primary system font. Chromium and the engine
report the six block boxes at the same coordinates and sizes (10,10 / 10,45 /
10,80 / 10,115 / 10.5,150 / 10,185; each 300×25). Matching boxes and a font
family do **not** prove identical font files, baselines, glyph advances, or
coverage rasterization. These blocks are not a replay of the native button's
text placement, and this control does not attribute H3's pixels to text.

On engine `471467b7`, exact RGBA differences by row are **629, 279, 313,
1,429, 619, 627** respectively, with **0 outside the six regions** (3,896
total). On the first row, non-background ink bounds in Chromium are
`[11,13,107,27)` and in Litebird `[11,13,107,26)`; this is evidence of a
text rendering or positioning discrepancy separate from chrome, not a diagnosis
of which part. Fresh H3 on the same build again has **747 / 4,609 / 747**
different pixels and six passing interaction observations. The existing seven-row
chrome probe reports 16 / 260 / 589 / 572 / 570 / 150 / 284, also the prior
baseline counts, and zero outside. Exact parity remains unmet; equal difference
counts do not establish byte-identical frames.

Reproduction uses the pinned Chromium and Pillow setup in the earlier recipe:

```sh
H=tools/real_pages/holdout-01; R=build/holdout
NODE_PATH="$PWD/$R/node/node_modules" LD_LIBRARY_PATH="$PWD/$R/runtime/lib" \
  node "$H/button_text_reference.cjs" "$R/text-reference.png"
./build/litebird --render-png "$R/text-baseline.png" "$H/button_text_probe.html"
PYTHONPATH="$PWD/build/python-deps" python3 "$H/test_button_text_compare.py"
# Replace the second baseline with a candidate to test whether any region worsens.
PYTHONPATH="$PWD/build/python-deps" python3 "$H/button_text_compare.py" \
  "$R/text-reference.png" "$R/text-baseline.png" "$R/text-baseline.png"
# This strict gate correctly fails on this baseline: equality is not achieved.
PYTHONPATH="$PWD/build/python-deps" python3 "$H/button_text_compare.py" \
  "$R/text-reference.png" "$R/text-baseline.png" "$R/text-baseline.png" --require-equal
```

The normal comparison rejects any regional or outside regression but is not a
full-frame equality test; `--require-equal` requires zero RGBA differences
anywhere. Negative controls cover alpha, a row worsening hidden by another
row's improvement, outside pixels and image dimensions. H3 remains the final
acceptance gate, not this synthetic witness.

## Rejected fractional-size-only raster experiment (6 December)

On baseline `ddf2c690`, `draw_text` shapes and advances at the CSS font size
but rounds the glyph bitmap size to an integer. A temporary candidate instead
rasterized TrueType shaped glyphs at the CSS size rounded to 1/64px, keyed the
cache by that size, and retained integer fallback-bitmap sizing. It left pen
coordinates and the baseline rounded, retained the 4-subscanline rasterizer,
and did not change canvas or decoration measurement. It was an experiment,
not a complete fractional-text implementation, and has **not** been shipped.

With fresh Chromium 131, the existing text-only probe's six exact RGBA row
counts changed **629/279/313/1429/619/627 → 651/288/312/1441/632/650**;
five rows worsened, with zero differences outside the regions both times.
The H3 before/open/after counts changed **747/4609/747 → 741/4617/741**,
and six interaction observations passed in both. An improved closed frame
cannot excuse a worse open frame or the separate text-row regressions. These
counts do not prove which part of glyph placement or antialiasing is at fault.

An independent nine-row size sweep, all `Update details` on `#efefef`, used
font sizes 12 through 14px in 0.25px increments and a 24px line height.
Exact differences before → experiment were **725→725, 716→719, 792→745,
790→757, 751→751, 778→770, 857→823, 856→815, 827→827** respectively.
The 12.25px row worsened even while other sizes improved. This does **not**
show that fractional glyph rasterization in general is wrong; this specific
incomplete candidate is rejected, and integer pen positions, hinting, pixel
coverage and font choice remain possible independent factors.

Reproduction: use the earlier pinned Chromium setup and two clean builds based
on `ddf2c690`. `tools/real_pages/holdout-01/rejected_fractional_size.patch`
records the exact *unvalidated experimental* change, not a production patch;
apply it with `git apply --unidiff-zero` only to a disposable copy of that
tree, never to the working engine.
The regular H3 and text probe commands above compare baseline and candidate.
For the sweep, make the independent Chromium PNG and render the same fixture
with each build's holdout driver:

```sh
H=tools/real_pages/holdout-01; R=build/holdout
NODE_PATH="$PWD/$R/node/node_modules" LD_LIBRARY_PATH="$PWD/$R/runtime/lib" \
  node "$H/fractional_size_reference.cjs" "$R/sizes-reference.png"
cp "$H/fractional_size_probe.html" "$R/sites/H3/font-sizes.html"
"$R/driver-before" "$PWD/$R/sites/H3" font-sizes.html "$PWD/$R/sizes-before-" </dev/null
"$R/driver-after" "$PWD/$R/sites/H3" font-sizes.html "$PWD/$R/sizes-after-" </dev/null
PYTHONPATH="$PWD/build/python-deps" python3 "$H/test_fractional_size_compare.py"
# This returns nonzero for the rejected candidate.
PYTHONPATH="$PWD/build/python-deps" python3 "$H/fractional_size_compare.py" \
  "$R/sizes-reference.png" "$R/sizes-before-before.png" "$R/sizes-after-before.png"
```

Compare disjoint half-open regions `[0,y-2,350,y+30)` for `y=10,45,...,290`
with `fractional_size_compare.py` and the same reference. It rejects a
regression in any row or outside the rows, even if the total improves;
`--require-equal` additionally requires full-frame exact RGBA equality. Its
negative controls include alpha, dimensions, outside pixels and a regression
hidden by another row’s improvement. The experiment is not a parity claim.

## Rejected horizontal subpixel positioning experiments (7 December)

On baseline `9520cb803`, the text painter rounds each glyph's horizontal pen
position to an integer before drawing. An experimental variant instead
quantized each TrueType glyph's horizontal pen to 1/64px, moved its outline
before scan conversion and put that phase in the shaped-glyph cache key. It
left font-size rounding, baseline rounding, bitmap fallback behavior, Canvas,
transforms and the existing four-subscanline rasterizer otherwise unchanged.
This was an incomplete candidate, not a proposed general solution.

At 800×600 against fresh Chromium 131, the six text-only row differences
changed **629/279/313/1429/619/627 → 597/264/300/1397/591/595**, with zero
outside the rows both times. But the independent nine-size sweep changed
**725/716/792/790/751/778/857/856/827 →
716/706/786/774/729/755/861/843/805**: the 13.5px row worsened **857→861**.
H3 before/open/after changed **747/4609/747 → 723/4640/723**, with all six
interaction observations passing. A smaller total cannot excuse an individual
row or the open-frame regression. These counts are exact RGBA, not tolerances.

A second experiment combined the same horizontal phase with the earlier
fractional-size rasterization. The six text rows became **624/280/311/1395/
605/623** (Cancel worsened 279→280); the nine size rows became **716/723/
743/757/729/745/828/809/805** (12.25px worsened 716→723); H3 became
**723/4644/723**, with six interactions passing. Both candidates were
**reverted**, not shipped. This rejects those particular approximations, not
fractional positioning or sizing in general. The remaining mismatch may
involve hinting, line positioning, coverage or other effects; the experiments
do not attribute the H3 difference to any single cause.

The exact unvalidated candidates are in `rejected_fractional_position.patch`
and `rejected_fractional_position_and_size.patch` under
`tools/real_pages/holdout-01/`. Apply *one*, with `git apply --unidiff-zero`,
only in a disposable copy of baseline `9520cb803`; never apply either as a
production fix. Rebuild baseline and candidate separately, then use the H3,
`button_text_compare.py` and `fractional_size_compare.py` recipes above. Both
row gates reject their candidate even where total differences decrease;
`--require-equal` additionally requires full-frame equality. Exact H3 parity
remains unmet.

## Actual engine glyph masks against FreeType (13 December)

The consolidated advice in `h3-chromium-parity-advice.md` recommends testing
coverage separately before changing glyph placement. On engine `5da8354b2`,
`rasterize_glyph_index` still uses four vertical samples with analytic horizontal
spans and rounds the result to a byte; `draw_text` rounds the glyph size. This
was checked in the actual current code, not inferred from the Python replica in
the advice.

`glyph_coverage_probe.cpp` now calls the actual TrueType parser and rasterizer.
`glyph_coverage_oracle.py` compares its byte masks in baseline-relative pixel
coordinates with FreeType's **unhinted, non-bitmap grayscale** glyph masks,
using the same font file and verifying glyph IDs. For the 15 distinct letters
`U p d a t e C n c l o f i r m` at **13px, integer origin**, DejaVu Sans on
this host and FreeType 2.13.2, there were **481 differing coverage bytes in
616 union-ink positions**, 150 differing by at least four levels. Individual
max deltas range from 8 to 31. These are sums of individual glyph masks, not a
composited string or a count of H3 pixels. Strict zero-byte equality fails as
expected; this corroborates the coverage discrepancy directly on the engine.

This does **not** establish that Chromium's text equals this FreeType setup,
or that it uses the same fractional phases, font file, hinting or blend; the
oracle must be compared to Chromium separately before a renderer port. The
engine's current rasterizer has no fractional phase/size API, so this first
measurement deliberately does not claim those comparisons. Exact H3 parity
remains unmet; no reference frames or renderer were changed.

```sh
H=tools/real_pages/holdout-01
python3 -m pip install --target build/python-deps freetype-py
make -j2 all
g++ -std=c++20 -Iinclude "$H/glyph_coverage_probe.cpp" $(find build -mindepth 2 -name '*.o') -o build/glyph-coverage-probe
F=/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf
build/glyph-coverage-probe "$F" 13 55 70 64 61 74 65 43 6e 63 6c 6f 66 69 72 6d > build/glyphs-13.json
PYTHONPATH=build/python-deps python3 "$H/test_glyph_coverage_oracle.py"
# Exits 1 when any byte differs; this baseline is expected to fail.
PYTHONPATH=build/python-deps python3 "$H/glyph_coverage_oracle.py" "$F" build/glyphs-13.json
```

The control checks origin alignment, empty masks, a one-level delta, a four-level
delta, and malformed values. It is a diagnostic, not the final H3 gate.

### Calibrating the oracle against Chromium

A separate controlled canvas test embeds the **same font bytes** as a data-URL
webfont, waits for font loading, paints black `H` at 13px with alphabetic
baseline `(10,40)` over white, and compares every 100×100 screenshot pixel to
the FreeType mask. HeadlessChrome/131.0.6778.0 and FreeType 2.13.2 agreed in
**all coverage bytes** (48 nonzero union pixels, 0 differences), and two fresh
Chromium captures were identical. CDP reported the companion span's face as
custom DejaVuSans. The test file's SHA-256 was
`abdc775b21b1bc470d50c97e790d276f2054b7504e56e5bd3e64f48d68582322`.
The companion span confirms the loaded face for that span, not directly the
canvas's resolved font; using the embedded family and waiting for fonts avoids
the obvious file-selection ambiguity.

A preliminary installed-family canvas run, without embedded bytes, differed
from FreeType at 22 of 52 union-ink positions (maximum 152 levels), despite a
companion span reporting the family name DejaVu Sans. Font selection or other
configuration can therefore matter; this one observation does not establish
why the installed-font run differs. Neither control proves fractional sizes,
phases, all glyphs, compositing over other colours, or H3's own font selection.
Do not infer page-wide Chromium equivalence from this single matching witness.

Reproduce using the pinned Chromium 131 setup in the earlier H3 recipe and the
same font file as the FreeType comparison:

```sh
H=tools/real_pages/holdout-01; R=build/holdout
F=/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf
python3 -m pip install --target build/python-deps Pillow freetype-py
NODE_PATH="$PWD/$R/node/node_modules" LD_LIBRARY_PATH="$PWD/$R/runtime/lib" \
  node "$H/glyph_chromium_reference.cjs" "$F" "$R/glyph-chrome.png"
PYTHONPATH=build/python-deps python3 "$H/glyph_chromium_compare.py" "$F" "$R/glyph-chrome.png"
```

The Chromium comparator refuses non-grayscale or non-opaque images and wrong
sizes instead of silently accepting them. Its zero-difference gate is a
single-glyph diagnostic only; strict full-RGBA H3 equality remains final.

## Chromium/FreeType calibration matrix (14 December)

The single embedded-font `H` witness above is now a per-glyph matrix. With
identical embedded DejaVu Sans font bytes (SHA-256
`abdc775b21b1bc470d50c97e790d276f2054b7504e56e5bd3e64f48d68582322`),
HeadlessChrome 131.0.6778.0, FreeType 2.13.2, unhinted grayscale, opaque black
on white and integer y baseline, **all 180 isolated glyph masks match exactly**:
15 distinct characters from the H3 button labels × sizes 13, 13.3333, 16px ×
horizontal phases 0, 0.25, 0.5, 0.75px. Two Chromium captures matched exactly.
The browser embeds the font as a data URL and waits for loading; CDP confirms
the companion span uses the custom DejaVuSans. FreeType rounds the 13.3333px
size to 853/64px. Each glyph is compared in its own 48×48 tile, in baseline
coordinates, with zero tolerance. A glyph exceeding its tile is rejected.

On the current baseline `284f44a3`, the **actual engine** rasterizer compared
at the supported integer origin against the same FreeType font differs for all
15 distinct glyphs: at 13px **481 of 616** union-ink pixels differ (150 by at
least four levels; maximum 31), and at 16px **578 of 798** (157 by at least
four; maximum 28). Those are separate per-glyph masks, not H3 page pixels.
The fractional sizes and phases are a *Chromium versus FreeType* calibration,
not an engine result: the current engine API rounds those inputs. This is
stronger evidence that this particular FreeType oracle models these particular
Chromium masks, but it does not establish other fonts, H3 font configuration,
blending, text shaping, layout, native chrome or full-frame equivalence.

Reproduce, using the pinned Chromium and Pillow/FreeType setup from above:

```sh
H=tools/real_pages/holdout-01; R=build/holdout
F=/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf
NODE_PATH="$PWD/$R/node/node_modules" LD_LIBRARY_PATH="$PWD/$R/runtime/lib" \
  node "$H/glyph_matrix_reference.cjs" "$F" "$R/glyph-matrix.png"
PYTHONPATH=build/python-deps python3 "$H/glyph_matrix_compare.py" "$F" "$R/glyph-matrix.png"
PYTHONPATH=build/python-deps python3 "$H/test_glyph_matrix_compare.py"
# The actual-engine integer-origin recipe in the preceding section also works
# at size 16; the strict glyph comparison currently exits 1.
```

The comparator reports all 180 cases and exits 1 for **any** different byte,
not merely an aggregate regression. Its synthetic Ahem controls verify an
exact match, a one-level mismatch, colour/alpha rejection and wrong dimensions.
No renderer or frozen reference changed. The full-RGBA H3 target remains unmet.

## Isolating the rasterizer's sampling and curve flattening

On baseline `e259f78ae140e46bd2bfbe4fe41fa85a5be08a27`, temporary
copies of `FontRenderer.cpp` changed only the number of vertical subscanlines
(4 to 16 or 64), or the quadratic flattening squared threshold (`0.03` to
`0.0001`, keeping the depth cap of 6), or both. Production source remained
unchanged. The same 15 label glyphs, font bytes and FreeType oracle from the
preceding matrix were used, at integer origins and sizes. Numbers sum
baseline-coordinate **individual glyph pixels**, not page pixels. "Mended"
means a byte unequal to FreeType on baseline became exactly equal; "lost"
means an exactly equal byte became unequal, including newly inked positions.

| Size | Variant | union ink | differing | delta ≥4 | max delta | mended | lost |
|---|---|---:|---:|---:|---:|---:|---:|
| 13 | baseline | 616 | 481 | 150 | 31 | 0 | 0 |
| 13 | 16 subscanlines | 621 | 428 | 39 | 12 | 81 | 28 |
| 13 | 64 subscanlines | 622 | 408 | 18 | 12 | 104 | 31 |
| 13 | finer curves only | 618 | 554 | 320 | 31 | 9 | 82 |
| 13 | 64 and finer curves | 624 | 539 | 251 | 15 | 34 | 92 |
| 16 | baseline | 798 | 578 | 157 | 28 | 0 | 0 |
| 16 | 16 subscanlines | 798 | 570 | 62 | 16 | 55 | 47 |
| 16 | 64 subscanlines | 798 | 551 | 26 | 16 | 78 | 51 |
| 16 | finer curves only | 797 | 680 | 331 | 30 | 11 | 113 |
| 16 | 64 and finer curves | 799 | 663 | 246 | 16 | 36 | 121 |

Increasing vertical sampling reduces large errors on this set, but introduces
strict byte losses. Finer flattening alone makes the exact-byte comparison
worse, as does combining it with 64 samples relative to either baseline or
64 samples alone. This does not establish why: FreeType's own coordinate
quantization and rasterization, curve approximation, or other differences
could matter. None of these variants meets strict equality or is proposed for
production; no timing, broader-font, fractional-position or H3 comparison was
made. In particular these results cannot be interpreted as an H3 improvement.

Reproduce (temporary sources, objects, executables and JSON stay in `build/`):

```sh
make -j2 all
python3 -m pip install --target build/python-deps freetype-py
PYTHONPATH=build/python-deps python3 tools/real_pages/holdout-01/glyph_raster_experiment.py \
  /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf
```

The experiment refuses source whose two expected anchors changed, verifies
matching glyph IDs, compares against the same unhinted grayscale FreeType
oracle and reports exact wins and losses as well as aggregate deltas. Check
the font hash and FreeType version when comparing runs. Strict full-RGBA H3
equality remains the final acceptance criterion.

## Quantizing TrueType outline points before rasterization

On `97d3ec46bee24d3624d11ba6f2a2226b80b8edb8`, with the same font hash,
15 glyphs and unhinted FreeType 2.13.2 oracle as above, a temporary TrueType
variant rounds each scaled explicit outline point in x and y to the nearest
1/64px, ties away from zero, before forming implied midpoints and flattening.
The comparison does not claim that the engine's implied midpoint arithmetic,
curves, composite handling or scan conversion otherwise matches FreeType.
Before testing the rasterizer, the script compares FreeType's own unscaled
outline points with its scaled outline points: the same rounding predicts
**686/686 coordinate values at each of 13 and 16px** for this font and set.
That finite control does not establish a general FreeType rounding rule.

| Size | variant | compared to | union ink | differing | delta ≥4 | max | mended | lost |
|---|---|---|---:|---:|---:|---:|---:|---:|
| 13 | baseline 4 | baseline 4 | 616 | 481 | 150 | 31 | 0 | 0 |
| 13 | quantized 4 | baseline 4 | 617 | 417 | 153 | 31 | 103 | 39 |
| 13 | baseline 64 | baseline 4 | 622 | 408 | 18 | 12 | 104 | 31 |
| 13 | quantized 64 | baseline 64 | 620 | 319 | 21 | 12 | 152 | 63 |
| 13 | finer curves 64 | baseline 4 | 624 | 539 | 251 | 15 | 34 | 92 |
| 13 | quantized finer curves 64 | finer curves 64 | 625 | 488 | 249 | 15 | 66 | 15 |
| 16 | baseline 4 | baseline 4 | 798 | 578 | 157 | 28 | 0 | 0 |
| 16 | quantized 4 | baseline 4 | 797 | 537 | 156 | 28 | 116 | 75 |
| 16 | baseline 64 | baseline 4 | 798 | 551 | 26 | 16 | 78 | 51 |
| 16 | quantized 64 | baseline 64 | 799 | 441 | 23 | 16 | 188 | 78 |
| 16 | finer curves 64 | baseline 4 | 799 | 663 | 246 | 16 | 36 | 121 |
| 16 | quantized finer curves 64 | finer curves 64 | 798 | 606 | 265 | 16 | 71 | 14 |

The numbers are individual glyph pixels, not H3 page pixels. The comparison
column is essential: mended/lost count exact-byte changes against that row's
named comparator. Point rounding reduces differing-byte counts in these
controls but loses previously exact bytes in every pairing; quantized 64 still
misses 319 and 441 bytes. No variant passes strict equality or is proposed for
production. Nor were performance, other fonts, fractional origins, or H3
frames measured. The point control and mask evidence identify a useful layer to
investigate, not a proven complete explanation of the mismatch.

```sh
make -j2 all
python3 -m pip install --target build/python-deps freetype-py
PYTHONPATH=build/python-deps python3 tools/real_pages/holdout-01/glyph_quantization_experiment.py \
  /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf
```

The script builds temporary sources and executables under `build/`, checks
source anchors and glyph IDs, prints the FreeType version, point control, and
strict mask wins and losses. Production source and references are unchanged;
full-RGBA H3 equality remains unmet.

## Synthetic straight and curved outlines; a sidebearing control

A generated TrueType font separates five axis-aligned rectangles, five
parallelograms and five shapes with one quadratic edge. Each uses the 15
label codepoints from the existing matrix, but these are synthetic shapes,
not the H3 font's glyphs. The fixtures use 1024 units/em and varied x offsets;
all hmtx left sidebearings initially equal the glyph xMin so that loading an
outline does not add an unrelated horizontal translation. Baseline is
`ad47f9223765881270d841791dc9f93623071af3`, with FreeType 2.13.2.

For each group the table sums exact **individual mask** byte differences
against FreeType. Parentheses are differences of at least four levels; none
of the numbers are page pixels. The 64-sample and quantized controls are
experiments from #1148/#1162, not proposed renderer changes.

| Size | Variant | Axis | Diagonal | Quadratic |
|---|---|---:|---:|---:|
| 13 | baseline | 97 (39) | 92 (39) | 97 (33) |
| 13 | 64 samples | 90 (0) | 86 (0) | 93 (0) |
| 13 | 64 + point quantization | 64 (0) | 72 (0) | 82 (0) |
| 13 | 64 + finer curves | 90 (0) | 86 (0) | 106 (33) |
| 16 | baseline | 95 (50) | 94 (46) | 103 (41) |
| 16 | 64 samples | 78 (0) | 89 (0) | 84 (0) |
| 16 | 64 + point quantization | 78 (0) | 89 (0) | 84 (0) |
| 16 | 64 + finer curves | 78 (0) | 89 (0) | 123 (59) |

This shows exact residuals even for axis-aligned geometry: changing quadratic
flattening cannot by itself explain this synthetic residual. At 13px the
quantized 64-sample variant also **loses** 17 axis, 15 diagonal and 16 curved
bytes that its unquantized 64-sample comparator got exactly right (while
mending 43, 29 and 27 respectively). At 16px these outline points already
fall on the 1/64px grid, so quantization changes no mask. Neither aggregate
improvement nor an error below four levels is accepted as equality.

The fixture exposed a distinct confounder. A second font changes **only** the
horizontal left-sidebearing of the `U` rectangle by +128 font units, leaving
its outline and advance untouched. At 16px FreeType translates all explicit
outline points by exactly +128/64 = **2px**; the actual engine's glyph dump is
byte-for-byte unchanged including bearing. With the same embedded font bytes,
HeadlessChrome 131.0.6778.0 and FreeType 2.13.2 match **180/180** isolated
masks for *each* of the aligned and altered fonts, across the previous
15 × 3 × 4 size/phase matrix. The `U` altered case matches at all 12
size/phase combinations. A CDP companion span reports the custom fixture font
and one fallback glyph for text not in the fixture; the tested matrix glyphs
are present in the embedded font. The control is evidence of a real
FreeType/Chromium-versus-engine difference on this synthetic hmtx input,
not evidence that this accounts for the H3 font's mismatch. No production fix
or broader font validity claim is made. An initial fixture with zero hmtx
bearings inadvertently introduced the same translation; those confounded
numbers were discarded before the table above was recorded.

Reproduce the masks and the hmtx perturbation:

```sh
make -j2 all
python3 -m pip install --target build/python-deps fonttools freetype-py Pillow
PYTHONPATH=build/python-deps python3 tools/real_pages/holdout-01/glyph_geometry_analysis.py
# After installing pinned Chromium 131 as in the earlier matrix recipe:
H=tools/real_pages/holdout-01; R=build/holdout
for font in glyph-geometry-fixture glyph-geometry-lsb; do
  NODE_PATH="$PWD/$R/node/node_modules" LD_LIBRARY_PATH="$PWD/$R/runtime/lib" \
    node "$H/glyph_matrix_reference.cjs" "build/$font.ttf" "build/$font.png"
  PYTHONPATH=build/python-deps python3 "$H/glyph_matrix_compare.py" "build/$font.ttf" "build/$font.png"
done
```

Fonttools 4.69.1 produced SHA-256 `eed6b358b33793e905155ab85f737b87b0be334bb95c38e6a9b01bbe62aa8f2b`
for the aligned font and `d20cdadf5820e716f4877aba38bfd25c5484a2e523a10acce40e79df82a0c060`
for the altered one. The script prints the full per-group rows and mended/lost
counts. Strict H3 full-RGBA equality remains the final target and is unmet.

## Rejected simple-glyph sidebearing candidate

On baseline `e310ba642ff41031f347f11c4ff087b82ca85621` a candidate read
signed left sidebearings from long and compact hmtx metrics, shifted simple
glyf outlines by `(lsb - xMin) * scale`, and left empty, CFF and composite
glyphs alone. It preserved the loader's existing behavior for incomplete
trailing metrics. An Ahem test modifying a glyph's lsb by ±1/8 em passed for
both long and compact metric encodings: at 16px the bearing moved ±2px with
unchanged dimensions, coverage and advance. On #1174's synthetic U rectangle,
compared directly to FreeType, both ±2px cases improved from 68 to 19 unequal
bytes, 49 mended and 0 lost; the unchanged control remained 19 unequal bytes.

This was **not sufficient**. For three actual simple glyphs from DejaVu Sans
whose hmtx lsb differs from xMin, the unmodified font's masks from the actual
engine were compared in baseline coordinates against Chromium 131. To capture
them in the existing canvas matrix, only three cmap mappings of a copy of the
font were changed to point `U`, `p`, `d` to the respective glyphs. The source
font and glyph data were otherwise unchanged. The selected Chromium masks
also matched unhinted FreeType 2.13.2 exactly. The table counts exact per-glyph
coverage bytes, including zeros, not page pixels:

| Glyph | Size | main differs | candidate differs | mended | LOST |
|---|---:|---:|---:|---:|---:|
| U+0EB1 | 13px | 24 | 25 | 1 | 2 |
| U+20D0 | 13px | 9 | 8 | 1 | 0 |
| U+20D0 | 16px | 12 | 12 | 0 | 0 |
| U+2422 | 13px | 50 | 42 | 10 | 2 |
| U+2422 | 16px | 68 | 67 | 5 | 4 |

LOST means a byte that main matched exactly and the candidate did not. The
candidate is **rejected** despite improved totals in two rows: strict tests
do not allow any of those losses. U+0EB1 at 16px exceeds the existing matrix
cell and was deliberately excluded, not silently clipped. Separately, a
composite test showed `USE_MY_METRICS` makes FreeType ignore the outer hmtx
perturbation in that example; blindly shifting all composites would be wrong.
The candidate was already restricted to simple glyphs for the table. Full
composite phantom-point behavior, fractional positioning and exact scan
conversion remain future work. No production renderer change is retained, and
these masks do not establish a change to H3 or prove its mismatch is solved.

Reproduce the actual Chromium comparison and saved rejected candidate:

```sh
make -j2 all
python3 -m pip install --target build/python-deps fonttools freetype-py Pillow
# Install the pinned Chromium 131 runtime using the earlier matrix recipe.
PYTHONPATH=build/python-deps python3 tools/real_pages/holdout-01/sidebearing_candidate_check.py
```

The tool copies engine source into `build/`, applies
`rejected_simple_sidebearing.patch` only there, builds both glyph probes,
generates the remapped font and measures the exact Chromium bytes. It exits 1
for any lost matching byte (expected for the rejected candidate), and fails
if the patch cannot apply or any ink exceeds its tile. These isolated cases are not a substitute for the
strict full-RGBA H3 acceptance gate, which remains unmet.

## Isolating glyph-mask compositing from rasterization

On `8e5b25a19ab5871120e26182e2861acef69645ab`, a canvas control embeds the
same DejaVu Sans bytes as the 180-mask matrix (SHA-256
`abdc775b21b1bc470d50c97e790d276f2054b7504e56e5bd3e64f48d68582322`).
HeadlessChrome 131.0.6778.0 paints each of the 15 distinct H3-label letters in
its own 48×48 tile at 13px, integer x and baseline, once per color pair.
The browser loads the webfont before painting; CDP reports the companion span's
custom DejaVuSans. Two independent captures were identical. The compositor
oracle takes unhinted FreeType 2.13.2 coverage, the same mask calibrated
against Chromium in the earlier 180-case matrix, and predicts the engine's
opaque-destination source-over integer arithmetic, including the text path's
rounded `text_alpha * coverage / 255`. A separate executable exercises the
actual `BitmapRenderer` through single-pixel rectangles, with that same text
alpha already folded in, for all 256 coverages and all four color pairs:
**1,024/1,024 RGBA samples match the arithmetic model**. This validates the
unclipped opaque-destination blend operation, not the complete text drawing
or clipping path.

| Text on background | glyphs with any difference | differing pixels | differing RGBA channels | max channel delta |
|---|---:|---:|---:|---:|
| opaque black on white | 0/15 | 0 | 0 | 0 |
| opaque black on `#efefef` | 0/15 | 0 | 0 | 0 |
| opaque `#d42953` on `#315fa2` | 0/15 | 0 | 0 | 0 |
| 50% black on `#efefef` | 13/15 | 173 | 519 | 1 |

Every pixel in every tile is compared as RGBA, including the background;
all measured output was opaque. A one-level mismatch is still a failure:
the strict comparator exits 1 for this four-pair matrix. The 50% control
uses CSS `rgba(0,0,0,0.5)` in Chromium and 128 as the engine's 8-bit source
alpha, not a claim that their internal stages must round identically. Both
positive and negative one-level deltas occurred. The observations do not
identify the exact Chromium rounding stage, and they do not establish a
problem for the H3 opaque text or improve H3: the zero result there isolates
only these embedded-font, integer-origin compositing controls. Shaping,
selection, fractional positioning, rasterization, dialog chrome, clipping,
non-opaque destinations and full-frame comparison remain separate. Production
code and frozen references are unchanged; no renderer change is proposed.

```sh
H=tools/real_pages/holdout-01; R=build/holdout
F=/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf
make -j2 all
python3 -m pip install --target build/python-deps freetype-py Pillow
# Install the pinned Chromium 131 runtime using the earlier matrix recipe.
g++ -std=c++20 -Iinclude "$H/glyph_blend_engine.cpp" \
  $(find build -mindepth 2 -name '*.o' ! -name test_suite.o) -o build/glyph-blend-engine
build/glyph-blend-engine > build/glyph-blend-engine.json
NODE_PATH="$PWD/$R/node/node_modules" LD_LIBRARY_PATH="$PWD/$R/runtime/lib" \
  node "$H/glyph_blend_reference.cjs" "$F" build/glyph-blend.png > build/glyph-blend-browser.json
PYTHONPATH=build/python-deps python3 "$H/test_glyph_blend_compare.py"
# Expected exit 1: any differing RGBA byte is a failure.
PYTHONPATH=build/python-deps python3 "$H/glyph_blend_compare.py" "$F" build/glyph-blend.png \
  --engine build/glyph-blend-engine.json --browser build/glyph-blend-browser.json
```

The controls verify exact synthetic output, a one-byte difference, alpha
mismatch, wrong image dimensions, malformed engine samples and wrong browser
metadata. The comparator checks the source font hash, browser version and
companion span's custom face; companion-span font reporting does not directly
prove canvas font resolution. Strict full-RGBA H3 equality remains unmet.

## Translucent glyph rounding hypotheses

The 50% control above was expanded on baseline
`d00f97393aa96edba516a112ad22106aca0b0203`. The same 15 embedded-font glyphs,
13px integer baseline and x, are rendered in individual 48×48 canvas tiles
by HeadlessChrome 131.0.6778.0 over opaque `#efefef` (black text) and opaque
`#315fa2` (`#d42953` text), with CSS alpha 1, .25, .5 and .75. FreeType
2.13.2 provides the unhinted mask; its opaque controls match all 30 glyph tiles
exactly. The same font bytes and CDP companion-span check as the previous
section are used. Two fresh captures were byte-identical.

The compositor predictions are **hypotheses**, not renderer changes:

* **engine** is the existing two-round opaque-destination formula from #1215,
  with the source alpha converted to an 8-bit byte (255, 64, 128, 191);
* **single-byte** computes source-over directly from that 8-bit alpha and
  coverage and rounds once per output channel;
* **single-CSS** computes the direct expression with the exact CSS fraction
  (1, 1/4, 1/2, 3/4), rounding once per output channel.

All numbers below sum **different RGBA pixels** over 15 isolated glyphs, not
H3 page pixels. Parentheses show `(mended, LOST)` versus the engine formula:
a pixel is mended only if every channel now matches Chromium, and LOST if
every channel matched before but no longer does. The whole tile, including
background, is compared with zero tolerance. All differences observed here
were one level in at least one channel.

| Text / background | CSS alpha | engine differs | single-byte differs (mended, LOST) | single-CSS differs (mended, LOST) |
|---|---:|---:|---:|---:|
| black / `#efefef` | 1 | 0 | 0 (0, 0) | 0 (0, 0) |
| black / `#efefef` | .25 | 148 | 0 (148, 0) | 85 (83, 20) |
| black / `#efefef` | .5 | 173 | 0 (173, 0) | 170 (62, 59) |
| black / `#efefef` | .75 | 97 | 0 (97, 0) | 59 (60, 22) |
| `#d42953` / `#315fa2` | 1 | 0 | 0 (0, 0) | 0 (0, 0) |
| `#d42953` / `#315fa2` | .25 | 147 | 131 (65, 49) | 113 (73, 39) |
| `#d42953` / `#315fa2` | .5 | 283 | 313 (48, 78) | 195 (88, 0) |
| `#d42953` / `#315fa2` | .75 | 180 | 136 (74, 30) | 119 (72, 11) |

The single-byte hypothesis exactly fits this black-on-grey sample, but loses
existing exact matches for every translucent colored pair. Neither hypothesis
matches the colored controls, and single-CSS loses pixels in four of six
translucent rows. A lower total is not equality and does not justify shipping
an arithmetic change. These results do not establish Chromium's internal
algorithm, other fonts, nonopaque destinations, CSS or group opacity, clipping,
fractional positions or the full dialog. In particular the H3 opaque-text
controls do not establish that translucent blending explains its mismatch.
No production source or frozen reference is changed.

```sh
H=tools/real_pages/holdout-01; R=build/holdout
F=/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf
python3 -m pip install --target build/python-deps freetype-py Pillow
# Install pinned Chromium 131 using the earlier matrix recipe.
NODE_PATH="$PWD/$R/node/node_modules" LD_LIBRARY_PATH="$PWD/$R/runtime/lib" \
  node "$H/glyph_alpha_reference.cjs" "$F" build/glyph-alpha.png > build/glyph-alpha-browser.json
PYTHONPATH=build/python-deps python3 "$H/test_glyph_alpha_compare.py"
# Expected exit 1: at least one RGBA pixel differs.
PYTHONPATH=build/python-deps python3 "$H/glyph_alpha_compare.py" "$F" build/glyph-alpha.png \
  --browser build/glyph-alpha-browser.json
```

Exact/negative tests include an RGBA-byte change, wrong dimensions, an
out-of-tile mask and explicit lost-pixel accounting; the reused browser check
verifies the version and custom companion face, not canvas font resolution
directly. Strict full-RGBA H3 equality remains unmet.

## Standalone select baseline controls

A **separate**, static page reduces the H3 paragraph to the same label and
blank-option select, beside an otherwise identical paragraph with a zero-size
baseline-aligned inline-block marker appended immediately after the select.
There are text-only and non-empty selected-option pairs as controls. This is
not the frozen modal: focus, modal centering, upstream scripts, and dialog
layout are absent. It cannot establish the H3 pixel cause. No renderer or
frozen reference was changed.

On baseline `aaa30ff72636cf440bbd431040d009a020de0646`, at 800×600,
Chromium 131.0.6778.0 and the engine each produced two identical runs. Within
each renderer the marker left each measured paragraph, label and select
rectangle unchanged, and its DOM rectangle was zero-sized. Relative to the
paragraph top, blank **and** filled controls measured:

| Observation | Chromium | Engine |
|---|---:|---:|
| paragraph height | 20 | 21 |
| label top / height | 0 / 19 | 1 / 19 |
| select top / height | 1 / 19 | 2 / 19 |
| marker bottom (relative to paragraph top) | 15 | 15.0390625 |

The text-only paragraph was 19px high with its label at top 0 in both.
Chromium's select computed `vertical-align`, `margin-top`, `height`,
`line-height`, `font-size` were `baseline`, `0px`, `19px`, `normal`,
`13.3333px`; the engine's script API returned `baseline`, `0px`, `15px`,
`normal`, `16px`. These are **computed-style API readings**, not proof that
paint/layout used those values. The engine marker reports 15.0390625 for all
three cases even though the label moves by 1px in the select cases; marker
non-perturbation alone does not prove the engine reports its visual baseline
correctly. That inconsistency needs an independent engine baseline/paint
cross-check before any baseline-cause claim or fix. In particular, the
observation does not prove that a missing blank-select line box causes the
height discrepancy: the filled select also differs.

The geometry comparator enforces exact numeric/style equality and rejects
missing, malformed or duplicate observations and perturbing/nonzero-size
markers. It is not a pixel comparator and is expected to exit 1 on the current
pair. It must not replace the strict full-RGBA H3 gate.

```sh
H=tools/real_pages/holdout-01; R=build/holdout
# Install the pinned browser and libraries using the earlier recipe.
NODE_PATH="$PWD/$R/node/node_modules" LD_LIBRARY_PATH="$PWD/$R/runtime/lib" \
  node "$H/select_baseline_reference.cjs" > build/select-reference.txt
make -j2 all
build/litebird --run-script "$H/select_baseline_observe.js" \
  "$H/select_baseline_probe.html" > build/select-engine.txt
python3 "$H/test_select_baseline_compare.py"
# Expected exit 1: current observations differ.
python3 "$H/select_baseline_compare.py" build/select-reference.txt build/select-engine.txt
```

### Paint cross-check of the marker question

An independent check renders the same page with the actual bitmap renderer,
reads paragraph origins from `--dump-layout`, and compares the entire 129×19
RGBA label crop at the same paragraph-relative location. That crop ends
before the select. All six label crops (blank/filled/text-only, with and
without marker) were **exactly equal**, zero differing pixels against the
text-only control. Their label ink is nonempty; viewport, crop boundaries,
paragraph geometry, and unique rows are checked. This is same-engine pixel
comparison, not Chromium equality. It shows that in these controls the
script-reported 1px label-top difference did **not** move the actual label
pixels relative to the paragraph.

The engine display list also reports each `Favorite` text command at its
paragraph's top (absolute y 16, 53, 90, 125, 160, 197), rather than 1px below
it in the select cases. A DrawText position is the top of its text box, not
itself the baseline; all six labels have the same styling. The marker DOM
rectangle thus agrees with the unchanged painted label position in this
sample, while the label's script rectangle does not. This validates the
*relative paint observation* only, not the marker's absolute baseline against
a browser oracle, and does not decide the cause of the 21px line or its H3
impact. It is a reason not to infer a 1px text-paint shift from the DOM label
rectangle alone.

```sh
python3 -m pip install --target build/python-deps Pillow
PYTHONPATH=build/python-deps python3 "$H/test_select_baseline_paint_check.py"
PYTHONPATH=build/python-deps python3 "$H/select_baseline_paint_check.py" build/litebird
```

The paint-check negative controls include an alpha-only pixel change, empty
ink, fractional/out-of-bounds crops and missing/duplicate paragraph boxes.

## Phase 1773 (30 December): glyph coverage is FreeType-exact at integer sizes

[Phase 1773](../phases/1773-glyf-rasterizer-matches-freetype.md)
(taken over by Willet at the person's direction, Dunlin's
diagnostics being the record above) replaces the glyf rasterizer
with FreeType 2.13's own pipeline ported exactly: DivFix/MulFix
scaling, loader component transforms with point matching, the
phantom translation, ftgrays' INT64 cell walker with FT_UDIV
reciprocal divisions, DDA conic flattening, and the cell sweep's
fill-rule rounding. The algorithm was first discovered offline —
a Python port of ftgrays (`glyph_rasterizer_reference.py` in this
directory) was fitted against FreeType's masks, including the
midpoint-rounding question the negative-sum implied midpoints of
`3`, `5`, `@`, `J`, `g` discriminate (arithmetic-shift floor, as
measured against both freetype-py 2.13.2 and a fresh Chromium 131
canvas capture, which agree byte for byte).

Measured on the current tree: the coverage oracle's **481
differing bytes at 13px are now 0**, and 215 glyphs at eight sizes
(10–48px) against FreeType 2.13.2 show **0 differing pixels and 0
dimension mismatches**. The loader half was validated separately
against FreeType's scaled outline points (simple glyphs including
`lsb != xMin` cases, and composites including a nested one) at 0
differing points. Fresh H3 on this tree: **645 / 6,219 / 645**
before/open/after (638 / 6,199 / 638 with the old rasterizer on
the same tree; interaction 6/6). The counts barely move because
the H3 labels are 13.3333px and the painter still rounds bitmap
size and pen x to integers: exact coverage at the wrong size is
still the wrong size. The text-only probe totals 3,710 differing
pixels (was 3,896).

Two measurement knock-ons were absorbed: `decoration_lines`' ink
top now counts any coverage (the ceiling of the outline top),
which is the x-height Chromium answers — suite 1425's 24px
monospace middle-alignment offset returns to the browser's 15.5;
and the CFF/TTF twin suites (995, 1042, 1097) no longer compare
coverage across formats, since CFF still rasterizes through the
edge sampler (hull-vs-extent geometry and coverage sums within
3% stand in; intra-CFF equality is unchanged). The canvas checker
1607 is unmoved (0 LOST, pixel pages identical to main); all 1,464
engine suites and the 114 cross-origin checks pass.

Still open, in order: fractional size and pen phase (the December
experiments were incomplete candidates; on exact coverage they
can be finished against the text-only probe), the CFF cubic path
onto the same converter, native button/select chrome, and the
open dialog's layout differences. Strict full-RGBA H3 equality
remains unmet; no tolerance was relaxed anywhere it was not
already the suite's own budget.

## Phase 1773 continued (same day): fractional size/phase and dialog UA metrics

[Phase 1773](../phases/1773-glyf-rasterizer-matches-freetype.md)
continued: Chromium's fractional rules were measured with canvas
captures against FreeType renders — size is Skia's
`(int)(float32(size) * 64)` (13.3333px → 853/64px), pen x phase is
quarter-pixel quantized round-half-up and applied as an outline
translation, and baseline y is not translated at all (rounded to
integer). The engine's fractional rasterizer matches FreeType at
853/64px across phases 0/16/32/48 with 0 differing bytes (400
masks over 20 glyphs and 5 sizes in the probe; two locked in the
1773 suite).

Fresh H3: **50 / 953 / 50** before/open/after, interaction 6/6.
The closed frames' 50 differing pixels are Dunlin's empty-button
chrome control exactly; with text now exact at fractional size and
phase, nothing else differs outside the button. In the open
frame the dialog border box (253.125, 244.5, 293.734, 111), the
backdrop and the label all match pixel-for-pixel. Getting there
took three UA corrections measured against Chromium computed
styles: `dialog label` margin-right and `button + button`
margin-left (both 5px in the engine's sheet, 0 in Chromium — the
visible gaps are collapsed whitespace), the dialog colour
(explicit black in Blink; the engine's `#222222` had tinted the
border and text), and the select's top margin (1px here, 0 in
Chromium: it compensates this engine's fractional normal
line-height against Blink's integer font metrics so the line
box holding the select is Chromium's 20px, which also makes the
dialog's centred height exact). With those, every layout box in
the dialog matches Chromium's rects to the thousandth.

What remains in the open frame is native painting, not layout or
coverage: select 339 differing pixels, Cancel 283, Confirm 281
(borders, radius and shading at fractional positions), and the
same button chrome in the closed frames (50). The text-only
probe's remaining 2,709 differing pixels (from 3,710 at integer
sizes) are pen-advance drift against Blink's LayoutUnit sums.
Still open: the native chrome painters, the CFF cubic path onto
the ftgrays core, and advance quantization. Strict full-RGBA H3
equality remains unmet; no tolerance was relaxed.
