# Phase 833: Lao script is not Lao block membership

## Defect and bounded repair

Pristine main `471467b7c` labels U+0E80..0EFF as strong Lao. Unicode 17
Script=Lao contains **83** scalars in **11** exact ranges; the block also
contains **45** unassigned holes. Between Latin or unlike strong neighbors,
those holes incorrectly select Lao-only OpenType features.

This ROADMAP Tier 1 fonts/shaping slice replaces only the Lao predicate.
All actual Lao scalars and existing Common/Inherited contextual handling
remain: matching strong neighbors adopt that script; unlike neighbors use
Latin. No general ScriptExtensions, normalization algorithm, Lao
preprocessing, matcher, source/style/range/member order, discovery cap,
owner/cache lifetime, loader or public API changes. No allocation, retained
cache or runtime dependency is added.

## Independent witnesses

`833-make-lao-script-fixtures.py` exhausts Node Unicode 17 Script=Lao and
independently checks every scalar with fontTools **4.61.1**, explicitly
asserting Scripts-17.0.0. Both enumerate all 45 negatives in the old span.
Three deterministic fonts derive from vendored public-domain/CC0 Ahem.
Lao-only `ccmp` changes glyph IDs, advances and solid ink; mark/mkmk anchors
and physical-face sentinels distinguish script/font selection from nominal
cmap coverage. Source/generated hashes, cmaps, versions, ranges and **303**
explicit HarfBuzz contracts are recorded: **83** positive script witnesses,
**34** named/installed Lao-mark matches, **180** negative contracts (each
hole in Latin, Lao and both mixed contexts), four ordinary/Inherited controls
and two named/installed Lao + Inherited-mark matches. HarfBuzz 12.1.0 /
uharfbuzz 0.52.0 supplies explicit font/script runs, not CSS matching choices.

The native suite compares exact glyph/advance/offset/font/original UTF-8
rows, retains owners across resets/eviction, and checks range/member/source/
slant/weight semantics, excluded continuations, matching bounds, installed
caps and CSS layout. A supplementary nominal glyph exercises original
3/4-byte offsets without pretending Lao has a supplementary repertoire.
The test-only host configures fonts through public APIs, then invokes
unmodified `src/main.cpp`. Independent PNG readback compares predicted solid
ink/area, not engine screenshot expectations or browser glyph parity.

```sh
python3 -m pip install --target build/833-python-deps fonttools==4.61.1 uharfbuzz==0.52.0 lxml
PYTHONPATH=build/833-python-deps python3 tests/font/833-make-lao-script-fixtures.py
# Preserve pristine main before changing production:
make -j2 all
cp build/litebird build/litebird-before-833
python3 tests/font/833-build-cli-fixture.py --output build/833-cli-before
python3 tests/font/833-check-lao-script-render.py --binary build/833-cli-before
make suite SUITE=tests/suites/833-lao-script-itemization.cpp
# Apply repair, then:
make -j2 all
make suite SUITE=tests/suites/833-lao-script-itemization.cpp
python3 tests/font/833-build-cli-fixture.py
python3 tests/font/833-check-lao-script-render.py
# Push first, canonical own sanitizer only:
make -j2 asan-suite SUITE=tests/suites/833-lao-script-itemization.cpp
# Alone after other gates:
python3 tests/font/833-measure-lao-script-cost.py --before build/833-cli-before --reps 31
```

## Verification status

Pristine main `471467b7c` configured CLI is **168/303**: exactly **135**
Latin/mixed negative contexts fail. All 83 actual Lao witnesses, 34 Lao-mark
matching contracts, 45 same-Lao negative contexts and six controls pass.
Native baseline aborts at check **4239**, U+0E80. Production `6c8b5b4a1`
passes **11000 normal + 11000 canonical ASan/UBSan checks**, no report,
and CLI **303/303**, retaining existing Lao
SARA AM preprocessing and mark handling. A fixture-adaptation typo in a
supplementary-selector control was corrected to actual U+E0100; both native
and CLI baselines were rerun with corrected fixtures before recording these
results. Canonical sanitizer ran after push on documentation head
`82b53107e`. Broad gates, strict pixels, earlier font CLI controls and costs
are pending; draft retained.

## Still open

General Script/ScriptExtensions itemization, larger/cross-member matching,
full Lao/complex-script shaping and reference-browser parity, discovery/
loading and future Unicode-version adoption remain separate work. Task 656
is not complete because one script predicate is exact.
