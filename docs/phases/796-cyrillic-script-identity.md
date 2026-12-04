# Phase 796: Cyrillic shaping uses its full Unicode script

## Defect and bounded repair

Pristine main `999cdde9` recognizes only the Cyrillic basic/supplement,
combining-letter and Extended-B blocks. **78** of Unicode 17's **508**
Script=Cyrillic scalars lack strong Cyrillic identity: U+1C80..1C8A, U+1D2B,
U+1D78, U+FE2E..FE2F, U+1E030..1E06D and U+1E08F. The two combining half
marks are incorrectly caught by the blanket FE20..FE2F Inherited rule;
phonetic letters fall into Latin, and the other extensions into Common.
This can select the wrong OpenType script plan and split a Cyrillic
starter/mark before whole-font matching.

The production repair adds these exact Cyrillic ranges and narrows
only the itemizer's FE20..FE2F Inherited range to FE20..FE2D. Genuine Inherited
U+0485..0486 and U+FE20..FE2D retain their contextual behavior. The change
is in ROADMAP Tier 1 fonts/shaping, task 656; it is not general Unicode
ScriptExtensions, cluster matching or real-font shaper parity. Matching,
normalization, style/range/member/source order, discovery limits, ownership
and byte-cluster algorithms remain unchanged. No allocation, cache, external
dependency or public API is added.

## Independent oracle and reproduction

`tests/font/796-make-cyrillic-script-fixtures.py` exhausts Node Unicode 17
Script=Cyrillic and cross-checks fontTools 4.69.1. Its manifest records all
**508** scalars, their **10** ranges, **20** adjacent non-Cyrillic controls,
versions, source/generated hashes, cmaps and explicit expected shaping rows.
Three deterministic fonts derive from vendored public-domain/CC0 Ahem.
Cyrillic-only `ccmp` changes glyph IDs, advances and solid ink. `mark`/`mkmk`
anchors and physical-face sentinel metrics distinguish script/face selection
from nominal cmap coverage. The starter U+0410 is also a feature witness.

HarfBuzz 12.1.0 / uharfbuzz 0.52.0 shapes explicitly selected font/script runs,
not CSS matching decisions. **732 contracts** comprise **508** positive
feature witnesses, **56** Latin/strong-Cyrillic-mark edges, **112** named and
installed matches for all **56** Cyrillic marks, **20** non-Cyrillic neighbors,
**32** genuine-Inherited checks (16 marks in both Latin/Cyrillic contexts) and
**4** ordinary/Inherited controls. Expected source clusters refer to original
UTF-8 bytes; no fixture is pre-normalized to hide the supplied spelling.

The native suite checks full glyph/advance/offset/font/original-byte rows,
owners after reset/eviction, slant/weight/range/member/source controls,
excluded continuations, matching bounds and installed search caps. A
supplementary extension verifies 2/4-byte offsets; actual CSS layout verifies
whole-font advances rather than registration alone.

```sh
python3 -m pip install --target build/796-python-deps fonttools==4.69.1 uharfbuzz==0.52.0 lxml
PYTHONPATH=build/796-python-deps python3 tests/font/796-make-cyrillic-script-fixtures.py
# Preserve on pristine main before the production change:
make -j2 all
cp build/litebird build/litebird-before-796
python3 tests/font/796-build-cli-fixture.py --output build/796-cli-before
python3 tests/font/796-check-cyrillic-script-render.py --binary build/796-cli-before
make suite SUITE=tests/suites/796-cyrillic-script-itemization.cpp
# Apply the change:
make -j2 all
make suite SUITE=tests/suites/796-cyrillic-script-itemization.cpp
python3 tests/font/796-build-cli-fixture.py
python3 tests/font/796-check-cyrillic-script-render.py
# Push first, then canonical own-suite sanitizer only:
make -j2 asan-suite SUITE=tests/suites/796-cyrillic-script-itemization.cpp
# Run alone after other checks:
python3 tests/font/796-measure-cyrillic-script-cost.py --before build/796-cli-before --reps 31
```

The configured host sets deterministic fonts through existing public APIs,
then calls unmodified `src/main.cpp`. An independent PNG reader compares
known fontTools/HarfBuzz ink extent and area, not an engine screenshot.
Pristine-main configured CLI passes **651/732**: **76** positive extension
features, **3** Latin/strong-mark edges and U+1E08F's **2** named/installed
matches fail before the change. All genuine-Inherited controls pass.
The native baseline fails check **11428** at U+1C80; implementation
`c678f4c4` (documentation head `bc1c149e`) passes **26433 normal + 26433
canonical ASan/UBSan checks**, no report, and improves configured CLI
**651/732 → 732/732**. Full gate and controlled-cost results follow below.

## Broad regression gates

Implementation `c678f4c4`, verification/documentation head `28e0ce33`, against
pristine main `999cdde9`:

- All **798 engine suites + 114 cross-origin checks** pass, including earlier
  Greek core/extension and Coptic repertoire suites.
- HTML **1973/1973**, JS **1154/1158**, DOM **678/678**, URL **1188/1188**,
  XML **1718/1718 + 261 canonical forms**, WPT **9570/9824** with **254**
  listed failures and **zero unlisted**. No floor or expectation ledger changed.
- parse5 **6000** generated pages, **zero** corrected differences. XML
  **4000** differential documents, **zero** differences where both references
  agree, plus **3000** unchanged round trips.
- Render **76/78 + 2 recorded failures**, body-origin **41/41**, Canvas PNG
  readback **45016/45016**.
- Strict pristine-main/current RGBA comparison across **78 + 41 = 119 pages**:
  **zero changed pixels**, tolerance zero.

- Isolated `make -j1 fuzz`: **400** parser mutations, **400** pipeline runs,
  **1927** original XML documents + **600** mutations (pool **3074**), **2400**
  media cases, **5009** colors; Brotli **53 valid / 49 cap / 6 invalid / 2000
  mutations**; network **57 curated + 150 mutations**, all **4** planted faults
  caught. **Zero findings.**
- Earlier font CLI controls: 661 **12/12**, 669 **3/3**, 684 **11/11**, 686
  **14/14**, 693 **14/14**, 707 **14/14**, 718 **15/15**, 721 **20/20**, 734
  **26/26**, 742 **26/26**, 753 **83/83**, 768 **194/194**, 777 **153/153**,
  788 **672/672**. All fourteen checks pass.
- Font/manifest regeneration is byte-identical. Python compilation,
  suite/document shape, number and whitespace checks pass.

Commands: `make -j2 test`; `make conformance js-conformance dom-conformance
url-conformance xml-conformance wpt diff-trees diff-xml render-conformance`;
`make diff-render BEFORE=build/litebird-before-796 AFTER=build/litebird`;
repeat with `DIFF_RENDER_ARGS="--suite tests/render/body-origin.json"`.

## Integration with newer main

The first short CI passed on `76f6bf02`. With no watch active, the merge
helper required the newer main's code changes before landing. Main
`ca26bf1b` merged without conflict as `facdfe57`. Its font renderer is
byte-identical to original main `999cdde9`; the Cyrillic repair is unchanged.
A fresh baseline was built using that main's font renderer and integrated
objects, then the exact repaired source was restored and rebuilt. Baselines:
`build/litebird-main-refreshed-796`, `build/796-cli-main-refreshed`.

On integrated `facdfe57`, **26433 normal + 26433 canonical ASan/UBSan checks**
pass, no report; CLI remains **732/732**. All **800 engine suites + 114
cross-origin checks**, required conformance/differential/render gates and
isolated complete fuzz pass again, at the scores above. Fresh main/current
strict comparisons again find **zero changed pixels across 119 pages**.
Earlier-font CLI controls and refreshed isolated costs are being repeated.

A second main refresh was required while those checks ran: AVIF work landed
as main `152223cb`, merged as `5fdbd107`. Again, the font repair is unchanged.
Fresh baseline binaries are `build/litebird-final-main-796` and
`build/796-cli-final-main`; the repaired host is `build/796-cli`.
On this final integrated tree, **26433 normal + 26433 canonical ASan/UBSan
checks**, CLI **732/732**, all **802 engine suites + 114 cross-origin checks**,
all required conformance/differential gates and isolated complete fuzz pass.
Main's AVIF change removed one formerly recorded-failure render page; render
is now **76/77 + 1 recorded failure**, body-origin **41/41**. The new strict
main/current comparison has **77 + 41 = 118 pages, zero changed pixels**.
Final earlier-font CLI controls and costs are being repeated.

## Controlled costs

Run alone on implementation `c678f4c4` (documentation head `003e1dfa`):
200-block pages, one warmup and **31** measured repetitions rotating
pristine-main configured host / identical copied host / current host.
Native child-process median wall milliseconds; current median peak RSS in KiB:

| Case | Main | Main copy | Current | Current RSS KiB |
| --- | ---: | ---: | ---: | ---: |
| System control | 45.067 | 45.199 | 44.918 | 26412 |
| Ordinary | 50.600 | 47.736 | 47.084 | 25820 |
| Greek + Inherited | 44.251 | 43.802 | 44.530 | 25964 |
| Latin + Inherited | 44.633 | 45.128 | 44.724 | 25936 |
| Cyrillic + Inherited | 46.456 | 46.790 | 46.992 | 26024 |
| Latin + genuine Inherited half mark | 46.759 | 45.741 | 45.604 | 26104 |
| Latin + Cyrillic half mark (changed work) | 46.356 | 46.062 | 45.542 | 25988 |
| Named supplementary mark (changed work) | 49.216 | 47.713 | 47.630 | 26084 |
| Extension feature (changed work) | 49.052 | 48.413 | 51.156 | 25872 |
| Installed supplementary mark (changed work) | 47.748 | 46.525 | 46.969 | 26088 |

The first six cases assert identical decoded pixels. Their current medians
vary **−6.9% to +1.2%** against main, versus identical-copy drift up to
**5.7%** (ordinary case). **No speedup is claimed.** The last four assert
changed pixels and are not identical-work regression comparisons. Peak RSS
stays about 25–26 MiB; no memory-saving claim. Production CLI size remains
**16768248 bytes**, configured host **16785696 bytes**, both unchanged.
The predicate adds no allocation or retained cache. These process/layout
measurements are observations, not performance floors.

## Still open

General Unicode Script/ScriptExtensions itemization, full UAX #29 and
script-specific fallback, larger/cross-member matching, wider discovery and
loading, and real-font shaping parity remain open. Other legacy script
predicates are not changed as part of this Cyrillic task.
