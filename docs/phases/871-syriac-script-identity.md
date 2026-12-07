# Phase 871: Syriac shaping uses complete script identity

Roadmap Tier 1 fonts/shaping, task 656; finding 871.

## Scope and independent contract

Pristine main `966c74d9` recognizes only U+0700..074F as Syriac. Independent
Node Unicode 17 and fontTools 4.61.1 (Scripts-17.0.0) inventories agree over
all Unicode scalars: **88** have Script=Syriac (`Syrc`), in **U+0700..070D,
U+070F..074A, U+074D..074F and U+0860..086A**. The last **11** letters
(Syriac Supplement) are omitted by the old predicate; **U+070E, U+074B and
U+074C** are unassigned block false positives. The existing contextual
Common/Unknown policy should apply to these three holes.

`tests/font/871-make-syriac-script-fixtures.py` generates deterministic CC0
Ahem-derived fixtures with distinct physical-face sentinels, Syriac-only
`ccmp`, mark/mkmk anchors and independently specified HarfBuzz script runs.
**162 contracts** cover all **88** positives, **56** named/installed Syriac
mark matches, all three negatives in Latin/Syriac/both mixed contexts, and
six ordinary, Inherited and matching controls. No expected value comes from
this engine.

Reference Syriac runs explicitly use **RTL**; native manifest comparisons
use the public API’s default visual RTL. Supplemental matching-only starter
inspection deliberately disables visual ordering. CSS paragraph bidi is a
separate operation: python-bidi 0.6.7’s Python UAX9 engine retains source
indices and must agree with its separate Rust engine on every display
string. For the three unassigned values, the scoped DerivedBidiClass default
is R, checked by that independent display agreement. Glyph outlines and
these visual clusters predict CLI ink/area; no engine screenshot or bidi
table supplies an expectation.

No ScriptExtensions, general bidi, joining algorithms, normalization,
matching algorithms, source/style/range/member ordering, discovery caps,
loader, owner/cache lifetime, API or runtime dependency change is intended.
General font fallback, Syriac joining/reordering completeness and
reference-browser parity remain open.

## Reproduce

```sh
python3 -m pip install --target build/871-python-deps fonttools==4.61.1 uharfbuzz==0.52.0 python-bidi==0.6.7 lxml
PYTHONPATH=build/871-python-deps python3 tests/font/871-make-syriac-script-fixtures.py
make -j2 all
python3 tests/font/871-build-cli-fixture.py
python3 tests/font/871-check-syriac-script-render.py
make suite SUITE=tests/suites/871-syriac-script-itemization.cpp
# Push before this canonical own-suite sanitizer, run exclusively:
make -j2 asan-suite SUITE=tests/suites/871-syriac-script-itemization.cpp
# Run cost measurement alone against a preserved pristine configured host:
python3 tests/font/871-measure-syriac-script-cost.py --before build/871-cli-before --reps 31
```

## Verification status

The independent generator passes: **88** Unicode 17 characters and **162**
explicit expected contracts. Baseline native/CLI, repaired checks, sanitizer,
full gates, earlier controls and isolated costs are pending. The pull request
remains draft/WIP. No performance or memory-saving claim.
