# Phase 807: Georgian script is not Georgian block membership

## Defect and bounded repair

Pristine main `576d12b25` labels all three Georgian block spans as strong
Georgian. Unicode 17 Script=Georgian contains **173** characters, but those
spans also contain **19** non-Georgian scalars: Common U+10FB and **18**
unassigned holes. Between Latin letters or unlike strong scripts, the old
classifier selects Georgian OpenType features for those non-Georgian values.

The repair replaces only the three approximations with **10 exact
Georgian ranges**, retaining all 173 positives and the existing contextual
Common/Inherited resolver. Common spans bounded by the same strong script
adopt that script; otherwise existing policy chooses Latin. This is ROADMAP
Tier 1 fonts/shaping, task 656—not general ScriptExtensions itemization.
No font matching, normalization, source/style/range/member order, discovery
limit, owner/cache lifetime, loader, WOFF2 or public API is changed. No new
allocation, cache or runtime dependency is introduced. Earlier PR 801's
WOFF2 loader work is a different claim in another part of FontRenderer.cpp.

## Independent witnesses

`807-make-georgian-script-fixtures.py` exhausts Node Unicode 17 Script=Georgian
and cross-checks fontTools 4.69.1. Node and fontTools independently agree on
all **19** negatives in the three old spans. The manifest records the full
positive repertoire, **10** ranges, negative list, versions, cmaps and source
and generated hashes. Three deterministic fonts derive from vendored
public-domain/CC0 Ahem. Georgian-only `ccmp` changes glyph IDs, advances and
solid ink; mark/mkmk anchors and per-face sentinel advances separate actual
script/font selection from nominal cmap coverage. The Georgian starter is
itself a feature witness; Greek, Coptic and Latin share nominal glyphs so
script-only substitutions cannot safely leak across glyph IDs.

HarfBuzz 12.1.0 / uharfbuzz 0.52.0 shapes explicitly selected font/script runs,
not CSS fallback decisions. **255 contracts** comprise **173** positive
Georgian feature witnesses, **76** negative witnesses (each of 19 in Latin,
Georgian, Georgian–Latin and Latin–Georgian contexts), **4** ordinary/
Inherited controls and **2** named/installed Georgian + Inherited-mark
matches. Mixed contexts explicitly retain the strong Georgian side while
resolving the Common scalar as Latin; they do not suppress every feature.

The native suite compares exact glyph/advance/offset/font/original UTF-8
cluster rows, retains owners across reset/eviction, and checks range/member/
source/slant/weight controls, excluded continuations, matching bounds,
installed search caps and actual CSS layout. A supplementary nominal glyph
checks original 3/4-byte offsets without pretending Georgian has a
supplementary repertoire. A Latin + strong Greek mark must still not match
as a Georgian unit. Georgian + genuine Inherited U+0301 must still match.

```sh
python3 -m pip install --target build/807-python-deps fonttools==4.69.1 uharfbuzz==0.52.0 lxml
PYTHONPATH=build/807-python-deps python3 tests/font/807-make-georgian-script-fixtures.py
# Preserve pristine-main baselines before the production change:
make -j2 all
cp build/litebird build/litebird-before-807
python3 tests/font/807-build-cli-fixture.py --output build/807-cli-before
python3 tests/font/807-check-georgian-script-render.py --binary build/807-cli-before
make suite SUITE=tests/suites/807-georgian-script-itemization.cpp
# Apply the repair:
make -j2 all
make suite SUITE=tests/suites/807-georgian-script-itemization.cpp
python3 tests/font/807-build-cli-fixture.py
python3 tests/font/807-check-georgian-script-render.py
# Push first, then canonical own-suite sanitizer only:
make -j2 asan-suite SUITE=tests/suites/807-georgian-script-itemization.cpp
# Alone after other checks:
python3 tests/font/807-measure-georgian-script-cost.py --before build/807-cli-before --reps 31
```

The configured host invokes unmodified `src/main.cpp` after setting fonts
through existing public APIs. An independent PNG reader compares known
fontTools/HarfBuzz solid ink extent and area, not an engine reference image.
Pristine-main configured CLI is **198/255**: all **57** Latin/mixed negative
contexts fail; all actual Georgian, same-Georgian-context and control cases
pass. Native baseline fails check **6244** at U+10C6. Implementation
`fb9bd0228` (documentation head `4daef2c28`) passes **9261 normal + 9261
canonical ASan/UBSan checks**, no report, and improves configured CLI
**198/255 → 255/255**. Full gate results follow below; earlier-font CLI controls and costs are pending.

## Broad regression gates

Implementation `fb9bd0228` (documentation head `32c98546a`) against pristine
main `576d12b25`:

- All **809 engine suites + 114 cross-origin checks** pass, including the
  exhaustive earlier Cyrillic, Greek core/extension and Coptic suites.
- HTML **1973/1973**, JS **1154/1158**, DOM **678/678**, URL **1188/1188**,
  XML **1718/1718 + 261 canonical forms**, WPT **9570/9824** with **254**
  listed failures and **zero unlisted**. No floor or expectation ledger changed.
- parse5 **6000** generated pages, **zero** corrected differences. XML
  **4000** differential documents, **zero** differences where both references
  agree, plus **3000** unchanged round trips.
- Render **77/78 + 1 recorded failure**, body-origin **41/41**, Canvas PNG
  readback **45016/45016**. Strict main/current RGBA comparison across
  **78 + 41 = 119 pages**: **zero changed pixels**, tolerance zero.
- Isolated `make -j1 fuzz`: **400** parser mutations, **400** pipeline runs,
  **1927** original XML documents + **600** mutations (pool **3074**), **2400**
  media cases, **5009** colors; Brotli **53 valid / 49 cap / 6 invalid / 2000
  mutations**; network **57 curated + 150 mutations**, all **4** planted faults
  caught. **Zero findings.**
- Font/manifest regeneration is byte-identical. Python compilation,
  suite/document shape, number and whitespace checks pass.

Commands: `make -j2 test`; `make conformance js-conformance dom-conformance
url-conformance xml-conformance wpt diff-trees diff-xml render-conformance`;
`make diff-render BEFORE=build/litebird-before-807 AFTER=build/litebird`;
repeat with `DIFF_RENDER_ARGS="--suite tests/render/body-origin.json"`.

## Still open

General Unicode Script/ScriptExtensions itemization, full UAX #29 and
script-specific fallback, larger/cross-member matching, wider discovery/
loading and real-font shaper parity remain open. Other script predicates
and WOFF2 are not changed in this Georgian slice.
