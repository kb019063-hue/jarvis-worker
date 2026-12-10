# HarfBuzz shaping differential

This is a measurement tool, not a claim that text rendering is correct. It
calls the production `TrueTypeFont::shape_glyphs` through a test-only adapter,
and HarfBuzz through pinned `uharfbuzz`, with exactly the same font bytes.
No engine source is changed. No reference answers come from Litebird.

```sh
python3 -m venv build/shaping-venv
build/shaping-venv/bin/pip install -r tools/shaping/requirements.txt
make shaping-oracle SHAPING_PYTHON=build/shaping-venv/bin/python \
  SHAPING_FONT=/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf
```

Choose an existing TrueType font explicitly. Nothing downloads or substitutes
fonts. The JSON report in `build/shaping-report.json` records the font SHA-256,
both reference-library versions, units per em, direction/script and exact
reference/actual arrays for every case. Use that hash when reproducing a run;
a different font version is a different experiment. Generated reports stay
out of Git. Supply other fonts by rerunning the same command.

Each of 14 cases is a single directional script run. HarfBuzz uses OpenType
font functions, default features, language `und`, and a scale equal to units
per em; Litebird uses kerning and visual RTL for RTL runs. Arrays compare
exactly: glyph ID, x/y advance, x/y offset and source cluster, in font units,
without rounding or tolerance. Missing glyph zero in either output is
**unsupported**, never credited as a match. Empty input is deliberately
included as an adapter check. The cluster is the source-cluster index
HarfBuzz reports under `HB_BUFFER_CLUSTER_LEVEL_MONOTONE_GRAPHEMES`, which is
the index of the codepoint in the run; `placement_signature` deliberately
ignores it so that placement-only equivalence stays a separate measurement.

Exit codes: 0 means every case matches; 1 means a mismatch or unsupported
case; 2 means a missing dependency/font, failed probe, malformed response or
timeout. The full differential is deliberately **not a green CI gate yet**.
CI runs `make shaping-oracle-self-test`: mutation controls detect every array
field, count and order. That checks the comparator, not engine conformance.

## First measurement (2026-11-20)

DejaVuSans.ttf SHA-256
`abdc775b21b1bc470d50c97e790d276f2054b7504e56e5bd3e64f48d68582322`,
uharfbuzz 0.52.0 / HarfBuzz 12.1.0: **8 exact matches, 5 mismatches, 1
unsupported**; exit 1. The unsupported case is Devanagari (this font lacks
coverage), not a measurement of Indic shaping correctness.

Matches: empty, Latin, kerning, ligatures, Greek, Cyrillic, Hebrew without
marks, Arabic without marks. Differences:

- Combining Latin: HarfBuzz composes `a + acute` into one glyph; Litebird
  emits a base and positioned mark. Different sequences need not mean
  different painted pixels.
- Marked Hebrew: glyph order and positioning differ.
- Marked Arabic: marks appear on different sides of their bases in output
  order, with compensating offsets. This can represent the same placement.
- Arabic ZWNJ/ZWJ: HarfBuzz emits an invisible zero-advance space for the
  control; Litebird drops it. This is an output-contract difference, not
  proof of a visible joining defect.

## Absolute placement diagnostic

Each case now also carries `placement` in the JSON report. Starting at pen
`(0, 0)`, a glyph's origin is `pen + offset`, then the pen moves by its
advance. We compare sorted **multisets** of `(glyph ID, origin x, origin y)`
and the final pen in both axes, exactly in font units. Multiplicity is kept.
Sorting deliberately ignores draw order: this is not a compositing test.

Only nonzero glyph IDs whose HarfBuzz font extents have both width and height
zero can be omitted, and only when both advances are also zero. Unknown
extents are not treated as empty. `.notdef` never disappears. The report lists
the verified blank IDs; their original records remain in the raw arrays.

On the same font/hash above: **11 same-placement, 2 different-placement,
1 unsupported**. Of the five raw differences:

- Marked Arabic has identical glyph origins and terminal pen despite its
  different mark order and offsets.
- ZWNJ/ZWJ have identical placement after dropping verified blank,
  zero-advance glyphs. Visible glyphs are not discarded.
- Marked Hebrew has a genuine origin disagreement: glyph 1305 is at
  `(3081, 0)` in HarfBuzz and `(3208, 0)` in Litebird, **127 font units**
  apart. Both runs end at `(4532, 0)`. This narrows the investigation to a
  mark's placement, not merely a reordered output list.
- Combining Latin remains different: composition changes the glyph IDs and
  count, so absolute origins alone cannot establish visual equivalence.

No raw mismatch is hidden or turned into a passing baseline. Exit codes still
use the strict raw comparison. `same-placement` means only equal glyph IDs,
origins and terminal pen under the stated blank-glyph rule, not equal pixels,
paint order, clusters, caret behavior or correctness of either engine.

The self-test covers compensating mark reordering, zero-advance blank removal,
changed glyph IDs and both offsets/advances, duplicate marks, terminal advance,
vertical pen accumulation, nonblank zero-advance glyphs, `.notdef`, and empty
runs. These controls run in the existing CI self-test step without HarfBuzz.

## Limits

No bidi paragraph algorithm, fallback, CSS layout, rasterization, language
selection, feature switches or variable-font axes are tested. Source-cluster
correspondence is compared since Phase 547 (`cluster_diagnostic.py`), but only
as the index the engine reports: caret affinity, selection semantics and
cluster-level hit testing are not exercised. The small hand-selected corpus is
a starting point, not broad
script coverage. A font lacking a script cannot test that script. Run with
additional covered fonts before drawing conclusions about Indic or other
scripts. Engine fixes, broader font fixtures and visual equivalence checks
are separate work.

## Hebrew discrepancy reduced to three codepoints

Run the diagnostic with the same CLI and font as the main comparator:

```sh
build/shaping-venv/bin/python tools/shaping/hebrew_diagnostic.py \
  --font /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf \
  --output build/hebrew-report.json
```

On the DejaVu Sans hash above, four of five cases have the same placement.
The failing minimal input is **U+05E9 U+05B8 U+05C1** (SHIN, QAMATS, SHIN
DOT). Qamats (glyph 1305) has absolute x=0 in HarfBuzz and x=127 in
Litebird. Removing either mark makes placement agree. Swapping the marks to
**U+05E9 U+05C1 U+05B8** also makes placement agree. HarfBuzz produces the
same output for both mark orders, whereas Litebird changes its placement.
The two strings are canonically equivalent (combining classes 18 and 24).
This establishes an order-sensitive shaping discrepancy, not just an RTL
output-array convention or an advance-width disagreement.

Source inspection points to the interaction of mark ordering and attachment:
`shape_glyphs` passes the input order into substitutions/positioning, resolves
mark attachment chains, then reorders RTL clusters. This investigation does
not isolate a particular lookup as the sole cause, nor prove that sorting by
canonical combining class would fix it (the failing input is already in
that order). A Hebrew-specific preprocessing/attachment investigation is
needed before changing the engine. These five probes preserve the evidence
for that separate fix; no engine behavior or expected answer was changed.

### Phase 200 follow-up

The fixed-position Hebrew ordering repair makes all five reduced cases agree
in absolute placement (the earlier measurements above are the before state).
Add `--permutations` to `hebrew_diagnostic.py` for the 12-case permutation
corpus: qamats/shin-dot/dagesh in all orders after SHIN and BET. On the same
font, placement improves from 4/12 to 12/12; raw sequence differences remain
visible and may still make the command exit 1. Full details and remaining
limits: `docs/phases/200-hebrew-mark-order.md`.

## Shared-rasterizer ink diagnostic

`ink.py` takes an existing shaping report and renders **both recorded runs**
through the same FreeType face. It asks whether different glyph representations
produce the same grayscale coverage and terminal advance at selected sizes.
It does not run Litebird's rasterizer, compare browser screenshots, or certify
text selection/caret behavior. A common rasterizer can hide its own defects;
this is a shaping-output comparison, not an independent rasterizer oracle.

```sh
build/shaping-venv/bin/pip install -r tools/shaping/requirements-ink.txt
# First run compare.py as above, retaining its report even when it exits 1.
build/shaping-venv/bin/python tools/shaping/ink.py \
  --report build/shaping-report.json \
  --font /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf \
  --sizes 16 32 64 --output build/shaping-ink.json
python3 tools/shaping/test_ink.py
build/shaping-venv/bin/python tools/shaping/test_ink.py \
  --font /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf
```

The font hash and units per em must match the source report. The checked bytes
are passed directly to FreeType. The output records the font hash, source-report
content hash, FreeType and binding versions, source HarfBuzz versions, sizes,
coverage differences, ink bounds and terminal pens. A different FreeType version
is a different experiment. Optional dependency: `freetype-py==2.5.1`; its native
FreeType must also be available (this run reports 2.13.2).

Policy: no hinting or embedded bitmaps, normal 8-bit grayscale masks. Sum pen
positions in font units, round each absolute glyph origin once to 26.6 pixels
(ties away from zero), retain fractional translations, and composite masks in
run order using integer source-over coverage. The sparse canvas has no viewport
clipping or per-run recentering. Final advances are compared in font units, so
blank-space width errors cannot pass just because both masks are empty. A
missing glyph in either run is unsupported even when both .notdef masks agree.
Exit 0: all cases match ink and advance; 1: difference or unsupported; 2: input,
font, dependency or rendering error. Original reports and their strict failures
are never rewritten. This optional diagnostic is not a CI conformance floor.

### Measurement after the Hebrew fix

DejaVu Sans hash recorded above, HarfBuzz 12.1.0, FreeType 2.13.2,
freetype-py 2.5.1: 14 cases at each of 16, 32 and 64 px.

- 12 cases match ink and advance at every size (36 matching case/size pairs).
- The `combining` case differs at each size: **11 / 24 / 49 changed pixels**.
- Devanagari remains unsupported (3 case/size pairs), never counted as a match.

Thus the composed/decomposed Latin output difference is not pixel-identical
under this rendering policy. This does not establish a visible browser defect,
a normalization fix, or a perceptual severity: differences can involve outline
construction, placement quantization and antialiasing as well as positioning.
The raw and placement reports remain the evidence for investigating those.

Controls: hand-computed source-over values and stride/negative-coordinate tests;
changed/missing/shifted coverage, invalid glyph IDs and fields; actual FreeType
identity, missing glyph, half-em shift, advance-only change and .notdef tests;
and rejection of a font hash mismatch. The integration test is explicit and
fails if the font or FreeType is missing; it does not silently skip coverage.

## Font-unit outline diagnostic: reduce the Latin difference

The ink result above is not solely a pixel-rounding effect. With the same
DejaVu Sans hash, HarfBuzz 12.1.0 and FreeType 2.13.2, the reduced input
`a + U+0301` has identical base contours and terminal advance (1255 units),
but the acute's four-point contour is translated **10 font units left** in
Litebird's run. HarfBuzz's contour bounds are `(453,1262)..(932,1638)`;
Litebird's are `(443,1262)..(922,1638)`. Their translation-independent shape
hashes agree. Litebird also has a one-point degenerate contour; the diagnostic
deliberately retains it rather than assuming every contour paints ink.

`latin_diagnostic.py` isolates five inputs: plain `a`, precomposed `á`,
decomposed `a + acute`, `x + dot below + acute`, and the original combined
string. Only the decomposed `a` and original string disagree. The ink diagnostic
reproduces exactly the earlier 11/24/49 changed pixels for both at 16/32/64 px;
the other three match at each size. This is a statement about the specified
font, not a universal rule that a font's separately positioned mark and its
precomposed glyph must have identical outlines.

```sh
# The same optional FreeType requirements as ink.py.
build/shaping-venv/bin/python tools/shaping/latin_diagnostic.py \
  --font /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf --output build/latin.json
build/shaping-venv/bin/python tools/shaping/outlines.py \
  --font /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf \
  --report build/latin.json --output build/latin-outlines.json
build/shaping-venv/bin/python tools/shaping/ink.py \
  --font /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf \
  --report build/latin.json --output build/latin-ink.json
python3 tools/shaping/test_outlines.py
build/shaping-venv/bin/python tools/shaping/test_outlines.py \
  --font /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf
```

The first three commands intentionally exit 1 on differences. No original
report is modified. Outline exit 2 is an input/dependency error; missing glyphs
are unsupported and never pass by matching .notdef shapes.

`outlines.py` verifies font SHA-256 and units per em, loads those exact bytes,
and asks FreeType for unhinted, unscaled, expanded outlines. It adds the recorded
pen and offset in font units, before any pixel quantization. It compares a
multiset of contours, preserving duplicates, point tags (on/conic/cubic),
winding and fill-rule flags while ignoring only the cyclic start of a contour.
JSON preserves every unmatched point, its control-point bounds (not exact
Bezier ink bounds), and a translation-independent shape hash. Terminal advances
are compared separately, and reference versions and source-report hash recorded.

Limits: matching contour multisets does **not** guarantee equal pixels. Glyph
grouping, draw order and overlap compositing are not compared. Different Bezier
representations can describe the same curve and still fail this strict test.
FreeType expands composites and supplies both outlines; this is not independent
verification of its outline parser, nor of Litebird's rasterizer. Arbitrary
font/case resource usage is not benchmarked. General normalization and a
font-independent engine repair remain separate work; no font-specific 10-unit
adjustment belongs in the engine.

### Phase 234: adjacent Latin composition repair

The earlier Latin measurements remain the before state. The engine now consults
Unicode's canonical composition pairs for adjacent Latin input and substitutes
only a composite present in the current face. On the recorded DejaVu Sans hash,
the five-case Latin reducer now gives **5/5 exact raw matches**, and all 15 ink
case/size pairs match with zero changed pixels. The 14-case corpus gives 9 raw
matches, 4 raw differences and 1 unsupported; all 13 supported cases match
absolute placement. Full normalization is not claimed. Coverage guards,
synthetic tests, reproducible commands and remaining limitations are in
`docs/phases/234-latin-font-aware-composition.md`.

## Missing-composite coverage probe (Phase 240)

Create a local test font with only three cmap mappings removed. Outlines and
positioning tables remain intact. Do not distribute it as the original font.
Generated fonts and reports belong in ignored `build/`.

```sh
build/shaping-venv/bin/pip install fonttools==4.61.1
build/shaping-venv/bin/python - <<'PY'
from fontTools.ttLib import TTFont
f = TTFont('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf', recalcTimestamp=False)
for table in f['cmap'].tables:
    if table.isUnicode():
        for cp in (0x00e1, 0x00e5, 0x01fb):
            table.cmap.pop(cp, None)
f.save('build/dejavu-missing-composites.ttf')
PY
build/shaping-venv/bin/python tools/shaping/decomposition_diagnostic.py \
  --font build/dejavu-missing-composites.ttf --output build/decomposition.json
```

Using the source DejaVu Sans hash recorded above and HarfBuzz 12.1.0, Phase 240
changes seven raw comparisons from 3 matches / 1 mismatch / 3 unsupported to
**5 matches / 2 mismatches / 0 unsupported**. Exact generated font bytes are
identified in the JSON report. Missing á and å now match; ǻ decomposes but
retains a positioning disagreement also present for explicit a + ring + acute:
Litebird's acute y-offset is 649, HarfBuzz's is 0. The latter input already
failed before the fix. The command correctly exits 1; do not interpret absence
of .notdef as correct positioning. A build of the parent can be selected with
`--probe` for the before run. The existing 14-case corpus remains unchanged.

Scope: missing Latin codepoints only, canonical mappings only, complete
same-face coverage required. No changes to fallback-face selection, existing
composite glyphs, other scripts, normalization ordering or stacked-mark GPOS.

### Phase 250: the two stacked-mark mismatches are repaired

The Phase 240 before/after figures above are historical. The engine had grouped
GPOS by lookup type, forcing mark-to-mark last regardless of the font's order.
Executing the active lookup sequence in order changes the seven-case missing-
composite diagnostic from **5/7 to 7/7 exact matches** with HarfBuzz 12.1.0.
For both ring/acute spellings the acute y-offset is now 0 rather than 649.
The font construction and diagnostic commands are unchanged; there is no
allowed-failure baseline. The broader 14-case corpus and 12 Hebrew placement
controls are unchanged. Details: `docs/phases/250-gpos-lookup-order.md`.

## Latin canonical ordering and blocking (Phase 266)

`mark_order_diagnostic.py` uses the same CLI as `compare.py`. Eight inputs pair
acute/dot-below and acute/cedilla orders, test equal-class blocking, and compare
uncomposable x with reordered marks. On the recorded DejaVu Sans and HarfBuzz
12.1.0 the repair improves exact matches from **5/8 to 8/8**; DejaVu Serif also
matches all eight after the change. Use `--probe` to select a before binary.

```sh
build/shaping-venv/bin/python tools/shaping/mark_order_diagnostic.py \
  --font /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf --output build/mark-order.json
```

The original corpus and its raw RTL differences remain unchanged. This is
ordering and blocking for marks following Latin starters, not full NFC:
supported composites are not decomposed to interleave a following mark,
leading mark runs and other scripts are unchanged. Details and test controls
are in `docs/phases/266-latin-mark-order.md`.

## Supported composites before following marks (Phase 270)

`supported_composite_diagnostic.py` uses the same
CLI as the other shaping probes. It compares á/å/ê followed by dot below with
the corresponding explicit component sequences, plus equal-class and standalone
controls. On the recorded DejaVu Sans with HarfBuzz 12.1.0: **5/8 → 8/8 exact
matches** after covered recursive decomposition before a following Latin mark.
DejaVu Serif also matches all eight. The standard corpus remains unchanged.

```sh
build/shaping-venv/bin/python tools/shaping/supported_composite_diagnostic.py \
  --font /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf --output build/supported.json
```

If even one leaf is absent from the face, expansion is rejected and the original
is kept. Standalone supported composites and class-zero boundaries remain intact.
No full-NFC, other-script or browser-pixel claim: details and regression controls
are in `docs/phases/270-supported-latin-composites.md`.

## Leading Latin-resolved marks (Phase 279)

`leading_marks_diagnostic.py` uses the same CLI as `compare.py`. It checks
leading acute/dot-below and three-class spans, equal classes, a following Latin
letter, and marks after a space, ZWNJ and explicit dotted circle. With the
recorded DejaVu Sans and HarfBuzz 12.1.0, exact matches improve **2/8 → 8/8**;
placement matches improve 7/8 → 8/8. DejaVu Serif also matches all eight after
the change. HarfBuzz inserts no dotted circle for these Latin probes.

```sh
build/shaping-venv/bin/python tools/shaping/leading_marks_diagnostic.py \
  --font /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf --output build/leading.json
```

Only spans resolved to Latin are affected. Class-zero and script boundaries
still stop ordering, and equal classes stay stable. Other scripts, alternate
partial decomposition and source clusters remain open. Details are in
`docs/phases/279-leading-marks.md`.

## Arabic mark placement and composite targets (Phase 292)

`arabic_marks_diagnostic.py` extends the ordinary strict comparator with 23
Arabic probes: mark ligatures, joining, lam-alef, controls and decomposed or
precomposed Arabic starters. `--matrix` instead runs all 486 pairs of nine
marks on six bases. It retains raw and placement reports and exits 1 for any
raw mismatch or unsupported case. For DejaVu Sans and HarfBuzz 12.1.0, the
repair improves same-placement results **18/23 → 23/23** and **360/486 →
484/486**; exact raw selected results move 4/23 → 5/23. Remaining raw
mismatches cannot be called exact conformance.

```sh
build/shaping-venv/bin/python tools/shaping/arabic_marks_diagnostic.py \
  --font /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf --output build/arabic.json
build/shaping-venv/bin/python tools/shaping/arabic_marks_diagnostic.py --matrix \
  --font /usr/share/fonts/truetype/dejavu/DejaVuSans.ttf --output build/arabic-matrix.json
```

Sans Bold also reaches 23/23 placements. See `docs/phases/292-arabic-mark-placement.md`
for exact hashes, before/after data, synthetic tests and limitations.

## Arabic GDEF mark advances in monospaced faces (Phase 432)

`DejaVuSansMono.ttf` gives combining marks a `1233`-unit `hmtx` advance and
includes no `SinglePos` zeroing lookup under `arab`, relying on the Arabic
shaper's late `GDEF` mark-zeroing pass (`ZERO_WIDTH_MARKS_BY_GDEF_LATE`).
Zeroing `GDEF` class-3 mark advances in `arab` runs after `GPOS`/legacy `kern`
and before Stage 4a/4b attachment resolution improves `DejaVuSansMono.ttf`
same-placement results against HarfBuzz 12.1.0 from **10/11 → 11/11** on
`compare.py`, **5/23 → 23/23** on `arabic_marks_diagnostic.py`, and **0/384 →
358/384** on supported `--matrix` pairs (`102` unsupported lacking `U+0670`;
`DejaVuSansMono-Bold.ttf` reaches `23/23` and `368/384`). Raw RTL within-cluster
order differences (`18/23`), Arabic modified-class ordering (`2` matrix cases),
and unattached mark origins on unanchored `U+0622`/`U+0623`/`U+0625` composites
(`24` Mono matrix cases) remain open; see `docs/phases/432-arabic-mark-advances.md`.

## Arabic mark ordering and pre-mark decomposition (Phase 442)

Extending covered canonical decomposition before following marks to `arab`,
ordering `arab` mark spans by OpenType modified combining classes (`CCC 27..32
-> 28..33`, `33 -> 27`) plus UTR #53 Modifier Combining Mark promotion (`220 ->
25`, `230 -> 26`), and carrying those effective classes into canonical pair
composition resolves the remaining Arabic mark-ordering differences before
`GSUB`. `--ordering` on `arabic_marks_diagnostic.py` runs 16 targeted MCM,
non-MCM blocking, shadda/tanwin `ccmp`, and precomposed-starter probes. Against
HarfBuzz 12.1.0 on `DejaVuSans.ttf` and `DejaVuSans-Bold.ttf`, same-placement
matches improve **484/486 → 486/486** on `--matrix` and **3/16 → 16/16** on
`--ordering` (`DejaVuSansMono-Bold.ttf` improves **368/384 → 370/384** and
**8/16 → 15/16**). Raw RTL within-cluster `[base, mark]` vs `[mark, base]`
order (and unattached zero-advance mark origins on unanchored `DejaVuSansMono`
composites) remains open; see `docs/phases/442-arabic-mark-ordering.md`.

## RTL mark order and attachment offset propagation (Phase 467)

Replacing the LTR-compensated `(j, i)` advance subtraction + cluster-preserving
RTL reversal in `TrueTypeFont::shape_glyphs` with HarfBuzz's RTL `(j, i]`
attachment offset propagation followed by full `std::reverse(run.begin(),
run.end())` (and aligning `FontRenderer::shape_text` `pre_reversed` odd-level
Bidi runs so RTL faces reverse inside `shape_glyphs`) emits `[mark_k, ...,
mark_1, base]` in visual RTL order while preserving every anchored mark's visual
origin and drawing unattached zero-advance marks at their following base's
origin. Against HarfBuzz 12.1.0 (`uharfbuzz` 0.52.0), exact raw `match` reaches
**13/13** supported `compare.py` cases on `DejaVuSans.ttf`/`DejaVuSans-Bold.ttf`
(`11/11` on `DejaVuSansMono.ttf`/`DejaVuSansMono-Bold.ttf`), **5/5** and
**12/12** on `hebrew_diagnostic.py` (default and `--permutations`), and
**23/23**, **16/16**, and **486/486** (**384/384** supported on Mono/Mono-Bold)
on `arabic_marks_diagnostic.py` (default, `--ordering`, and `--matrix`),
eliminating all `26` `DejaVuSansMono.ttf` and `14` `DejaVuSansMono-Bold.ttf`
unanchored-mark origin differences (`0` changed pixels at 16/32/64 px in
`ink.py`); see `docs/phases/467-rtl-mark-order-and-origins.md`.

## Hebrew normalization, cantillation/meteg ordering, presentation-form fallback, and CGJ (Phase 476)

Extending `kTagHebr` shaping in `TrueTypeFont::shape_glyphs` to match HarfBuzz's
`_hb_ot_shaper_hebrew` and `_hb_ot_shape_normalize`:

1. Covered canonical decomposition of missing or mark-followed Hebrew composites
   (`U+FB1D`, `U+FB1F`, `U+FB2A..U+FB4E`, with 1-step `FB2A`/`FB2B` fallback on
   `FB2C`/`FB2D`; compatibility ligature `U+FB4F` stays intact) and suppression
   of canonical pair recomposition when the font has an explicit `hebr` `GPOS`
   `mark` lookup;
2. Unified mark-span ordering across all `hebr` marks (`CCC 10..26` mapped to
   `{22, 15, 16, 17, 23, 18, 19, 20, 21, 14, 24, 12, 25, 13, 10, 11, 26}` plus
   cantillation `CCC 220`/`222`/`228`/`230`/`232` and non-Hebrew combining
   marks) followed by `reorder_marks_hebrew` (`[patah/qamats, sheva/hiriq,
   meteg/CCC220] -> [patah/qamats, meteg/CCC220, sheva/hiriq]`);
3. `gpos_tag = 'hebr'` script guard (refusing `DFLT` `GPOS` fallback on Hebrew),
   `compose_hebrew` presentation-form synthesis (`FB1D`, `FB1F`, `FB2A..FB4E`)
   when `!has_hebrew_gpos_mark`, and `ZERO_WIDTH_MARKS_BY_GDEF_LATE`;
4. Default-ignorable (`U+034F` `CGJ`, `U+061C` `ALM`, `U+200B..U+200F`, etc.)
   zero-advance space hiding, `GPOS`/`kern` skipping, and `CGJ` pre-mark
   decomposition + selective `GSUB` blocking when `CGJ` prevented mark
   reordering.

`hebrew_diagnostic.py --extended` adds 24 probes covering non-Hebrew `CCC
220`/`230` + `U+FB1E` ordering, `reorder_marks_hebrew` swaps and controls,
standalone vs mark-followed presentation forms (`FB1D`, `FB1F`, `FB2A`, `FB2C`,
`FB30`, `FB4B`, `FB4F`), and `U+034F` `CGJ` barriers. Against HarfBuzz 12.1.0 on
`DejaVuSans.ttf` (`abdc775b...`) and `DejaVuSans-Bold.ttf` (`0d977336...`),
`--extended` improves from **9/24 → 24/24** exact raw `match` (**16/24 →
24/24** `same-placement`, `exit 0`), with **72/72** `ink.py` case/size pairs
matching at 16/32/64 px (`0` changed pixels). Without `hebr` `GPOS`,
`compose_hebrew` matches HarfBuzz glyph IDs, while geometric bounding-box
fallback positioning (`_hb_ot_shape_fallback_mark_position`) remains unimplemented;
see `docs/phases/476-hebrew-normalization-and-cgj.md`.

## General OpenType normalization and alternate partial decomposition (Phase 501)

Generalizing `TrueTypeFont::shape_glyphs` normalization to match HarfBuzz's
`_hb_ot_shape_normalize` (`COMPOSED_DIACRITICS`), `hb_ucd_decompose`,
`_hb_modified_combining_class`, and `_hb_ot_shaper_thai` across non-Indic
scripts (`grek`, `cyrl`, `kana`, `thai`, `lao `, `armn`, `geor`, `syrc`,
`thaa`, `nko `, `latn`, `arab`, `hebr`, and `Common`-resolved starters):

1. Exact Unicode 17.0 1-step binary `(a, b)` canonical decomposition across all
   `2,081` `kCanonDecomp` entries (`kComposePairs` prefix folding plus the `29`
   `CompositionExclusions` singletons and 3-leaf Hebrew/Musical entries), with
   HarfBuzz's `shortest = true` 1-step short-circuit on missing standalone
   composites and `has_a` partial decomposition fallback when leaf marks are
   absent;
2. Per-run cluster scanning (`script != kTagDev2`) that preserves standalone
   1-codepoint covered marks (`U+0341`, `U+0344`) while decomposing all members
   (bases and decomposable marks `U+0340`, `U+0341`, `U+0343`, `U+0344`) in
   multi-codepoint clusters without variation selectors;
3. Shared `modified_combining_class` (`CCC 10..26` Hebrew, `27..33` Arabic,
   `84 -> 4` / `91 -> 5` Telugu, `103 -> 3` Thai, `130 -> 132` / `132 -> 131`
   Tibetan, `0x0F39 -> 127`, `0x0FC6`/`0x1A60 -> 254`), `Common`-starter
   recomposition (`=\u0338 -> ≠`, `<\u0338 -> ≮`, `\u2190\u0338 -> ↚`), and
   `ZERO_WIDTH_MARKS_BY_GDEF_LATE` for `thai` and `lao `.

`normalization_diagnostic.py` (`30` default cases covering Greek polytonic,
Cyrillic, Latin decomposable marks, and `Common` math overlays, plus `--with-lao`
adding `2` Lao mark-ordering cases) improves from **5/30 → 30/30** (**6/32 →
32/32** with `--with-lao`) on `DejaVuSans.ttf`, **5/30 → 30/30** on
`DejaVuSans-Bold.ttf`, **5/30 → 30/30** (`8` `.notdef` eliminated) on
`DejaVuSerif.ttf`, and **4/30 → 30/30** (**4/32 → 32/32** with `--with-lao`,
`8` `.notdef` eliminated) on `DejaVuSansMono.ttf`, with `0` changed pixels at
16/32/64 px in `ink.py`. Indic (`dev2`) two-part matra reordering, algorithmic
Hangul normalization, and public source clusters remain separate; see
`docs/phases/501-general-opentype-normalization.md`.

## Thai and Lao SARA AM and legacy PUA shaping (Phase 513)

Implementing HarfBuzz's `_hb_ot_shaper_thai` (`hb-ot-shaper-thai.cc` and
GDEF-less mark width/offset handling in `hb-ot-shape.cc`) in
`TrueTypeFont::shape_glyphs`:

1. `preprocess_text_thai` across `thai` and `lao ` script runs before
   `_hb_ot_shape_normalize`: decomposes `SARA AM` (`U+0E33`, `U+0EB3`) into
   `NIKHAHIT` (`U+0E4D`, `U+0ECD`) + `SARA AA` (`U+0E32`, `U+0EB2`) and shifts
   the `SARA AM`-derived `NIKHAHIT` backwards across contiguous preceding
   above-base marks (`(u & ~0x0080)` in `0x0E31`, `0x0E34..0x0E37`, `0x0E3B`,
   `0x0E47..0x0E4E`);
2. `do_thai_pua_shaping` on `thai` runs when no explicit `'thai'` `ScriptRecord`
   exists in `GSUB`: runs HarfBuzz's `4 x 3` above-state (`T0..T3`) and `3 x 3`
   below-state (`B0..B2`) machines across consonant classes (`NC`, `AC`, `RC`,
   `DC`, `NOT_CONSONANT`) and mark classes (`AV`, `BV`, `T`), remapping `SD`,
   `SDL`, `SL`, and base `RD` actions to covered Windows (`U+F700..U+F71A`) or
   Macintosh (`U+F884..U+F89E`) PUA glyphs while preserving each slot's
   pre-PUA `prop_cp` Unicode properties through normalization;
3. `ZERO_WIDTH_MARKS_BY_GDEF_LATE` fallback mark synthesis and GPOS-less offset
   compensation on `thai` and `lao `: synthesizes `MARK` (`kSynthesizedMarkBit`)
   from non-default-ignorable `Mn` codepoints (including `U+0ECE` `LAO YAMAKKAN`)
   when `GDEF` lacks `GlyphClassDef`, and subtracts `x_advance` / `y_advance`
   from `x_offset` / `y_offset` when zeroing Thai/Lao marks on faces without a
   `GPOS` table.

`thai_lao_diagnostic.py` (`20` default Lao `SARA AM` cases across all four
DejaVu faces, `--extended` adding `4` Sans-only ligature/pre-base cases, and
`--synthetic-thai-pua` / `--synthetic-thai-mac-pua` testing `16` Thai `SARA AM`,
PUA `SD`/`SDL`/`SL`/`RD`, and post-PUA mark-reordering cases) improves from
**2/20 → 20/20** default (**2/24 → 24/24** `--extended`) exact raw `match` and
`same-placement` on `DejaVuSans.ttf` (`51/60` and `63/72` `ink.py` diffs → `0`)
and `DejaVuSans-Bold.ttf` (`6/60` and `15/72` `ink.py` diffs → `0`), **2/20 →
20/20** on `DejaVuSansMono.ttf` and `DejaVuSansMono-Bold.ttf` (`54/60` `ink.py`
diffs → `0`), and **0/16 → 16/16** (`48/48` `ink.py` pairs with `0` changed
pixels) on both Windows and Macintosh synthetic Thai PUA faces; see
`docs/phases/513-thai-lao-shaping.md`.

## OpenType Hangul syllable, jamo, and tone-mark shaping (Phase 534)

Implementing HarfBuzz's `_hb_ot_shaper_hangul` (`hb-ot-shaper-hangul.cc`,
`NORMALIZATION_MODE_NONE`, `ZERO_WIDTH_MARKS_NONE`) in `FontRenderer`:

1. `'hang'` (`kTagHang`) script itemization across all 14 Unicode
   `Script=Hangul` blocks (`U+1100..U+11FF`, `U+302E..U+302F`,
   `U+3131..U+318E`, `U+3200..U+321E`, `U+3260..U+327E`, `U+A960..U+A97C`,
   `U+AC00..U+D7A3`, `U+D7B0..U+D7C6`, `U+D7CB..U+D7FB`, `U+FFA0..U+FFDC`),
   plus 1-glyph-scoped `ljmo` / `vjmo` / `tjmo` / `calt` feature masks in both
   `GSUB` and `GPOS` with `calt` cleared specifically on conjoining jamo
   (`isL || isV || isT`);
2. `preprocess_text_hangul` before Round 1 normalization: font-aware `<L,V>` /
   `<L,V,T>` and `<LV,T>` composition to `U+AC00..U+D7A3`, fallback
   decomposition of missing `<LV>`/`<LVT>` or `<covered LV, T>` and Old Hangul
   jamo sequences with `ljmo`/`vjmo`/`tjmo` tags (including visible Hangul
   fillers `U+115F`, `U+1160`, `U+3164`, `U+FFA0`), and Middle Korean
   `U+302E`/`U+302F` spacing rotation + `U+25CC` dotted-circle insertion;
3. `NORMALIZATION_MODE_NONE` (`always_short_circuit` in Round 1, Round 2 CCC
   mark sorting, no Round 3 recomposition) and `ZERO_WIDTH_MARKS_NONE` on
   `kTagHang`.

`hangul_diagnostic.py` (`24` default hybrid `'hang'` cases, `12`
`--zero-width-tones` cases, and `8` `--dflt-no-dotted-circle` cases) improves
from **3/24 → 24/24**, **1/12 → 12/12**, and **2/8 → 8/8** exact raw `match`
and `same-placement` against HarfBuzz 15.0.0 (`uharfbuzz` 0.57.0), with
**132/132** `ink.py` case/size pairs (`72/72`, `36/36`, `24/24` at 16/32/64 px)
reaching `same-ink-and-advance` (`0` changed pixels); see
`docs/phases/534-hangul-shaping.md`.

## OpenType public source-cluster indices (Phase 547)

Publishing `HB_BUFFER_CLUSTER_LEVEL_MONOTONE_GRAPHEMES` clusters from
`TrueTypeFont::shape_glyphs` and `FontRenderer::shape_text`:

1. `uint32_t cluster` on `TrueTypeFont::PositionedGlyph` (the 0-based index of
   the source codepoint in the vector given to `shape_glyphs`) and on
   `FontRenderer::ShapedGlyph` (the 0-based UTF-8 byte offset in the caller's
   original string, across multi-byte UTF-8, ligatures, fallback runs, visual
   RTL and `pre_reversed` Bidi runs);
2. `hb_form_clusters` on the two Unicode 17.0 tables `kGraphemeContinuationRanges`
   (`331` ranges of `Mn`/`Mc`/`Me`, `U+1F3FB..U+1F3FF`, `U+FF9E..U+FF9F`,
   `U+E0020..U+E007F`, `U+E0100..U+E01EF`) and `kExtendedPictographicRanges`
   (`156` ranges) applied per script slice before `preprocess_text_hangul` /
   `preprocess_text_thai`, with `U+200C` keeping its own cluster;
3. `merge_slot_clusters` (`hb_buffer_t::merge_clusters_impl`) through `GSUB`
   `Multiple` 1→N and 1→0, `Ligature`, both preprocessors, normalization Rounds
   1–3 (including HarfBuzz's stable insertion sort in Round 2), the Arabic MCM
   promotion, and the RTL reversal.

The probe emits six fields, `[glyph, x_advance, y_advance, x_offset, y_offset,
cluster]`, and `compare.py` compares all six; `ink.py`, `outlines.py` and
`test_ink.py` accept five- and six-field rows and reject a negative or absurd
cluster. `cluster_diagnostic.py` adds `20` DejaVu multi-script cases
(ligatures with intervening/trailing marks and joiners, combining sequences,
Greek polytonic, Cyrillic, Hebrew/Arabic RTL, `ZWNJ` vs `ZWJ` versus MCM
reordering, Lao `SARA AM`) and `--synthetic`, `16` cases against a synthetic
`GSUB` face. They improve from **3/20 → 20/20** and from **exit 1 → 16/16**,
`compare.py` from **1/13 → 13/13** on `DejaVuSans.ttf` and
`DejaVuSans-Bold.ttf`, and all `292/292` supported cases across the six
differentials agree on all six fields with `ink.py` **60/60** and `outlines.py`
**20/20** unchanged; see `docs/phases/547-opentype-source-clusters.md`.


## Devanagari extension itemization (Phase 753, finding 753)

This is **not** an upgrade to general Indic syllable shaping, nor does it
reclassify the older diagnostic's unsupported Devanagari cases as matches.
`tests/font/753-make-devanagari-extension-fixtures.py` independently enumerates
Unicode 17 Script=Devanagari with Node 22 (cross-checking fontTools), and emits
three Ahem-derived fonts plus `753-devanagari-extension-oracle.json`. All **42**
extension characters are witnessed by a Dev2-only `ccmp` substitution; **19**
extension marks also have named and configured-installed fallback contracts.
Three controls retain ordinary, Latin/Inherited and basic-Devanagari behavior.

Reproduce (fontTools 4.69.1, uharfbuzz 0.52.0 / HarfBuzz 12.1.0; Node Unicode 17):

```sh
PYTHONPATH=build/753-python-deps python3 tests/font/753-make-devanagari-extension-fixtures.py
make -j2 all
make suite SUITE=tests/suites/753-devanagari-extension-itemization.cpp
python3 tests/font/753-build-cli-fixture.py
python3 tests/font/753-check-devanagari-extension-render.py
```

The suite compares exact glyphs, advances, offsets and original UTF-8 clusters;
the configured **real CLI** checks independent predicted solid ink extent and
area (**3/83 before → 83/83 after**). HarfBuzz shapes explicitly chosen script
runs; it does not choose CSS fallback families. The synthetic outlines do not
prove real-font Indic syllable/conjunct support. See
[Phase 753](../../docs/phases/753-devanagari-extension-itemization.md).

## Out-of-block Greek itemization (Phase 768, finding 768)

The separate `tests/font/768-make-greek-extension-fixtures.py` oracle enumerates
all 518 Unicode 17 Script=Greek scalars via Node 22.22.3 and cross-checks
fontTools 4.69.1. It records the 168 characters outside the two recognized core
blocks in nine ranges. Three Ahem-derived fonts use Grek-only substitutions
and distinct physical-face metrics/anchors; HarfBuzz 12.1.0 / uharfbuzz 0.52.0
predicts 194 exact glyph/position/advance/original-byte-cluster runs, including
all extension features, all three musical-mark named/installed matches,
17 non-Greek neighbors and three ordinary/Inherited/core-Greek controls.

```sh
PYTHONPATH=build/768-python-deps python3 tests/font/768-make-greek-extension-fixtures.py
make suite SUITE=tests/suites/768-greek-extension-itemization.cpp
python3 tests/font/768-build-cli-fixture.py
python3 tests/font/768-check-greek-extension-render.py
```

The configured real CLI improves **20/194 → 194/194**, using predicted solid
ink/area read back by the independent PNG reader, not an engine screenshot
as reference. HarfBuzz shapes explicitly chosen runs, not CSS fallback.
General Unicode classification/ScriptExtensions and pre-existing basic-block
Coptic false positives remain open; this does not change the older shaping
report's scope or claim universal real-font parity. See
[Phase 768](../../docs/phases/768-greek-out-of-block-itemization.md).

## Coptic script identity (Phase 777, finding 777)

`tests/font/777-make-coptic-script-fixtures.py` independently enumerates all
**137** Unicode 17 Script=Coptic scalars with Node 22.22.3 / fontTools 4.69.1.
Three deterministic Ahem-derived fonts and HarfBuzz 12.1.0 / uharfbuzz 0.52.0
produce **153** exact glyph/advance/offset/font/original-byte-cluster contracts:
137 Coptic-only features, named/installed matching for each of three Coptic
marks, six non-Coptic neighbors and four ordinary/Inherited-script controls.
Substitutions and nominal face metrics differ; Greek/Latin nominal glyphs
are intentionally shared with Coptic to detect plan leakage.

```sh
PYTHONPATH=build/777-python-deps python3 tests/font/777-make-coptic-script-fixtures.py
make suite SUITE=tests/suites/777-coptic-script-itemization.cpp
python3 tests/font/777-build-cli-fixture.py
python3 tests/font/777-check-coptic-script-render.py
```

The configured **real CLI** improves **9/153 → 153/153**, comparing predicted
solid ink/area through the independent PNG reader, not another engine rendering.
HarfBuzz shapes chosen runs, not CSS fallback. Fourteen Coptic false positives
in the old Greek block now use `copt`; the other 36 legacy false positives and
full Script/ScriptExtensions remain open. This does not alter earlier shaping
reports or claim universal real-font parity. See
[Phase 777](../../docs/phases/777-coptic-script-itemization.md).

## Exact Greek core identity (Phase 788, finding 788)

`tests/font/788-make-greek-core-fixtures.py` cross-checks Node/fontTools
Unicode 17 Script=Greek (518 characters) and all 36 remaining non-Greek core
scalars. HarfBuzz shapes explicit runs: **672** contracts include every
positive, every negative in Latin/Greek/both mixed contexts, all Greek-mark
named/installed cases and ordinary/Inherited controls. Greek-only `ccmp` and
face sentinels distinguish script choice from cmap coverage. Configured
unmodified CLI baseline **564/672** and focused check **18880** reproduce the
bug; the corrected suite passes **24262 normal + 24262 canonical ASan/UBSan
checks**, no report, and configured CLI **672/672**.

```sh
PYTHONPATH=build/788-python-deps python3 tests/font/788-make-greek-core-fixtures.py
make suite SUITE=tests/suites/788-greek-core-itemization.cpp
python3 tests/font/788-build-cli-fixture.py
python3 tests/font/788-check-greek-core-render.py
```

This closes the Greek-core false-positive remainder of Phases 768/777,
not general Script/ScriptExtensions. See
[Phase 788](../../docs/phases/788-greek-core-script-identity.md).

## Full Cyrillic script identity (Phase 796, finding 796)

`tests/font/796-make-cyrillic-script-fixtures.py` independently exhausts
Unicode 17 Script=Cyrillic with Node/fontTools. HarfBuzz shapes explicitly
chosen font/script runs for **732** contracts: all **508** Cyrillic scalars,
all 56 marks with Latin and Cyrillic starters, named/installed matches,
20 non-Cyrillic neighbors and genuine-Inherited controls. Cyrillic-only
features and physical-face sentinels distinguish script/face choice from cmap.

```sh
PYTHONPATH=build/796-python-deps python3 tests/font/796-make-cyrillic-script-fixtures.py
make suite SUITE=tests/suites/796-cyrillic-script-itemization.cpp
python3 tests/font/796-build-cli-fixture.py
python3 tests/font/796-check-cyrillic-script-render.py
```

Baseline configured unmodified CLI ink/area **651/732**, native baseline
check **11428** fails at U+1C80; corrected **26433 normal + 26433 canonical
ASan/UBSan checks**, no report, and CLI **732/732**.
The repair covers 78 missing Cyrillic identities, including FE2E/FE2F, not
general ScriptExtensions or real-font shaping parity. See
[Phase 796](../../docs/phases/796-cyrillic-script-identity.md).

## Exact Georgian script identity (Phase 807, finding 807)

`tests/font/807-make-georgian-script-fixtures.py` independently exhausts
Unicode 17 Georgian with Node/fontTools: **173** positives and **19**
non-Georgian values in the old block spans. HarfBuzz shapes **255** explicitly
chosen font/script contracts, including every negative in Latin, Georgian
and both mixed contexts, ordinary/Inherited controls and named/installed
Inherited-mark matches. Georgian-only features and physical-face sentinels
distinguish script/face selection from mere cmap coverage.

```sh
PYTHONPATH=build/807-python-deps python3 tests/font/807-make-georgian-script-fixtures.py
make suite SUITE=tests/suites/807-georgian-script-itemization.cpp
python3 tests/font/807-build-cli-fixture.py
python3 tests/font/807-check-georgian-script-render.py
```

Baseline configured CLI **198/255**, native baseline check **6244** at U+10C6;
corrected **9261 normal + 9261 canonical ASan/UBSan checks**, no report, and
CLI **255/255**. This does not implement general
ScriptExtensions or change WOFF2 loading. See
[Phase 807](../../docs/phases/807-georgian-script-identity.md).

## Exact Armenian script identity (Phase 821, finding 821)

`tests/font/821-make-armenian-script-fixtures.py` independently exhausts
Unicode 17 Script=Armenian: **96** positives, **four** ranges and **five**
unassigned block holes. Node and fontTools agree over the entire scalar
space; the generator requires fontTools 4.61.1's Scripts-17.0.0 revision.
Newer fontTools releases already carry Unicode 18 assignments for three
holes, so a version-blind comparison silently mixes inventories.

HarfBuzz shapes **122** explicitly chosen font/script contracts, including
every negative in Latin, Armenian and both mixed contexts, ordinary/Inherited
controls and named/installed Inherited-mark matches. Armenian-only features,
physical-face sentinels, exact glyph/advance/offset/font/original UTF-8 rows
and predicted solid ink distinguish actual behavior from nominal coverage.

```sh
PYTHONPATH=build/821-python-deps python3 tests/font/821-make-armenian-script-fixtures.py
make suite SUITE=tests/suites/821-armenian-script-itemization.cpp
python3 tests/font/821-build-cli-fixture.py
python3 tests/font/821-check-armenian-script-render.py
```

HarfBuzz supplies explicit shaping runs, not CSS matching decisions; the
configured host invokes unmodified `src/main.cpp`, not a test renderer.
No claim of general script segmentation, full Armenian shaping, future
Unicode adoption or reference-browser glyph parity. See
[Phase 821](../../docs/phases/821-armenian-script-identity.md).

## Exact Thai script identity (Phase 825, finding 825)

`tests/font/825-make-thai-script-fixtures.py` exhausts Unicode 17 Script=Thai
with independently versioned Node/fontTools inventories: **86** positives,
two ranges and **42** non-Thai block values (Common baht sign +41 unassigned).
HarfBuzz shapes **292** explicitly selected font/script contracts: each
positive, named/installed Thai marks, every negative in Latin/Thai/both mixed
contexts and ordinary/Inherited/matching controls. Thai-only features and
physical-face sentinels expose actual script and face selection.

```sh
PYTHONPATH=build/825-python-deps python3 tests/font/825-make-thai-script-fixtures.py
make suite SUITE=tests/suites/825-thai-script-itemization.cpp
python3 tests/font/825-build-cli-fixture.py
python3 tests/font/825-check-thai-script-render.py
```

Exact glyph/advance/offset/font/original UTF-8 rows and predicted solid ink
are not reference-browser screenshot parity. HarfBuzz supplies explicit
runs, not CSS matching decisions; the host invokes unmodified `src/main.cpp`.
Existing Thai preprocessing/mark behavior is retained, not generalized.
General ScriptExtensions, wider shaping/matching and discovery/loading
remain open. See [Phase 825](../../docs/phases/825-thai-script-identity.md).

## Exact Lao script identity (Phase 833, finding 833)

`tests/font/833-make-lao-script-fixtures.py` exhausts Unicode 17 Script=Lao
with independently versioned Node/fontTools inventories: **83** positives,
11 ranges and **45** unassigned block holes. HarfBuzz shapes **303** explicit
font/script contracts: each positive, named/installed Lao marks, every
negative in Latin/Lao/both mixed contexts and ordinary/Inherited controls.
Lao-only features and physical-face sentinels expose actual script/face
selection, not only nominal cmap.

```sh
PYTHONPATH=build/833-python-deps python3 tests/font/833-make-lao-script-fixtures.py
make suite SUITE=tests/suites/833-lao-script-itemization.cpp
python3 tests/font/833-build-cli-fixture.py
python3 tests/font/833-check-lao-script-render.py
```

Exact glyph/advance/offset/font/original UTF-8 rows and predicted solid ink
are not reference-browser screenshot parity. HarfBuzz supplies explicit
runs, not CSS matching decisions; the host invokes unmodified `src/main.cpp`.
Existing Lao preprocessing and mark handling are retained, not generalized.
General ScriptExtensions, wider shaping/matching and discovery/loading
remain open. See [Phase 833](../../docs/phases/833-lao-script-identity.md).

## Exact Thaana script identity (Phase 854, finding 854)

`tests/font/854-make-thaana-script-fixtures.py` exhausts Unicode 17
Script=Thaana with independently versioned Node/fontTools inventories:
**50** positives, one range and **14** unassigned block holes. HarfBuzz
shapes **134** explicit font/script contracts in RTL for Thaana, LTR for
other scripts. Every positive, negative in four contexts and named/installed
matching control has exact glyph/advance/offset/font/UTF-8 rows.

```sh
PYTHONPATH=build/854-python-deps python3 tests/font/854-make-thaana-script-fixtures.py
make suite SUITE=tests/suites/854-thaana-script-itemization.cpp
python3 tests/font/854-build-cli-fixture.py
python3 tests/font/854-check-thaana-script-render.py
```

The native shaping API's visual-RTL output and CSS paragraph bidi are not
conflated: two independent bidi engines (python-bidi 0.6.7 Python/Rust)
verify CLI visual cluster order before predicted solid ink is compared.
No engine shaping/bidi output supplies the expectation. The host invokes
unmodified `src/main.cpp`; HarfBuzz supplies explicit runs, not CSS matching
decisions. General ScriptExtensions, wider matching/shaping, general bidi
coverage and reference-browser parity remain open. See
[Phase 854](../../docs/phases/854-thaana-script-identity.md).

## Exact N’Ko identity (Phase 863, finding 863)

The independent `tests/font/863-make-nko-script-fixtures.py` generator
exhausts Unicode 17 Script=Nko with Node and fontTools 4.61.1, agreeing on
**62** positives and two unassigned holes **U+07FB/U+07FC**. **96** explicit
HarfBuzz contracts use RTL for N’Ko and LTR for Latin/Coptic. Python-bidi
0.6.7 Python source-index tracking must agree with its separate Rust display
engine for each CLI paragraph. Fixture glyph outlines and visual clusters,
not this engine’s output, predict ink/area. Named/installed matching controls
cover ranges, weight/slant, source order, ownership and bounds.

```sh
PYTHONPATH=build/863-python-deps python3 tests/font/863-make-nko-script-fixtures.py
make suite SUITE=tests/suites/863-nko-script-itemization.cpp
python3 tests/font/863-build-cli-fixture.py
python3 tests/font/863-check-nko-script-render.py
# After push, exclusively:
make -j2 asan-suite SUITE=tests/suites/863-nko-script-itemization.cpp
# Alone, preserved pristine configured CLI host:
python3 tests/font/863-measure-nko-script-cost.py --before build/863-cli-before --reps 31
```

Generator passes and regenerates byte-identically. On `6244d3b`, CLI
**90/96 → 96/96**, **3540 normal + 3540 canonical ASan/UBSan checks** pass
with no report. Full **849-suite** gates, all **20** earlier font CLI controls,
strict **119-page** pixels, fuzzing and isolated costs pass. General ScriptExtensions, joining/shaping, bidi/browser parity,
matching and discovery remain open. No speedup claim.

## Complete Syriac identity (Phase 871, finding 871)

`tests/font/871-make-syriac-script-fixtures.py` exhausts Unicode 17
Script=Syriac with independently versioned Node/fontTools inventories:
**88** positives, **11** previously omitted supplement letters and three
unassigned block holes **U+070E/U+074B/U+074C**. **162** explicit HarfBuzz
contracts use RTL for Syriac and LTR for Latin/Coptic. Python-bidi 0.6.7
Python source-index tracking must agree with its separate Rust display
engine for each CLI paragraph. Fixture outlines and visual clusters, not
this engine’s output, predict ink/area. Matching controls cover range,
weight/slant, source order, ownership and bounds.

```sh
PYTHONPATH=build/871-python-deps python3 tests/font/871-make-syriac-script-fixtures.py
make suite SUITE=tests/suites/871-syriac-script-itemization.cpp
python3 tests/font/871-build-cli-fixture.py
python3 tests/font/871-check-syriac-script-render.py
# After push, exclusively:
make -j2 asan-suite SUITE=tests/suites/871-syriac-script-itemization.cpp
# Alone, preserved pristine configured CLI host:
python3 tests/font/871-measure-syriac-script-cost.py --before build/871-cli-before --reps 31
```

Generator regenerates byte-identically. On `e757884b`, CLI **142/162 →
162/162**, **5916 normal + 5916 canonical ASan/UBSan checks** pass with no
report. Full **854-suite** gates, all **21** earlier font CLI controls, strict
**119-page** pixels, fuzzing and isolated costs pass. General ScriptExtensions, Syriac joining/shaping, bidi/browser
parity, matching and discovery remain open. No speedup claim.

## Exact Hebrew identity (Phase 890, finding 890)

`tests/font/890-make-hebrew-script-fixtures.py` exhausts Unicode 17
Script=Hebrew with independent Node/fontTools inventories: **134** positives
and **29** unassigned holes from the two old block spans. **360** explicit
HarfBuzz contracts use RTL for Hebrew and LTR for Latin/Coptic. Python-bidi
0.6.7 Python source-index tracking must agree with its separate Rust display
engine for every CLI paragraph. Font outlines and visual clusters, not this
engine’s output, predict ink/area. Matching controls cover ranges,
weight/slant, source order, ownership and bounds.

```sh
PYTHONPATH=build/890-python-deps python3 tests/font/890-make-hebrew-script-fixtures.py
make suite SUITE=tests/suites/890-hebrew-script-itemization.cpp
python3 tests/font/890-build-cli-fixture.py
python3 tests/font/890-check-hebrew-script-render.py
# After push, exclusively:
make -j2 asan-suite SUITE=tests/suites/890-hebrew-script-itemization.cpp
# Alone, preserved pristine configured CLI host:
python3 tests/font/890-measure-hebrew-script-cost.py --before build/890-cli-before --reps 31
```

Generator regenerates byte-identically. On `7870ba8f4`, CLI **273/360 →
360/360**, **13044 normal + 13044 canonical ASan/UBSan checks** pass with
no report. Full **858-suite** gates, all **22** earlier font CLI controls,
strict **119-page** pixels, fuzzing and isolated costs pass. General ScriptExtensions, Hebrew shaping/reordering, bidi/browser
parity, matching and discovery remain open. No speedup claim.

## Arabic Extended-C itemization (Phase 912, finding 912; in progress)

`tests/font/912-make-arabic-script-fixtures.py` independently exhausts
Unicode 17 Script=Arabic (Node/fontTools4.61.1 inventories agree over all
scalars), selecting **21** assigned Extended-C characters and guarding all
**43** holes in four contexts. **213** explicit HarfBuzz12.1.0 contracts
include RTL Arabic, named/installed marks and Arabic-digit policy controls.
CLI expectations use Unicode17 unicodedata2 bidi classes with Python UAX9
source-index tracking, cross-checked by Rust UAX9 on distinct older
class-equivalent representatives; these paragraphs have no brackets, explicit
formatting or mirroring. This is not a claim that Rust knows every new
Unicode17 assignment. Font outlines and visual clusters, never engine
screenshots/tables, predict ink/area. Wider Arabic repertoire remains open.

```sh
PYTHONPATH=build/912-python-deps python3 tests/font/912-make-arabic-script-fixtures.py
make suite SUITE=tests/suites/912-arabic-script-itemization.cpp
python3 tests/font/912-build-cli-fixture.py
python3 tests/font/912-check-arabic-script-render.py
# Push first; run exclusively:
make -j2 asan-suite SUITE=tests/suites/912-arabic-script-itemization.cpp
# Alone, preserved pristine configured host:
python3 tests/font/912-measure-arabic-script-cost.py --before build/912-cli-before --reps 31
```

CLI **180/213 → 213/213**, native **7752 checks** pass on `5c838436d` with
fixture head `b089c33b3`. Sanitizer, broad gates, prior CLI controls and costs
are pending. No general joining/bidi/matching, discovery or loading claim.

Phase 912 bidi provenance: the committed, SHA256-pinned Unicode17
`912-DerivedBidiClass-17.0.0.txt` supplies explicit classes and normative
`@missing` defaults; unicodedata2 17.0.0 must independently agree on assigned
fixture scalars. Source revision:
`unicode-org/unicodetools@48afe632bf194a20bcd27c3488b49dc23274b684`,
`unicodetools/data/ucd/17.0.0/extracted/DerivedBidiClass.txt`. Original header
and Unicode License V3 are retained (`912-Unicode-LICENSE.txt`). Thus the
AL default is checked from upstream data, not assumed from engine behavior.


## Phase 927: local danda context without losing Indic boundaries

`tests/font/927-make-devanagari-script-fixtures.py` pins fontTools4.61.1
(Unicode17) and uharfbuzz0.52.0/HarfBuzz12.1.0. Independent Node Unicode17
inventory agrees over every scalar:164 Script=Devanagari; both danda are
Common with Devanagari ScriptExtensions membership. Four deterministic
Ahem-derived fonts specify211 explicit font/script contracts. A nominal
font without nukta coverage isolates ten precomposed scalar plan witnesses
from the separate known normalization gap. Rich-font
`927-check-devanagari-script-render.py --diagnostic-normalization` remains
0/10, exit1; `--diagnostic-context` remains0/2 for Latin word-spaced danda.
Neither red diagnostic is converted into a passing floor.

Run `927-build-cli-fixture.py` after `make all`, then the checker. The native
`tests/suites/927-devanagari-script-itemization.cpp` additionally guards
owners, UTF8 clusters, bounded matching, source/style/range/member order and
actual layout. The final Common resolver preserves Dev2 at either Indic
boundary and retains its legacy no-boundary plan for isolated word shaping;
this is bounded compatibility, not general ScriptExtensions/browser parity.

`927-build-browser-trial.py` plus `tools/watch/try.sh` independently compares
209 real browser/main/PR geometry questions: ten mended, zero LOST; eight
existing mismatches remain. The initial Common-only draft lost four mixed
cases and was rejected before landing. See
[Phase 927](../../docs/phases/927-devanagari-script-itemization.md),
[the normalization task](../../docs/tasks/927-devanagari-nukta-normalization.md)
and [the word/digit-context task](../../docs/tasks/927-danda-loses-paragraph-context.md).

## Font-aware Devanagari normalization (Phase 955)

The prior927 rich-font diagnostic is now10/10 rather than0/10. Dev2 uses
HarfBuzz12.1's no-short-circuit canonical normalization, not blanket NFD:
original mark-bearing runs may recompose, U+0931 never decomposes, missing
components block expansion, variation clusters retain cmap14, and mark-first
composition is forbidden. Original CGJ context survives absent nominal
coverage only in a selected face fragment with strong Devanagari. A mark-only
fallback fragment keeps its previous matching policy. Non-Indic
normalization and paintable-character fallback policy are unchanged.

When the selected Dev2 face has no space glyph, surviving default-ignorables
are omitted only after GSUB/GPOS and attachment resolution, avoiding visible
notdef while retaining normalization barriers and mark indices. This does
not suppress real missing visible characters. The
[unchanged non-Indic counterpart](../../docs/tasks/955-non-indic-ignorables-without-space-paint-notdef.md)
remains open.

Seven pinned fixtures,237 direct contracts and six two-face ink controls
live under `tests/font/955-*`;10273 native/sanitizer checks and CLI
89/162→162/162 pass. The375-question Chromium trial mends73, loses none and
leaves14 unchanged disagreements: eight old927 context questions plus six
newly exposed inherited-only fragment geometries (browser52px, engine32px).
Rejected draft-only regressions are fixed and retained as controls, not
assigned to later work. Full published-source broad gates, strict119-page
pixels, exclusive fuzz and isolated costs are recorded in
[Phase955](../../docs/phases/955-font-aware-devanagari-nukta-normalization.md)
and [finding955](../../docs/findings/955-covered-indic-composites-skipped-normalization.md).

## Default-ignorable output without a space glyph (Phase 977)

The missing-space rule now applies to every script and both output orders:
only surviving default-ignorable slots are deleted, after GSUB/GPOS and
attachment propagation. A real U+0020 preserves the existing zero-advance
space slot. GSUB-consumed controls have their invisible flag cleared and
remain paintable; genuine missing visible glyphs still keep notdef. An
in-place compaction follows HB12.1's deletion cluster-merging policy, with
no normalization, script-context or matching/discovery/API policy change.

Six deterministic fonts/690 HB contracts,16992 native/public checks and
CLI339/516→516/516 cover this policy. Chromium ink—not just already-correct
widths—mends177 of526 questions with zero LOST. Ten pre-existing RTL joiner
paint/context cases remain as explicit diagnostics and in both trials;
[their task](../../docs/tasks/977-rtl-joiner-loses-its-script-in-layout.md)
is separate. Final published-source acceptance and isolated costs are in
[Phase977](../../docs/phases/977-default-ignorables-without-space.md) and
[finding977](../../docs/findings/977-invisible-controls-painted-missing-glyphs.md).
