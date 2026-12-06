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
Full normal gates, strict pixels, earlier font CLI controls, fuzzing and
isolated costs pass as below. Local work is finished; CI and landing remain.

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
- Earlier font CLI controls: 661 **12/12**, 669 **3/3**, 684 **11/11**, 686
  **14/14**, 693 **14/14**, 707 **14/14**, 718 **15/15**, 721 **20/20**, 734
  **26/26**, 742 **26/26**, 753 **83/83**, 768 **194/194**, 777 **153/153**,
  788 **672/672**, 796 **732/732**, 807 **255/255**, 821 **122/122**,
  825 **292/292**, 833 **303/303**. All nineteen checks pass.
- Font/manifest regeneration is byte-identical. Python compilation,
  suite/document shape, number and whitespace checks pass.

Commands: `make -j2 test`; `make conformance js-conformance dom-conformance
url-conformance xml-conformance wpt diff-trees diff-xml render-conformance`;
`make diff-render BEFORE=build/litebird-before-854 AFTER=build/litebird`;
repeat with `DIFF_RENDER_ARGS="--suite tests/render/body-origin.json"`.

## Main refresh

After the measurements, merge `485f7e1b4` brings current main `6378e6a8e`
into the branch. Its difference from measured main `41c47d1c7` is **only**
finding 517 and four holdout button-text probe files: no engine, fixture,
unit-suite or build inputs changed. `make -j2 all` reports nothing to build.
On that refreshed tree, **4908 normal + 4908 canonical ASan/UBSan checks**
pass again, no report, as do all **834 engine suites + 114 cross-origin
checks**. The incoming probe's self-test passes after installing its Pillow
prerequisite into the excluded build dependency directory. Suite/document
shape, number and whitespace checks pass again. Earlier full gates and
costs above name their measured commits; no new numbers are inferred.

### Typed-array main refresh

Short CI passed on `3fcf7d10f`; the merge helper then required main
`088909120` (Phase 842 typed-array species), merged as `3391b058b` while
this pull request was draft/WIP again. On that refreshed tree all required
local gates were repeated: **835 engine suites + 114 cross-origin checks**,
HTML **1973/1973**, JS **1154/1158**, DOM **678/678**, URL **1188/1188**,
XML **1718/1718 + 261 canonical forms**, WPT **9570/9824** (254 listed,
zero unlisted), parse5 **6000** pages with zero corrected differences, XML
**4000** differential documents and **3000** round trips, and unchanged
render/Canvas gates. The rebuilt configured CLI passes **134/134**, native
**4908** checks and canonical own ASan/UBSan **4908** checks pass without a
report. Strict **78 + 41** pages again have **zero changed pixels** at zero
tolerance. Complete isolated `make -j1 fuzz` passes again, zero findings,
including all **4/4** planted network faults caught. Earlier costs and
nineteen font CLI controls retain their explicitly named measured commits;
no timings are relabeled as measurements of the refreshed tree.

## Controlled costs

Two isolated trials on implementation `549f155e2` (documentation head
`fbb59adf5`) against pristine main `41c47d1c7`: 200-block pages, one warmup
and **31 measured repetitions per trial**, rotating main / identical copied
host / current. Native child median wall milliseconds:

| Case | Main 1 | Copy 1 | Current 1 | Main 2 | Copy 2 | Current 2 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| System | 50.751 | 49.864 | 52.369 | 48.188 | 48.191 | 48.332 |
| Ordinary | 49.981 | 50.043 | 51.153 | 47.441 | 47.370 | 47.911 |
| Greek + Inherited | 46.203 | 44.549 | 45.438 | 44.952 | 44.835 | 44.994 |
| Latin + Inherited | 42.522 | 42.760 | 43.247 | 44.093 | 43.929 | 43.983 |
| Thaana + Inherited | 49.477 | 48.395 | 48.819 | 45.604 | 47.330 | 44.927 |
| Named mark | 57.446 | 58.440 | 65.182 | 47.209 | 47.530 | 46.868 |
| Unassigned + Latin (changed work) | 49.770 | 50.927 | 49.129 | 49.205 | 48.674 | 47.952 |
| Unassigned + Thaana | 45.768 | 47.459 | 47.512 | 47.243 | 49.278 | 48.723 |
| Mixed (changed work) | 48.527 | 48.160 | 48.611 | 46.881 | 46.684 | 47.201 |
| Installed mark | 49.857 | 47.888 | 46.997 | 47.246 | 46.994 | 46.467 |

Both trials assert identical decoded pixels for eight invariant cases, and
changed pixels for two corrected-boundary cases (not identical-work
comparisons). Trial 1's named-mark **+13.5%** was investigated by repeating
the full isolated trial rather than discarding it: trial 2 reads **−0.7%**
there. Invariant trial-2 deltas span **−1.6%..+3.1%**, with identical-copy
drift up to **4.3%**. **No speedup is claimed.** These noisy process/layout
timings are observations, not performance floors.

Trial-2 current peak RSS medians, in table order: **26628, 26016, 26060,
26008, 26304, 26260, 26240, 25932, 26116, 26260 KiB** (about 25–27 MiB).
No memory-saving claim. Production CLI **17083208 bytes** and configured
host **17096592 bytes** are both unchanged in size. No allocation or cache
is added by the predicate change.

## Still open

General Script/ScriptExtensions itemization, larger/cross-member matching,
full Thaana/complex-script shaping and reference-browser parity, general
bidi coverage, discovery/loading and future Unicode-version adoption remain
separate work. Task 656 is not complete because one predicate is exact.
