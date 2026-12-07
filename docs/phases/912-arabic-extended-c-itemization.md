# Phase 912: Arabic Extended-C keeps its Arabic script identity

Roadmap Tier 1 fonts/shaping, task 656; finding 912.

## Scope and independent contract

Pristine main `08cf86841` omits Arabic Extended-C (U+10EC0..10EFF) from
`classify_codepoint_script`. Independent Node Unicode 17 and fontTools 4.61.1
(Scripts-17.0.0) inventories agree over every Unicode scalar: **1413** have
Script=Arabic, **21** of them in Extended-C: **U+10EC2..10EC7,
U+10ED0..10ED8, U+10EFA..10EFF**. The other **43** block values are unassigned,
not strong Arabic, and must remain contextual. This work adds only these
three assigned ranges; it does not repair the whole Arabic repertoire.

`tests/font/912-make-arabic-script-fixtures.py` generates deterministic CC0
Ahem-derived fonts, Arabic-only `ccmp`, mark/mkmk anchors and physical-face
sentinels. **213 contracts** cover all **21** positives, **12** named/installed
matches for the six Extended-C marks, **43** negatives in four script
contexts (Latin, Arabic, both mixed orders), six ordinary/Inherited/matching controls and two Arabic-digit policy
controls. HarfBuzz 12.1.0 via uharfbuzz 0.52.0 specifies explicit
font/script runs, **RTL for Arabic**. Native manifest calls retain default
visual RTL; supplemental starter-inspection matching calls use logical order.

## Separate paragraph-bidi oracle

CSS paragraph bidi is distinct from script-run shaping. Python-bidi 0.6.7's
Python UAX9 algorithm uses **unicodedata2 17.0.0** classes, with scoped **AL**
DerivedBidiClass defaults for the 43 unassigned Extended-C values. Its source
indices must agree with python-bidi's separate Rust UAX9 implementation on
**distinct class-equivalent older representatives**. Rust is not claimed to
know every Unicode 17 assignment. All fixture paragraphs exclude paired
brackets, explicit formatting and mirrored characters, so preserving bidi
classes and source positions preserves their UAX9 ordering contract. This
method validates paragraph order without either engine's bidi tables or
screenshots. FontTools/HarfBuzz outlines plus these visual source clusters
predict CLI ink extent and solid-black area.

No Arabic joining/reordering algorithm, general ScriptExtensions/bidi,
normalization, matching algorithm, source/style/range/member order,
discovery cap, loader, owner/cache, API, allocation or runtime dependency
change is intended. Existing Arabic digit and Inherited policy is preserved.

## Reproduce

```sh
python3 -m pip install --target build/912-python-deps fonttools==4.61.1 uharfbuzz==0.52.0 python-bidi==0.6.7 unicodedata2==17.0.0 lxml
PYTHONPATH=build/912-python-deps python3 tests/font/912-make-arabic-script-fixtures.py
make -j2 all
python3 tests/font/912-build-cli-fixture.py
python3 tests/font/912-check-arabic-script-render.py
make suite SUITE=tests/suites/912-arabic-script-itemization.cpp
# Push first; run exclusively:
make -j2 asan-suite SUITE=tests/suites/912-arabic-script-itemization.cpp
# Alone, preserved pristine configured CLI host:
python3 tests/font/912-measure-arabic-script-cost.py --before build/912-cli-before --reps 31
```

## Verification status

Measured on production `5c838436d`, fixture head `b089c33b3`, against
pristine main `08cf86841`:

- Baseline native suite fails check **11**, first U+10EC2 feature contract
  (same failure before the two appended digit controls).
- Baseline CLI **180/213**; exactly **33** failures: all **21** Extended-C
  scalars and **12** named/installed mark matches. All **172** hole-context
  rows and eight ordinary/Inherited/digit controls pass before and after.
- Corrected native **7752 checks**, corrected real CLI **213/213** pass.
- Production changes only the Arabic predicate and its scoped comment.

**Canonical own-suite ASan/UBSan: 7752 checks pass**, no report, on
production `5c838436d`, fixture `b089c33b3`, metadata/provenance head
`bd6fa10e8`. The exact `make -j2 asan-suite
SUITE=tests/suites/912-arabic-script-itemization.cpp` ran exclusively after
the production/fixture pushes. Broad gates pass below; earlier CLI controls
and costs are pending; the pull request remains draft/WIP. No speedup or
memory-saving claim. General Arabic repertoire/ScriptExtensions,
joining/reordering, larger cluster matching, bidi/browser parity and font
discovery/loading/cache resource policies remain open.

Phase 912 bidi provenance: the committed, SHA256-pinned Unicode17
`912-DerivedBidiClass-17.0.0.txt` supplies explicit classes and normative
`@missing` defaults; unicodedata2 17.0.0 must independently agree on assigned
fixture scalars. Source revision:
`unicode-org/unicodetools@48afe632bf194a20bcd27c3488b49dc23274b684`,
`unicodetools/data/ucd/17.0.0/extracted/DerivedBidiClass.txt`. Original header
and Unicode License V3 are retained (`912-Unicode-LICENSE.txt`). Thus the
AL default is checked from upstream data, not assumed from engine behavior.

## Broad regression gates

Measured on production `5c838436d`, fixture `b089c33b3`, provenance/
documentation head `91c5613eb`, against preserved pristine main `08cf86841`:

- All **871 engine suites + 114 cross-origin checks** pass, including every
  earlier script-identity suite and matching/resource-bound controls.
- HTML **1973/1973**, JS **1154/1158**, DOM **678/678**, URL **1188/1188**,
  XML **1718/1718 + 261 canonical forms / 2585 documents**; WPT **9570/9824**,
  **254** listed failures, **zero unlisted**. No expectation/floor change.
- parse5 **6000** generated pages: **zero corrected differences**. XML
  differential **4000 documents**, **3958** agree with both references,
  **zero DIFFER**, 13 reference disagreements, 29 invalid versions refused;
  **3000** unchanged round trips.
- Render **77/78 + 1 recorded failure**, body-origin **41/41**, Canvas PNG
  **45016/45016**. Strict pristine/current RGBA comparisons: **78 + 41 = 119
  pages**, **zero changed pixels**, tolerance zero.
- Complete isolated `make -j1 fuzz` passes: **400** parser mutations,
  **400** pipeline runs, XML **600 mutations / 3074-document pool**,
  **2400** media cases, **5009** color cases, Brotli **53 valid / 49 cap /
  6 invalid / 2000 mutations**, network **57 curated + 150 mutations**,
  all **4/4** planted faults caught. **Zero findings.**

Commands: `make -j2 test`; `make conformance js-conformance dom-conformance
url-conformance xml-conformance wpt diff-trees diff-xml render-conformance`;
`make diff-render BEFORE=build/litebird-before-912 AFTER=build/litebird`;
repeat with `DIFF_RENDER_ARGS="--suite tests/render/body-origin.json"`.
Python lxml is installed in excluded `build/912-python-deps`; no runtime
package or generated build artifact is committed.
