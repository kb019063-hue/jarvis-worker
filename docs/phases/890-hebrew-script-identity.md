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
command ran exclusively after the production push. Full gates, earlier font CLI controls and isolated costs pass below.
All local work is finished; CI and landing remain. No performance or
memory-saving claim.

## Broad regression gates

Measured on production `7870ba8f4`, documentation head `ef3259f2d`, against
preserved pristine main `0c8089e42`:

- All **858 engine suites + 114 cross-origin checks** pass, including prior
  Syriac, N’Ko, Thaana, Lao, Thai, Armenian, Georgian, Cyrillic, Greek and
  Coptic suites.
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
`make diff-render BEFORE=build/litebird-before-890 AFTER=build/litebird`;
repeat with `DIFF_RENDER_ARGS="--suite tests/render/body-origin.json"`.
Python lxml is installed in excluded `build/890-python-deps`; no runtime
package or generated build artifact is committed.

## Earlier CLI controls and isolated costs

All **22** earlier font CLI checks pass on production `7870ba8f4` with rebuilt
configured hosts: 661 **12/12**, 669 **3/3**, 684 **11/11**, 686 **14/14**,
693 **14/14**, 707 **14/14**, 718 **15/15**, 721 **20/20**, 734 **26/26**,
742 **26/26**, 753 **83/83**, 768 **194/194**, 777 **153/153**, 788
**672/672**, 796 **732/732**, 807 **255/255**, 821 **122/122**, 825
**292/292**, 833 **303/303**, 854 **134/134**, 863 **96/96**, 871 **162/162**.
Each has its own committed `tests/font/N-check-*.py` runner. No expected
result was changed.

Isolated costs on production `7870ba8f4`, documentation head `e43637f43`,
against pristine main `0c8089e42`: 200-block pages, one warmup, **31 measured
repetitions**, rotating main / identical copied host / current. Native child
median wall milliseconds and current peak RSS KiB:

| Case | Main ms | Copy ms | Current ms | Current RSS KiB |
| --- | ---: | ---: | ---: | ---: |
| system | 38.591 | 37.128 | 38.038 | 26696 |
| ordinary | 35.547 | 35.526 | 35.921 | 25940 |
| greek-control | 34.342 | 34.837 | 33.925 | 26136 |
| inherited | 34.847 | 34.582 | 34.789 | 26148 |
| hebrew-inherited | 36.794 | 36.709 | 36.945 | 26356 |
| named-mark | 39.129 | 39.390 | 38.579 | 26364 |
| unassigned-latin | 40.725 | 41.122 | 40.232 | 26328 |
| unassigned-hebrew | 37.493 | 37.601 | 38.282 | 26024 |
| mixed | 38.943 | 38.714 | 39.466 | 26220 |
| installed | 36.777 | 36.448 | 36.884 | 26384 |

Eight invariant cases assert identical decoded pixels. Unassigned-Latin and
mixed cases intentionally differ and are **not** identical-work comparisons.
Invariant deltas span **−1.4%..+2.1%**, identical-copy drift reaches **3.8%**.
No speedup is claimed; these process/layout timings are observations, not
performance floors. RSS is about 25–27 MiB, no memory-saving claim.
Production binary **17212424 bytes** and configured host **17225840 bytes**
are both unchanged in size. No allocation or cache is added.

## Remaining scope

This repairs exactly 29 false positives, not all Script/ScriptExtensions.
General Hebrew shaping/reordering, script-specific cluster matching, general
bidi coverage, reference-browser parity, font discovery, loading and
cache/resource policies remain open as described in task 656.

## Main refresh after the watch cutoff

The watch ended without taking this pull request (it became ready after the
final lot’s cutoff). With no watch on, the merge helper required newer main
`bc10f0d1c`, merged as `b809e35ac` after returning to draft/WIP. On that tree,
**865 engine suites + 114 cross-origin checks**, the complete normal
conformance/differential/render/Canvas gates, rebuilt **360/360 CLI**, native
**13044** checks and canonical own ASan/UBSan **13044** checks pass without a
report. Refreshed complete isolated fuzz passes with zero findings and
all **4/4** planted network faults caught. Fresh main/current strict pixels
pass over **119 pages**, zero changed pixels, tolerance zero. Isolated costs
are recorded below. Earlier measurements above retain their original measured commits;
no timing or pixel result is silently relabeled as a refreshed measurement.

### Refreshed main controls and costs

The original main binary predates incoming layout changes, so it is **not**
used to assert pixel invariance after refresh. The reproducible test-only
control builder compiles pinned main’s whole `FontRenderer.cpp` translation
unit and links it with the unchanged common engine objects and main entry
point. It rejects any other executable source/header difference and requires
an up-to-date `make all`; it never alters the working source or another
branch. Engine link order matches the Makefile; configured-host link order
matches the CLI fixture builder.

```sh
python3 tests/font/890-build-main-control.py --main-ref bc10f0d1cd5491d826e8d7eed88c053d16fd1f64
make diff-render BEFORE=build/litebird-main-refresh-890 AFTER=build/litebird
make diff-render BEFORE=build/litebird-main-refresh-890 AFTER=build/litebird DIFF_RENDER_ARGS="--suite tests/render/body-origin.json"
python3 tests/font/890-measure-hebrew-script-cost.py --before build/890-cli-main-refresh --reps 31
```

Measured on merged implementation `b809e35ac` (documentation head
`c4a104bd4`), against pinned main `bc10f0d1c`, same isolated **31** measured
repetitions / one warmup / main-copy-current rotation / 200-block pages:

| Case | Main ms | Copy ms | Current ms | Current RSS KiB |
| --- | ---: | ---: | ---: | ---: |
| system | 36.999 | 36.537 | 37.845 | 26932 |
| ordinary | 40.248 | 39.641 | 39.715 | 26276 |
| greek-control | 37.334 | 36.331 | 36.206 | 26464 |
| inherited | 36.523 | 37.090 | 36.729 | 26480 |
| hebrew-inherited | 39.562 | 39.224 | 38.662 | 26720 |
| named-mark | 40.476 | 41.721 | 40.243 | 26736 |
| unassigned-latin | 41.821 | 40.901 | 39.012 | 26776 |
| unassigned-hebrew | 40.550 | 39.241 | 40.047 | 26428 |
| mixed | 41.116 | 42.337 | 41.302 | 26636 |
| installed | 37.923 | 38.925 | 38.455 | 26808 |

Eight invariant cases again assert identical pixels; two intentionally
changed boundary cases are not identical work. Invariant timing deltas
**−3.0%..+2.3%**, identical-copy drift up to **3.2%**: no speedup claim.
Refreshed main/current production binaries **17315208/17315192 bytes**;
configured main/current hosts **17332704/17332704 bytes**. RSS remains
about 25–27 MiB, no memory-saving claim. Prior twenty-two CLI controls retain
their original explicitly named measured commit, not a refreshed label.
All local work is finished again; CI and the merge helper decide landing.
