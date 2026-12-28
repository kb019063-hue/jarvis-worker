# Phase 788: Greek block membership is not Greek script identity

## Defect and change

Pristine main `baad4867` labels both Greek core blocks as strong Greek except
for the Coptic ranges separated in Phase 777. That still includes **36**
non-Greek scalars: **4 Common** punctuation/signs (U+0374, U+037E, U+0385,
U+0387) and **32 unassigned** holes. They incorrectly select Greek OpenType
features even between Latin letters or unlike strong scripts.

The production change replaces the two whole-block checks with **27 exact
Unicode 17 Script=Greek core ranges**, leaving the nine extension ranges and
Coptic predicate intact. All **518** Greek characters remain strong Greek;
Common/unassigned scalars now reach the existing Common-span resolver.
Matching strong neighbors adopt their script; unlike or absent neighbors
resolve Latin. This is existing policy, not a new ScriptExtensions algorithm.
Inherited still runs first. Matching, normalization, style/range/member/source
selection, search caps, glyph ownership and original-byte clusters do not change.
There is no new allocation, cache, dependency or public API.

## Independent witnesses

`tests/font/788-make-greek-core-fixtures.py` exhausts Node Unicode 17
Script=Greek and cross-checks fontTools 4.69.1. Independently enumerated Node
and fontTools negatives agree on all 36 core holes/non-Greek characters.
The manifest records versions, full positive repertoire, exact ranges,
negatives, cmaps, source/generated hashes and explicit expected shaping rows.
Three deterministic fonts derive from vendored public-domain/CC0 Ahem.
Greek-only `ccmp` changes glyph IDs, advances and ink; `mark`/`mkmk` anchors
and per-face sentinel advances distinguish shaping and physical-font choice
from mere cmap coverage. The Greek starter itself has a substitution witness.

HarfBuzz 12.1.0 / uharfbuzz 0.52.0 shapes independently specified font/script
runs, not CSS matching decisions. **672 contracts** comprise **518** positive
Greek feature witnesses, **6** named/installed matches for the three Greek
marks, **144** negative-context witnesses (Latin, Greek, Greek–Latin,
Latin–Greek for each of 36 scalars) and **4** ordinary/Inherited controls.
Unlike-script contexts explicitly split the Common span into Latin rather
than simply suppressing all Greek features. Source text is not NFC-rewritten;
canonical aliases U+0374/U+037E/U+0387 are tested as original bytes.

The focused suite checks exact glyph/advance/offset/font/original UTF-8 cluster
rows, retained owners after reset/eviction, source/style/range/member controls,
installed discovery caps, excluded continuations, 32-scalar matching bounds,
supplementary byte offsets and real CSS layout. Earlier Phase 777's full
137-character Coptic witnesses remain a separate regression suite.

```sh
python3 -m pip install --target build/788-python-deps fonttools==4.69.1 uharfbuzz==0.52.0 lxml
PYTHONPATH=build/788-python-deps python3 tests/font/788-make-greek-core-fixtures.py
# On pristine main before applying the production change:
make -j2 all
cp build/litebird build/litebird-before-788
python3 tests/font/788-build-cli-fixture.py --output build/788-cli-before
python3 tests/font/788-check-greek-core-render.py --binary build/788-cli-before
make suite SUITE=tests/suites/788-greek-core-itemization.cpp
# Apply the change:
make -j2 all
make suite SUITE=tests/suites/788-greek-core-itemization.cpp
python3 tests/font/788-build-cli-fixture.py
python3 tests/font/788-check-greek-core-render.py
# Push first, then canonical own-suite sanitizer:
make -j2 asan-suite SUITE=tests/suites/788-greek-core-itemization.cpp
# Alone after other checks:
python3 tests/font/788-measure-greek-core-cost.py --before build/788-cli-before --reps 31
```

Configured hosts use existing public font APIs, then unmodified `src/main.cpp`.
The independent PNG reader compares known fontTools/HarfBuzz solid ink extent
and area, not an engine-generated reference image. Baseline CLI **564/672**:
all positive Greek, same-Greek negative contexts and controls pass; the **108**
Latin/unlike-script negative contexts fail. Focused baseline fails check
**18880** at `latin-374`. Implementation `644d1ee8` (verification head `7a8b6841`) passes
**24262 normal + 24262 canonical ASan/UBSan checks**, no report. Configured
CLI improves **564/672 → 672/672**. Full gate and cost results follow below.

## Broad regression gates

Verification head `de7faba3` (documentation-only since `7a8b6841`) against
pristine main `baad4867`:

- All **796 engine suites + 114 cross-origin checks** pass, including the
  separate exhaustive 137-character Coptic and earlier Greek-extension suites.
- HTML **1973/1973**, JS **1154/1158**, DOM **678/678**, URL **1188/1188**,
  XML **1718/1718 + 261 canonical forms**, WPT **9570/9824** with **254**
  listed failures and **zero unlisted**. No floor or expectation ledger changed.
- parse5 **6000** generated pages, **zero** corrected differences. XML
  **4000** differential documents, **zero** differences where both references
  agree, plus **3000** unchanged round trips.
- Render **76/78 + 2 recorded failures**, body-origin **41/41**, Canvas PNG
  readback **45016/45016**.
- Strict pristine-main/current RGBA comparison: **78 + 41 = 119 pages**,
  **zero changed pixels**, tolerance zero.

- Isolated `make -j1 fuzz`: **400** parser mutations, **400** pipeline runs,
  **1927** original XML documents + **600** mutations (pool **3074**), **2400**
  media inputs, **5009** colors; Brotli **53 valid / 49 cap / 6 invalid / 2000
  mutations**; network **57 curated + 150 mutations**, all **4** planted faults
  caught. **Zero findings.**
- Earlier font CLI controls: 661 **12/12**, 669 **3/3**, 684 **11/11**, 686
  **14/14**, 693 **14/14**, 707 **14/14**, 718 **15/15**, 721 **20/20**, 734
  **26/26**, 742 **26/26**, 753 **83/83**, 768 **194/194**, 777 **153/153**.
  All pass, including all 137 Coptic feature witnesses.
- Regenerating all three fonts and manifest is byte-identical. Python
  compilation, suite/document shape, number checks and whitespace pass.

Commands: `make -j2 test`; `make conformance js-conformance dom-conformance
url-conformance xml-conformance wpt diff-trees diff-xml render-conformance`;
`make diff-render BEFORE=build/litebird-before-788 AFTER=build/litebird`;
repeat with `DIFF_RENDER_ARGS="--suite tests/render/body-origin.json"`.

## Controlled costs

Run alone on implementation `644d1ee8`, helper/suite head `7a8b6841`
(documentation head `de7faba3`): 200-block pages, one warmup and **31** measured
repetitions rotating pristine-main configured host / identical copied host /
current host. Native child-process median wall milliseconds; current median
peak RSS in KiB:

| Case | Main | Main copy | Current | Current RSS KiB |
| --- | ---: | ---: | ---: | ---: |
| System control | 33.475 | 33.562 | 33.609 | 26416 |
| Ordinary | 36.525 | 35.821 | 36.458 | 25708 |
| Greek + Inherited | 35.017 | 34.291 | 34.098 | 25964 |
| Latin + Inherited | 33.769 | 33.913 | 33.241 | 25988 |
| Common between Latin (changed work) | 34.494 | 34.367 | 33.790 | 26020 |
| Unassigned between Latin (changed work) | 34.917 | 34.265 | 35.383 | 25996 |
| Common between Greek | 35.220 | 35.078 | 35.184 | 25956 |
| Mixed scripts (changed work) | 35.202 | 34.483 | 34.525 | 25900 |
| Installed Greek mark | 33.624 | 33.292 | 33.656 | 26072 |

Six invariant cases assert identical decoded pixels; current medians differ
**−2.6% to +0.4%** from main, versus identical-copy drift up to **2.1%**.
**No speedup is claimed.** Three corrected-boundary cases assert changed
pixels and are not identical-work regression comparisons. Peak RSS stays
about 25–26 MiB; no memory-saving claim. Production CLI size is unchanged at
**16768160 bytes**, configured host unchanged at **16785608 bytes**.
The exact predicate adds no allocation or retained cache. These process/layout
measurements are observations, not performance floors.

## Still open

General Unicode Script/ScriptExtensions itemization, full UAX #29/script-
specific fallback, larger/cross-member units, wider discovery/loading and
real-font shaping parity remain open. This completes only the Greek core
false-positive slice deferred by Phases 768 and 777, not all script predicates.
