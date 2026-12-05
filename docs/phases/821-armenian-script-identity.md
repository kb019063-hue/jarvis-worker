# Phase 821: Armenian script is not Armenian block membership

## Defect and bounded repair

Pristine main `03bee939c` classifies U+0530..058F and U+FB13..FB17 as
Armenian. Unicode 17 Script=Armenian has **96** scalars, in four exact ranges:
U+0531..0556, U+0559..058A, U+058D..058F and U+FB13..FB17. The five holes
U+0530, U+0557, U+0558, U+058B and U+058C are unassigned in Unicode 17,
not strong Armenian. Between Latin letters or unlike strong scripts they
incorrectly select Armenian-only OpenType features.

This ROADMAP Tier 1 fonts/shaping slice replaces only the Armenian predicate.
It preserves all 96 Armenian scalars and existing contextual Common/Inherited
handling: matching strong neighbors adopt that script, unlike neighbors use
Latin. This is not a general ScriptExtensions or normalization change.
No matching algorithm, source/style/range/member order, discovery cap,
owner/cache lifetime, loader or public API changes. No allocation, retained
cache or runtime dependency is introduced.

## Independent witnesses

The generator exhausts Node Unicode 17 Script=Armenian and independently
cross-checks the entire scalar space against fontTools **4.61.1**, whose
Scripts-17.0.0 data revision is explicitly asserted. An initial attempt with
fontTools 4.69.1 was rejected by the negative inventory assertion: that
release already carries Unicode 18 data, which assigns three of these holes.
FontTools 4.60.1 agrees on Armenian but carries Unicode 16 data, so it too was
replaced. The committed generator requires the actual Unicode 17 revision.
The five negative inventories are also independently compared between Node
and fontTools. This implementation deliberately targets Unicode 17, not
prospective Unicode 18 assignments.

Three deterministic fonts derive from vendored public-domain/CC0 Ahem.
Armenian-only `ccmp` changes glyph IDs, advances and solid ink; mark/mkmk
anchors and physical-face sentinel advances distinguish script and font
selection from nominal cmap coverage. The manifest records source/generated
hashes, versions, cmaps, ranges and **122** HarfBuzz contracts: **96** positive
Armenian feature witnesses, **20** negative witnesses (each hole in Latin,
Armenian and both mixed contexts), four ordinary/Inherited controls and two
named/installed Armenian + Inherited-mark matches. HarfBuzz 12.1.0 /
uharfbuzz 0.52.0 shapes explicit font/script runs, not CSS fallback decisions.
Mixed-context contracts preserve the strong Armenian side while resolving
the unassigned value as Latin; they do not suppress every feature.

The native suite compares exact glyph/advance/offset/font/original UTF-8
cluster rows and owner retention across resets/eviction. It checks selected
member range, source/slant/weight controls, excluded continuations, matching
bounds, installed search caps and actual CSS layout. A supplementary nominal
glyph checks original two-/four-byte offsets without pretending Armenian has
a supplementary repertoire. A Latin + strong Greek mark must not become an
Armenian matching unit; Armenian + genuine Inherited U+0301 must still match.
The configured host invokes unmodified `src/main.cpp` after setting fonts via
existing public APIs. An independent PNG reader checks predicted solid ink
extent and area, not an engine screenshot oracle or external-browser parity.

```sh
python3 -m pip install --target build/821-python-deps fonttools==4.61.1 uharfbuzz==0.52.0 lxml
PYTHONPATH=build/821-python-deps python3 tests/font/821-make-armenian-script-fixtures.py
# Preserve pristine main before changing production:
make -j2 all
cp build/litebird build/litebird-before-821
python3 tests/font/821-build-cli-fixture.py --output build/821-cli-before
python3 tests/font/821-check-armenian-script-render.py --binary build/821-cli-before
make suite SUITE=tests/suites/821-armenian-script-itemization.cpp
# Apply repair, then:
make -j2 all
make suite SUITE=tests/suites/821-armenian-script-itemization.cpp
python3 tests/font/821-build-cli-fixture.py
python3 tests/font/821-check-armenian-script-render.py
# Push first, canonical own sanitizer only:
make -j2 asan-suite SUITE=tests/suites/821-armenian-script-itemization.cpp
# Alone after other gates:
python3 tests/font/821-measure-armenian-script-cost.py --before build/821-cli-before --reps 31
```

## Verification status

Pristine main `03bee939c` configured CLI is **107/122**: exactly **15**
Latin/mixed negative cases fail; all 96 actual Armenian, five same-Armenian
negative contexts and six ordinary/Inherited/matching controls pass. Native
baseline aborts at check **3472**, U+0530. Implementation `2579de7b5` passes
**4473 normal + 4473 canonical ASan/UBSan checks**, no sanitizer report,
and configured CLI **122/122**. The sanitizer command ran after the
production push, on documentation head `ad126d95b`. Full normal gates, strict pixels, earlier font CLI controls, fuzzing and
isolated costs pass as below. Local work is finished; CI and landing remain.

## Broad regression gates

Measured on production `2579de7b5`, documentation head `aea881eab`, against
pristine main `03bee939c`:

- All **820 engine suites + 114 cross-origin checks** pass, including all
  earlier Georgian, Cyrillic, Greek core/extension and Coptic suites.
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
  788 **672/672**, 796 **732/732**, 807 **255/255**. All sixteen checks pass.
- Font/manifest regeneration is byte-identical. Python compilation,
  suite/document shape, number and whitespace checks pass.

Commands: `make -j2 test`; `make conformance js-conformance dom-conformance
url-conformance xml-conformance wpt diff-trees diff-xml render-conformance`;
`make diff-render BEFORE=build/litebird-before-821 AFTER=build/litebird`;
repeat with `DIFF_RENDER_ARGS="--suite tests/render/body-origin.json"`.

## Controlled costs

Run alone on implementation `2579de7b5` (documentation head `3aa78934f`)
against pristine main `03bee939c`: 200-block pages, one warmup and **31**
measured repetitions rotating main / identical copied host / current host.
Native child-process median wall milliseconds; current median peak RSS in KiB:

| Case | Main | Main copy | Current | Current RSS KiB |
| --- | ---: | ---: | ---: | ---: |
| System control | 44.131 | 44.481 | 44.675 | 26704 |
| Ordinary | 47.046 | 46.876 | 47.023 | 25824 |
| Greek + Inherited | 45.855 | 46.654 | 46.006 | 26088 |
| Latin + Inherited | 46.679 | 47.969 | 47.740 | 26136 |
| Armenian + Inherited | 45.136 | 45.232 | 45.108 | 26120 |
| Named Inherited mark | 46.389 | 46.029 | 45.826 | 26068 |
| Unassigned between Latin (changed work) | 46.729 | 46.335 | 45.537 | 25984 |
| Unassigned between Armenian | 46.715 | 46.882 | 46.681 | 25896 |
| Mixed scripts (changed work) | 46.292 | 46.780 | 46.752 | 25996 |
| Installed Inherited mark | 45.350 | 46.242 | 45.346 | 26076 |

Eight invariant cases assert identical decoded pixels. Current medians vary
**−1.2% to +2.3%** against main, with identical-copy drift up to **2.8%**.
**No speedup is claimed.** Two corrected-boundary cases assert changed pixels
and are not identical-work regression comparisons. Peak RSS stays about
25–27 MiB; no memory-saving claim. Production CLI size remains **17010432
bytes**, configured host **17027672 bytes**, both unchanged. The predicate
adds no allocation or retained cache. These noisy process/layout timings
are observations, not performance floors.

## Still open

General Script/ScriptExtensions itemization, larger/cross-member cluster
matching, Indic syllable shaping, discovery/loading improvements, real-font
reference parity and full fallback remain open in task 656. WOFF2 and CFF
are not part of this predicate change. Unicode 18 adoption is a separate
versioned inventory update, not inferred from a newer build-time package.
