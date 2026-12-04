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
CLI improves **564/672 → 672/672**. Broader verification and controlled cost
results are being gathered.

## Still open

General Unicode Script/ScriptExtensions itemization, full UAX #29/script-
specific fallback, larger/cross-member units, wider discovery/loading and
real-font shaping parity remain open. This completes only the Greek core
false-positive slice deferred by Phases 768 and 777, not all script predicates.
