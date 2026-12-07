# Phase 890: Hebrew shaping uses exact script identity

Roadmap Tier 1 fonts/shaping, task 656; finding 890.

## Scope and independent contract

Pristine main `0c8089e42` recognizes the complete Hebrew block and the
U+FB1D..FB4F presentation-form span as strong Hebrew. Independent Node
Unicode 17 and fontTools 4.61.1 (Scripts-17.0.0) inventories agree over all
Unicode scalars: **134** have Script=Hebrew (`Hebr`). **29** values in those
old spans are unassigned, not strong Hebrew. All actual Hebrew characters
must remain covered; the holes must retain the existing contextual policy.

Exact Unicode 17 ranges: U+0591..05C7, U+05D0..05EA, U+05EF..05F4,
U+FB1D..FB36, U+FB38..FB3C, U+FB3E, U+FB40..FB41, U+FB43..FB44,
U+FB46..FB4F. The independently generated manifest records every scalar,
mark classification, range, negative value and font cmap/hash.

`tests/font/890-make-hebrew-script-fixtures.py` generates deterministic CC0
Ahem-derived fixtures with physical-face sentinels, Hebrew-only `ccmp`,
mark/mkmk anchors and explicit HarfBuzz script runs. **360 contracts** cover
all **134** positives, **104** named/installed Hebrew mark matches, all **29**
negatives in Latin/Hebrew/both mixed contexts, and six ordinary, Inherited
and matching controls. No expected result comes from this engine.

Reference Hebrew runs explicitly use **RTL**; native manifest comparisons
use the public API’s default visual RTL. Supplemental matching-only starter
inspection deliberately disables visual ordering. CSS paragraph bidi is a
separate operation: python-bidi 0.6.7’s Python UAX9 engine retains source
indices and must agree with its separate Rust engine on every display
string. For unassigned values, the scoped DerivedBidiClass default is R,
checked by that independent display agreement. Glyph outlines and these
visual clusters predict CLI ink/area; no engine screenshot or bidi table
supplies an expectation.

No ScriptExtensions, general bidi, Hebrew shaping/reordering algorithms,
normalization, matching algorithms, source/style/range/member ordering,
discovery caps, loader, owner/cache lifetime, API or runtime dependency
change is intended. General font fallback and reference-browser parity
remain open.

## Reproduce

```sh
python3 -m pip install --target build/890-python-deps fonttools==4.61.1 uharfbuzz==0.52.0 python-bidi==0.6.7 lxml
PYTHONPATH=build/890-python-deps python3 tests/font/890-make-hebrew-script-fixtures.py
make -j2 all
python3 tests/font/890-build-cli-fixture.py
python3 tests/font/890-check-hebrew-script-render.py
make suite SUITE=tests/suites/890-hebrew-script-itemization.cpp
# Push before this canonical own-suite sanitizer, run exclusively:
make -j2 asan-suite SUITE=tests/suites/890-hebrew-script-itemization.cpp
# Alone, against a preserved pristine configured host:
python3 tests/font/890-measure-hebrew-script-cost.py --before build/890-cli-before --reps 31
```

## Verification status

Measured on production `7870ba8f4`, against pristine main `0c8089e42`:

- Baseline native suite fails check **8584**, `latin-590` (U+0590).
- Baseline CLI **273/360**; exactly **87** failures: all **29** holes in
  Latin/Hebrew→Latin/Latin→Hebrew contexts. All **134** positives, **104**
  mark matches, **29** same-Hebrew hole contexts and six controls pass.
- Corrected native **13044 checks**, corrected CLI **360/360** pass.
- Font/manifest regeneration is byte-identical (SHA256 checked).
- Production changes only the Hebrew predicate and its scoped comment.

**Canonical own-suite ASan/UBSan: 13044 checks pass**, no report, on
production `7870ba8f4` (documentation head `bd2cdf239`). The exact
`make -j2 asan-suite SUITE=tests/suites/890-hebrew-script-itemization.cpp`
command ran exclusively after the production push. Full gates, earlier
controls and isolated costs are pending. The pull request remains draft/WIP. No performance or
memory-saving claim.
