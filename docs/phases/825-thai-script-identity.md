# Phase 825: Thai script is not Thai block membership

## Defect and bounded repair

Pristine main `34de5425a` labels U+0E00..0E7F as strong Thai. Unicode 17
Script=Thai contains **86** scalars in two exact ranges, U+0E01..0E3A and
U+0E40..0E5B. The block also contains Common U+0E3F (baht sign) and **41**
unassigned holes. Between Latin or unlike strong neighbors the old classifier
selects Thai-only OpenType features for these **42** non-Thai values.

This ROADMAP Tier 1 fonts/shaping slice replaces only the Thai predicate.
All 86 actual Thai scalars and the existing Common/Inherited contextual
resolver remain: matching strong neighbors adopt that script, unlike
neighbors use Latin. No general ScriptExtensions, normalization algorithm,
Thai preprocessing, matching algorithm, source/style/range/member order,
discovery cap, owner/cache lifetime, loader or public API changes. No new
allocation, retained cache or runtime dependency.

## Independent witnesses

`825-make-thai-script-fixtures.py` exhausts Node Unicode 17 Script=Thai and
cross-checks every scalar with fontTools **4.61.1**, explicitly asserting
its Scripts-17.0.0 revision. Both independently enumerate all 42 negatives
in the old block. Three deterministic fonts derive from vendored
public-domain/CC0 Ahem. Thai-only `ccmp` changes glyph IDs, advances and
solid ink; mark/mkmk anchors and physical-face sentinels distinguish script
and font selection from nominal cmap coverage. The manifest records source/
generated hashes, cmaps, versions, ranges and **292** explicit HarfBuzz
contracts: **86** positive script witnesses, **32** named/installed Thai-mark
contracts, **168** negative contracts (each of 42 in Latin, Thai and both
mixed contexts), four ordinary/Inherited controls and two named/installed
Thai + Inherited-mark matches. HarfBuzz 12.1.0 / uharfbuzz 0.52.0 supplies
explicit font/script runs, not CSS matching decisions.

The native suite checks exact glyph/advance/offset/font/original UTF-8 rows,
retained owners, range/member/source/slant/weight semantics, excluded
continuations, matching bounds, installed caps and actual CSS layout.
Supplementary nominal glyphs exercise original 3/4-byte offsets without
pretending Thai has a supplementary repertoire. The test-only configured
host sets fonts through existing public APIs and invokes unmodified
`src/main.cpp`. Independent PNG readback compares predicted solid ink/area,
not engine screenshot expectations or reference-browser glyph parity.

```sh
python3 -m pip install --target build/825-python-deps fonttools==4.61.1 uharfbuzz==0.52.0 lxml
PYTHONPATH=build/825-python-deps python3 tests/font/825-make-thai-script-fixtures.py
# Preserve pristine main before changing production:
make -j2 all
cp build/litebird build/litebird-before-825
python3 tests/font/825-build-cli-fixture.py --output build/825-cli-before
python3 tests/font/825-check-thai-script-render.py --binary build/825-cli-before
make suite SUITE=tests/suites/825-thai-script-itemization.cpp
# Apply repair, then:
make -j2 all
make suite SUITE=tests/suites/825-thai-script-itemization.cpp
python3 tests/font/825-build-cli-fixture.py
python3 tests/font/825-check-thai-script-render.py
# Push first, canonical own sanitizer only:
make -j2 asan-suite SUITE=tests/suites/825-thai-script-itemization.cpp
# Alone after other gates:
python3 tests/font/825-measure-thai-script-cost.py --before build/825-cli-before --reps 31
```

## Verification status

Pristine main `34de5425a` configured CLI is **166/292**: exactly **126**
Latin/mixed negative contexts fail. All 86 actual Thai witnesses, 32 native
Thai-mark matching contracts, 42 same-Thai negative contexts and six
ordinary/Inherited/matching controls pass. Native baseline aborts at check
**4275**, U+0E00. Production `6b7dcbb1c` passes **10604 normal + 10604
canonical ASan/UBSan checks**, no report, and configured CLI **292/292**.
The canonical sanitizer ran after push, on documentation head `bcc8192a8`. This includes existing Thai SARA AM preprocessing
and Thai mark handling; no preprocessing code changes. Full normal gates, strict pixels, earlier font CLI controls, fuzzing and
isolated costs pass as below. Local work is finished; CI and landing remain.

## Broad regression gates

Measured on production `6b7dcbb1c`, documentation head `fc3a211be`, against
pristine main `34de5425a`:

- All **826 engine suites + 114 cross-origin checks** pass, including all
  earlier Armenian, Georgian, Cyrillic, Greek and Coptic suites.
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
  788 **672/672**, 796 **732/732**, 807 **255/255**, 821 **122/122**.
  All seventeen checks pass.
- Font/manifest regeneration is byte-identical. Python compilation,
  suite/document shape, number and whitespace checks pass.

Commands: `make -j2 test`; `make conformance js-conformance dom-conformance
url-conformance xml-conformance wpt diff-trees diff-xml render-conformance`;
`make diff-render BEFORE=build/litebird-before-825 AFTER=build/litebird`;
repeat with `DIFF_RENDER_ARGS="--suite tests/render/body-origin.json"`.

## Controlled costs

Run alone on implementation `6b7dcbb1c` (documentation head `f87d0162c`)
against pristine main `34de5425a`: 200-block pages, one warmup and **31**
measured repetitions rotating main / identical copied host / current host.
Native child-process median wall milliseconds; current median peak RSS in KiB:

| Case | Main | Main copy | Current | Current RSS KiB |
| --- | ---: | ---: | ---: | ---: |
| System control | 36.941 | 38.509 | 36.884 | 26684 |
| Ordinary | 37.734 | 38.338 | 38.983 | 25932 |
| Greek + Inherited | 37.562 | 38.314 | 37.649 | 25988 |
| Latin + Inherited | 37.027 | 36.607 | 36.693 | 25956 |
| Thai + Inherited | 38.363 | 38.677 | 38.406 | 26000 |
| Named Inherited mark | 38.901 | 38.334 | 38.599 | 25968 |
| Common between Latin (changed work) | 38.613 | 37.821 | 37.768 | 25888 |
| Unassigned between Latin (changed work) | 37.827 | 37.298 | 36.613 | 25872 |
| Unassigned between Thai | 40.800 | 42.009 | 40.090 | 26028 |
| Mixed scripts (changed work) | 40.637 | 39.883 | 40.047 | 25992 |
| Installed Inherited mark | 37.072 | 37.431 | 37.939 | 26224 |

Eight invariant cases assert identical decoded pixels. Current medians vary
**−1.7% to +3.3%** against main, with identical-copy drift up to **4.2%**.
**No speedup is claimed.** Three corrected-boundary cases assert changed
pixels and are not identical-work regression comparisons. Peak RSS stays
about 25–27 MiB; no memory-saving claim. Production CLI size remains
**17032496 bytes**, configured host **17049944 bytes**, both unchanged.
The predicate adds no allocation or retained cache. These noisy process/
layout timings are observations, not performance floors.

## Still open

General Script/ScriptExtensions itemization, larger/cross-member matching,
complex-script shaping/reference parity, discovery/loading and future
Unicode-version adoption remain separate work. This predicate repair makes
no claim to complete Thai shaping or font-family fallback; task 656 remains
open.
