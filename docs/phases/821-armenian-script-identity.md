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
production push, on documentation head `ad126d95b`. Broad gates, strict
pixels and controlled costs are pending; the PR remains a draft.

## Still open

General Script/ScriptExtensions itemization, larger/cross-member cluster
matching, Indic syllable shaping, discovery/loading improvements, real-font
reference parity and full fallback remain open in task 656. WOFF2 and CFF
are not part of this predicate change. Unicode 18 adoption is a separate
versioned inventory update, not inferred from a newer build-time package.
