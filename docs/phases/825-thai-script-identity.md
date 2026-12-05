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
and Thai mark handling; no preprocessing code changes. Broad gates, strict pixels, earlier CLI controls and costs are pending. Draft retained.

## Still open

General Script/ScriptExtensions itemization, larger/cross-member matching,
complex-script shaping/reference parity, discovery/loading and future
Unicode-version adoption remain separate work. This predicate repair makes
no claim to complete Thai shaping or font-family fallback; task 656 remains
open.
