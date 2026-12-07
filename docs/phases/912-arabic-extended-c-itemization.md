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
the production/fixture pushes. Broad gates, earlier CLI controls and costs
are pending; the pull request remains draft/WIP. No speedup or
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
