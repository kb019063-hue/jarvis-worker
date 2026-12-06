# Phase 854: Thaana script is not Thaana block membership

## Defect and bounded repair

Pristine main `41c47d1c7` labels U+0780..07BF strong Thaana. Unicode 17
Script=Thaana contains **50** scalars, U+0780..07B1. The other **14** values
are unassigned, not strong Thaana; they incorrectly select Thaana-only
OpenType features between Latin or unlike strong neighbors.

This ROADMAP Tier 1 fonts/shaping slice changes only that predicate. All
actual Thaana characters and contextual Common/Inherited behavior remain:
matching strong neighbors adopt that script; unlike neighbors use Latin.
No general ScriptExtensions, bidi algorithm, normalization, matching,
source/style/range/member order, discovery cap, owner/cache lifetime,
loader or public API changes. No allocation, cache or runtime dependency.

## Independent witnesses, including bidi

`854-make-thaana-script-fixtures.py` exhausts Node Unicode 17 Script=Thaana
and checks every scalar against fontTools **4.61.1**, explicitly asserting
Scripts-17.0.0. Both independently enumerate all 14 negatives. Three
deterministic fonts derive from vendored public-domain/CC0 Ahem. Thaana-only
`ccmp` changes glyph IDs, advances and solid ink; mark/mkmk anchors and
physical-face sentinels distinguish actual script/font selection from cmap.
The manifest records hashes, cmaps, versions, repertoire and **134** explicit
HarfBuzz contracts: **50** positive script witnesses, **22** named/installed
Thaana-mark matches, **56** negative contracts (each hole in Latin, Thaana
and both mixed contexts), four ordinary/Inherited controls and two named/
installed Thaana + Inherited-mark matches. HarfBuzz 12.1.0 / uharfbuzz 0.52.0
supplies chosen font/script runs, not CSS fallback decisions.

Unlike the earlier LTR script fixtures, Thaana contracts request HarfBuzz
**RTL** output for Thaana and compare the public API's default visual-RTL
rows exactly. Supplemental matching controls explicitly request logical
order when inspecting the starter glyph. A supplementary nominal glyph
checks original 2/4-byte offsets without pretending Thaana has a
supplementary repertoire. Owners, range/member/source/slant/weight controls,
excluded continuations, bounds, installed caps and CSS layout are checked.

CSS painting also applies paragraph bidi. The generator computes original
source indices through python-bidi **0.6.7**'s Python UAX9 implementation,
checks the resulting display string against its separate Rust bidi engine
for **every contract**, then predicts solid ink from the independently
shaped glyph outlines in that visual cluster order. Python's unicodedata
omits default bidi classes for unassigned scalars: the Thaana holes use R,
with the Rust display assertion checking that scoped default rather than
silently treating them as Latin. The manifest records CLI visual clusters
separately from the native shaping rows. No engine bidi table, shaping
answer or screenshot supplies the expected result. This is a bounded
three-character bidi witness, not a general bidi implementation claim.

The configured host sets fonts through existing public APIs and invokes
unmodified `src/main.cpp`; independent PNG readback checks predicted ink
extent and area, not browser screenshot parity.

```sh
python3 -m pip install --target build/854-python-deps fonttools==4.61.1 uharfbuzz==0.52.0 python-bidi==0.6.7 lxml
PYTHONPATH=build/854-python-deps python3 tests/font/854-make-thaana-script-fixtures.py
# Preserve pristine main before changing production:
make -j2 all
cp build/litebird build/litebird-before-854
python3 tests/font/854-build-cli-fixture.py --output build/854-cli-before
python3 tests/font/854-check-thaana-script-render.py --binary build/854-cli-before
make suite SUITE=tests/suites/854-thaana-script-itemization.cpp
# Apply repair, then:
make -j2 all
make suite SUITE=tests/suites/854-thaana-script-itemization.cpp
python3 tests/font/854-build-cli-fixture.py
python3 tests/font/854-check-thaana-script-render.py
# Push first, canonical own sanitizer only:
make -j2 asan-suite SUITE=tests/suites/854-thaana-script-itemization.cpp
# Alone after other gates:
python3 tests/font/854-measure-thaana-script-cost.py --before build/854-cli-before --reps 31
```

## Verification status

Pristine main `41c47d1c7` CLI is **92/134**: exactly **42** Latin/mixed
negative contexts fail. All 50 actual Thaana, 22 Thaana-mark matches,
14 same-Thaana negative contexts and six controls pass. Native baseline
aborts at check **2608**, U+07B2. Production `549f155e2` passes **4908 normal
+ 4908 canonical ASan/UBSan checks**, no report, and CLI **134/134**.
Canonical sanitizer ran after push, on documentation head `0b87f4e91`. The layout check sums visual fragments and
asserts an actual RTL fragment: the earlier LTR helper required one unchanged
text fragment and could not measure this mixed-direction paragraph.
Broad gates, strict pixels and fuzzing pass as below. Earlier font CLI
controls and isolated costs are pending; draft retained.

## Broad regression gates

Measured on production `549f155e2`, documentation head `ea132324a`, against
pristine main `41c47d1c7`:

- All **834 engine suites + 114 cross-origin checks** pass, including earlier
  Lao, Thai, Armenian, Georgian, Cyrillic, Greek and Coptic suites.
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
`make diff-render BEFORE=build/litebird-before-854 AFTER=build/litebird`;
repeat with `DIFF_RENDER_ARGS="--suite tests/render/body-origin.json"`.

## Still open

General Script/ScriptExtensions itemization, larger/cross-member matching,
full Thaana/complex-script shaping and reference-browser parity, general
bidi coverage, discovery/loading and future Unicode-version adoption remain
separate work. Task 656 is not complete because one predicate is exact.
