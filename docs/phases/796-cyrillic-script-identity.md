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
**651/732 → 732/732**. Broader regressions and controlled costs are pending.

## Still open

General Unicode Script/ScriptExtensions itemization, full UAX #29 and
script-specific fallback, larger/cross-member matching, wider discovery and
loading, and real-font shaping parity remain open. Other legacy script
predicates are not changed as part of this Cyrillic task.
