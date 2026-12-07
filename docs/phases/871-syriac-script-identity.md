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

Measured on production `e757884b`, against pristine main `966c74d9`:

- Baseline native suite fails check **4799**, `feature-860` (U+0860).
- Baseline real CLI **142/162**. Exactly **20** failures: all **11** supplement
  letters, plus all three holes in Latin/Syriac→Latin/Latin→Syriac contexts.
  All **77** old Syriac positives, **56** mark matches, three same-Syriac
  hole contexts and six controls already pass.
- Corrected native **5916 checks**, corrected real CLI **162/162** pass.
- Font and manifest regeneration is byte-identical (SHA256 checked).
- Production changes only the Syriac predicate and its scoped comment.

**Canonical own-suite ASan/UBSan: 5916 checks pass**, no report, on
production `e757884b` (documentation/cost-probe head `f5e7c099`). The exact
`make -j2 asan-suite SUITE=tests/suites/871-syriac-script-itemization.cpp`
command ran exclusively after the production push. Full gates, earlier font CLI controls and isolated costs pass below.
All local work is finished; CI and landing remain. No performance or
memory-saving claim.

## Broad regression gates

Measured on production `e757884b`, documentation/cost-probe head `32b43a97`,
against preserved pristine main `966c74d9`:

- All **854 engine suites + 114 cross-origin checks** pass, including prior
  N’Ko, Thaana, Lao, Thai, Armenian, Georgian, Cyrillic, Greek and Coptic suites.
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
`make diff-render BEFORE=build/litebird-before-871 AFTER=build/litebird`;
repeat with `DIFF_RENDER_ARGS="--suite tests/render/body-origin.json"`.
Python lxml is installed in excluded `build/871-python-deps`; no runtime
package or generated build artifact is committed.

## Earlier CLI controls and isolated costs

All **21** earlier font CLI checks pass on production `e757884b` with rebuilt
configured hosts: 661 **12/12**, 669 **3/3**, 684 **11/11**, 686 **14/14**,
693 **14/14**, 707 **14/14**, 718 **15/15**, 721 **20/20**, 734 **26/26**,
742 **26/26**, 753 **83/83**, 768 **194/194**, 777 **153/153**, 788
**672/672**, 796 **732/732**, 807 **255/255**, 821 **122/122**, 825
**292/292**, 833 **303/303**, 854 **134/134**, 863 **96/96**. Each has its own
committed `tests/font/N-check-*.py` runner. No expected result was changed.

Isolated costs on production `e757884b`, documentation head `4de79d13c`,
against pristine main `966c74d9`: 200-block pages, one warmup, **31 measured
repetitions**, rotating main / identical copied host / current. Native child
median wall milliseconds and current peak RSS KiB:

| Case | Main ms | Copy ms | Current ms | Current RSS KiB |
| --- | ---: | ---: | ---: | ---: |
| system | 43.524 | 43.699 | 43.057 | 26676 |
| ordinary | 44.293 | 43.649 | 44.554 | 25884 |
| greek-control | 41.341 | 40.655 | 41.337 | 26120 |
| inherited | 40.211 | 39.804 | 40.502 | 26092 |
| syriac-inherited | 42.604 | 42.944 | 43.228 | 26348 |
| named-mark | 43.070 | 41.976 | 42.181 | 26356 |
| supplement | 43.448 | 43.104 | 43.162 | 26156 |
| unassigned-latin | 43.631 | 43.501 | 43.115 | 26352 |
| unassigned-syriac | 41.104 | 41.619 | 40.981 | 25992 |
| mixed | 42.707 | 42.215 | 42.914 | 26188 |
| installed | 41.397 | 40.953 | 40.519 | 26312 |

Eight invariant cases assert identical decoded pixels. The supplement,
unassigned-Latin and mixed cases intentionally differ and are **not**
identical-work comparisons. Invariant deltas span **−2.1%..+1.5%**,
identical-copy drift reaches **2.5%**. No speedup is claimed; these
process/layout timings are observations, not performance floors. RSS is
about 25–27 MiB, no memory-saving claim. Production binary **17211968 bytes**
and configured host **17225384 bytes** are both unchanged in size. No
allocation or cache is added.

## Remaining scope

This repairs eleven missing Syriac script identities and three false
positives, not all Script/ScriptExtensions. General Syriac joining/reordering,
script-specific cluster matching, general bidi coverage, reference-browser
parity, font discovery, loading and cache/resource policies remain open as
described in task 656.
