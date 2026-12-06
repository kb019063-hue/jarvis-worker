# Phase 863: N’Ko shaping uses script identity, not block membership

Roadmap Tier 1 fonts/shaping, task 656; finding 863.

## Scope and independent contract

Pristine main `e145cf231` classifies all U+07C0..07FF as N’Ko. Independent
Node Unicode 17 and fontTools 4.61.1 (Scripts-17.0.0) inventories agree over
all Unicode scalars: **62** have Script=Nko (`Nkoo` ISO tag), in
**U+07C0..07FA and U+07FD..07FF**. The other two, **U+07FB and U+07FC**, are
unassigned. They must not force an N’Ko OpenType plan or RTL shaping run.
The existing contextual Common/Unknown policy should apply to them.

`tests/font/863-make-nko-script-fixtures.py` generates deterministic CC0
Ahem-derived fixtures with distinct physical-face sentinels, N’Ko-only
`ccmp`, mark/mkmk anchors and independently specified HarfBuzz script runs.
**96 contracts** cover all 62 positives, 20 named/installed N’Ko mark
matches, both negatives in Latin/N’Ko/both mixed contexts, and six ordinary,
Inherited and matching controls. No expected value comes from this engine.

Reference N’Ko runs explicitly use **RTL**; native manifest comparisons use
the public API’s default visual RTL. Supplemental matching-only starter
inspection deliberately disables visual ordering. CSS paragraph bidi is a
separate operation: python-bidi 0.6.7’s Python UAX9 engine retains source
indices and must agree with its separate Rust engine on every display
string. For the two unassigned values, the scoped DerivedBidiClass default
is R, checked by that independent display agreement. Glyph outlines and
these visual clusters predict CLI ink/area; no engine screenshot or bidi
table supplies an expectation.

No ScriptExtensions, general bidi, Arabic/N’Ko joining algorithms,
normalization, matching algorithms, source/style/range/member ordering,
discovery caps, loader, owner/cache lifetime, API or runtime dependency
change is intended. General font fallback and reference-browser parity
remain open.

## Reproduce

```sh
python3 -m pip install --target build/863-python-deps fonttools==4.61.1 uharfbuzz==0.52.0 python-bidi==0.6.7 lxml
PYTHONPATH=build/863-python-deps python3 tests/font/863-make-nko-script-fixtures.py
make -j2 all
python3 tests/font/863-build-cli-fixture.py
python3 tests/font/863-check-nko-script-render.py
make suite SUITE=tests/suites/863-nko-script-itemization.cpp
# Push before this canonical own-suite sanitizer, run exclusively:
make -j2 asan-suite SUITE=tests/suites/863-nko-script-itemization.cpp
# Run cost measurement alone against a preserved pristine configured host:
python3 tests/font/863-measure-nko-script-cost.py --before build/863-cli-before --reps 31
```

## Verification status

Measured on production `6244d3b`, against pristine main `e145cf231`:

- Baseline native suite fails check **2968**, `latin-7FB` (U+07FB).
- Baseline real CLI **90/96**; exactly six failures: both holes in Latin,
  N’Ko→Latin and Latin→N’Ko contexts. Both same-N’Ko contexts and all
  positives/mark matches/ordinary/Inherited controls already pass.
- Corrected native **3540 checks**, corrected real CLI **96/96** pass.
  All 62 positives and 20 N’Ko-mark matches are preserved.
- Font and manifest regeneration is byte-identical (SHA256 checked).
- Production predicate now covers only U+07C0..07FA and U+07FD..07FF;
  no other executable code changes.

**Canonical own-suite ASan/UBSan: 3540 checks pass**, no report, on
production `6244d3b` (documentation/generator head `09c345f`). The exact
`make -j2 asan-suite SUITE=tests/suites/863-nko-script-itemization.cpp`
command ran exclusively after the production push. Full gates, earlier
controls and isolated costs are pending. The pull request remains draft/WIP. No performance or
memory-saving claim.
