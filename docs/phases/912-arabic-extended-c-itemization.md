# Phase 912: Arabic Extended-C keeps its Arabic script identity

Roadmap Tier 1 fonts/shaping, task 656; finding 912.

## Scope and independent contract

Pristine main `08cf86841` omits Arabic Extended-C (U+10EC0..10EFF) from
`classify_codepoint_script`. Independent Node Unicode 17 and fontTools 4.61.1
(Scripts-17.0.0) inventories agree over every Unicode scalar: **1413** have
Script=Arabic, **21** of them in Extended-C: **U+10EC2..10EC7,
U+10ED0..10ED8, U+10EFA..10EFF**. The other **43** block values are unassigned,
not strong Arabic, and must remain contextual. This work adds only these
three assigned ranges; it does not repair the whole Arabic repertoire.

`tests/font/912-make-arabic-script-fixtures.py` generates deterministic CC0
Ahem-derived fonts, Arabic-only `ccmp`, mark/mkmk anchors and physical-face
sentinels. **213 contracts** cover all **21** positives, **12** named/installed
matches for the six Extended-C marks, **43** negatives in four script
contexts (Latin, Arabic, both mixed orders), six ordinary/Inherited/matching controls and two Arabic-digit policy
controls. HarfBuzz 12.1.0 via uharfbuzz 0.52.0 specifies explicit
font/script runs, **RTL for Arabic**. Native manifest calls retain default
visual RTL; supplemental starter-inspection matching calls use logical order.

## Separate paragraph-bidi oracle

CSS paragraph bidi is distinct from script-run shaping. Python-bidi 0.6.7's
Python UAX9 algorithm uses pinned Unicode17 DerivedBidiClass explicit/default
classes, checked against **unicodedata2 17.0.0** on assigned scalars. Its source
indices must agree with python-bidi's separate Rust UAX9 implementation on
**distinct class-equivalent older representatives**. Rust is not claimed to
know every Unicode 17 assignment. All fixture paragraphs exclude paired
brackets, explicit formatting and mirrored characters, so preserving bidi
classes and source positions preserves their UAX9 ordering contract. This
method validates paragraph order without either engine's bidi tables or
screenshots. FontTools/HarfBuzz outlines plus these visual source clusters
predict CLI ink extent and solid-black area.

No Arabic joining/reordering algorithm, general ScriptExtensions/bidi,
normalization, matching algorithm, source/style/range/member order,
discovery cap, loader, owner/cache, API, allocation or runtime dependency
change is intended. Existing Arabic digit and Inherited policy is preserved.

## Reproduce

```sh
python3 -m pip install --target build/912-python-deps fonttools==4.61.1 uharfbuzz==0.52.0 python-bidi==0.6.7 unicodedata2==17.0.0 lxml
PYTHONPATH=build/912-python-deps python3 tests/font/912-make-arabic-script-fixtures.py
make -j2 all
python3 tests/font/912-build-cli-fixture.py
python3 tests/font/912-check-arabic-script-render.py
make suite SUITE=tests/suites/912-arabic-script-itemization.cpp
# Push first; run exclusively:
make -j2 asan-suite SUITE=tests/suites/912-arabic-script-itemization.cpp
# Alone, preserved pristine configured CLI host:
python3 tests/font/912-measure-arabic-script-cost.py --before build/912-cli-before --reps 31
```

## Verification status

Measured on production `5c838436d`, fixture head `b089c33b3`, against
pristine main `08cf86841`:

- Baseline native suite fails check **11**, first U+10EC2 feature contract
  (same failure before the two appended digit controls).
- Baseline CLI **180/213**; exactly **33** failures: all **21** Extended-C
  scalars and **12** named/installed mark matches. All **172** hole-context
  rows and eight ordinary/Inherited/digit controls pass before and after.
- Corrected native **7752 checks**, corrected real CLI **213/213** pass.
- Production changes only the Arabic predicate and its scoped comment.

**Canonical own-suite ASan/UBSan: 7752 checks pass**, no report, on
production `5c838436d`, fixture `b089c33b3`, metadata/provenance head
`bd6fa10e8`. The exact `make -j2 asan-suite
SUITE=tests/suites/912-arabic-script-itemization.cpp` ran exclusively after
the production/fixture pushes. Broad gates, earlier CLI controls and costs
are complete below. No speedup or
memory-saving claim. General Arabic repertoire/ScriptExtensions,
joining/reordering, larger cluster matching, bidi/browser parity and font
discovery/loading/cache resource policies remain open.

Phase 912 bidi provenance: the committed, SHA256-pinned Unicode17
`912-DerivedBidiClass-17.0.0.txt` supplies explicit classes and normative
`@missing` defaults; unicodedata2 17.0.0 must independently agree on assigned
fixture scalars. Source revision:
`unicode-org/unicodetools@48afe632bf194a20bcd27c3488b49dc23274b684`,
`unicodetools/data/ucd/17.0.0/extracted/DerivedBidiClass.txt`. Original header
and Unicode License V3 are retained (`912-Unicode-LICENSE.txt`). Thus the
AL default is checked from upstream data, not assumed from engine behavior.

## Broad regression gates

Measured on production `5c838436d`, fixture `b089c33b3`, provenance/
documentation head `91c5613eb`, against preserved pristine main `08cf86841`:

- All **871 engine suites + 114 cross-origin checks** pass, including every
  earlier script-identity suite and matching/resource-bound controls.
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
`make diff-render BEFORE=build/litebird-before-912 AFTER=build/litebird`;
repeat with `DIFF_RENDER_ARGS="--suite tests/render/body-origin.json"`.
Python lxml is installed in excluded `build/912-python-deps`; no runtime
package or generated build artifact is committed.

## Earlier CLI controls and isolated costs

All **23** earlier CLI checks pass after rebuilding **18** configured hosts:
661 12/12; 669 3/3; 684 11/11; 686 14/14; 693 14/14; 707 14/14;
718 15/15; 721 20/20; 734 26/26; 742 26/26; 753 83/83; 768 194/194;
777 153/153; 788 672/672; 796 732/732; 807 255/255; 821 122/122;
825 292/292; 833 303/303; 854 134/134; 863 96/96; 871 162/162;
890 360/360. Run each numbered `tests/font/*-build-cli-fixture.py` where
present, then its `*-check-*-render.py` (669 uses `*-check-failed-font-loading.py`).

Two exclusive cost runs on `e69597ca6`: **31 repetitions each**, one warmup,
rotating pristine/copied-pristine/current native child process order, **200
lines** each. Median wall milliseconds are below; each cell is
**pristine / pristine-copy / current**. The copy checks process noise.

| Workload | Run 1 ms | Run 2 ms |
| --- | --- | --- |
| System control | 49.946 / 49.316 / 49.555 | 46.162 / 44.992 / 45.423 |
| Ordinary | 47.919 / 47.405 / 47.309 | 46.764 / 46.311 / 47.007 |
| Greek control | 44.254 / 44.439 / 45.124 | 43.500 / 43.175 / 46.810 |
| Inherited | 47.071 / 45.852 / 44.308 | 43.149 / 42.862 / 43.301 |
| Arabic Inherited | 45.948 / 46.409 / 46.906 | 45.533 / 45.322 / 45.655 |
| Named ordinary mark | 44.997 / 45.012 / 44.645 | 47.132 / 45.635 / 45.839 |
| Extended-C supplement | 47.511 / 46.371 / 47.306 | 49.236 / 46.852 / 49.048 |
| Latin holes | 46.575 / 47.622 / 47.989 | 46.784 / 46.984 / 46.917 |
| Arabic holes | 45.258 / 45.396 / 45.693 | 46.400 / 45.952 / 46.819 |
| Mixed holes | 49.775 / 50.845 / 50.388 | 46.386 / 46.750 / 46.879 |
| Extended-C named mark | 46.482 / 47.480 / 46.170 | 46.157 / 46.422 / 45.983 |
| Extended-C installed mark | 45.799 / 46.656 / 45.117 | 46.459 / 45.784 / 45.282 |
| Installed ordinary mark | 44.715 / 45.071 / 45.965 | 51.994 / 50.622 / 49.482 |

All ten invariant-work rows retain **exactly identical pixels**. Only the
three intended Extended-C rows change pixels; those are **different work**,
not speedups. Greek control is slower by **0.870 ms / 2.0%** and
**3.310 ms / 7.6%** versus pristine in these runs; this includes full process
startup/render/PNG, not isolated shaping. It is a measured cost, not hidden
by the much smaller pristine-copy spread in that second run. No speedup,
no zero-overhead claim, and no performance floor is changed.

Median peak RSS across rows: run1 pristine **26264–27128 KiB**, copy
**26232–27116**, current **26008–26728**; run2 pristine **26248–27152**,
copy **26260–27140**, current **25964–26796**. Process/layout variation is not
an attributable memory saving. No production allocation was added. Normal
binary bytes remain **17328680 → 17328680**, configured CLI bytes
**17342096 → 17342096**. These are this build's file sizes, not resident size.

Generator reruns preserve all three font and oracle SHA256s; Python
compilation, documentation/suite shape, number and whitespace checks pass.
The bounded repair is complete; CI and watch-aware landing follow.

## First main refresh after the watch ended

The first handoff head `707dd6abd` passed all eleven plain-build CI jobs;
the watch ended before landing it. Main advanced to `f6d5bcee7`; merged
cleanly in `7bdc89a5e`. Verification below is on pushed head `4ea32871b`.
No script/matching production edit was needed. `912-build-main-control.py`
asserts **only FontRenderer.cpp differs in all executable sources/headers**,
compiles main's exact version and relinks against the same other objects.
This creates same-main normal/configured references without a second branch.

- Full gates rerun: **875 engine suites +114 cross-origin checks**, all
  conformance/WPT/tree/XML/render gates above retain their results. Same-main
  strict **119-page** comparison: **zero differences**, tolerance zero.
- Same-main configured CLI **180/213 → 213/213**, the same33 repaired rows.
- Exact canonical own ASan/UBSan rerun exclusively after push: **7752**
  checks, no report. Complete exclusive `make -j1 fuzz` rerun: **zero findings**.
- Another exclusive **31-repetition** rotating cost run, one warmup, same
  200-line workloads; each cell is **main / main-copy / current** milliseconds:

| Workload | Refreshed cost ms |
| --- | --- |
| System | 49.247 / 48.676 / 47.974 |
| Ordinary | 49.949 / 48.901 / 48.466 |
| Greek control | 45.960 / 44.890 / 44.907 |
| Inherited | 45.212 / 44.660 / 44.626 |
| Arabic Inherited | 48.916 / 48.432 / 49.830 |
| Named ordinary mark | 48.516 / 48.543 / 48.908 |
| Supplement | 50.310 / 50.080 / 51.019 |
| Latin holes | 50.032 / 52.007 / 49.586 |
| Arabic holes | 52.884 / 49.469 / 50.860 |
| Mixed holes | 57.171 / 54.371 / 53.734 |
| Extended-C named mark | 49.259 / 51.495 / 48.904 |
| Extended-C installed mark | 48.407 / 48.690 / 48.236 |
| Installed ordinary mark | 50.157 / 50.962 / 50.165 |

All ten invariant rows retain exact pixels; three intended rows differ.
The earlier Greek slowdown does **not** reproduce on this main/build, but
is retained above. Arabic Inherited is **0.914 ms / 1.9% slower** in this
run; no claim of speedup or zero overhead. Peak RSS median ranges are
**26332–27152 / 26292–27216 / 25968–26840 KiB**, not a memory-saving claim.
Normal file bytes **17353792 → 17353776** and configured bytes
**17367192 → 17367192** (layout/build-size noise, not an optimization).

Reproduce after `make all` and `912-build-cli-fixture.py`:
`python3 tests/font/912-build-main-control.py --main-ref f6d5bcee74688562cc1dc8faadb46a7ae21d797b`;
use `build/litebird-main-refresh-912` as strict diff BEFORE, and
`build/912-cli-main-refresh` as CLI/cost `--binary`/`--before`. No build
artifacts committed. The original23 earlier CLI checks remain historical
results on the pre-refresh production head; refreshed full native gates
cover all their suites again.

## Second (last) main refresh

Head `8f7b59329` passed all eleven plain-build CI jobs, but main advanced
again with #901's JS evaluator work. Merged `1f3da1e62` cleanly and pushed
`4172ec0ad`. This is the second main refresh; no further main chase.
The same normal gates rerun successfully: **876 engine suites +114
cross-origin checks**, conformance/corpus/tree/XML/render results unchanged,
strict **119-page** same-main pixels unchanged, configured same-main CLI
**180/213 → 213/213**. Canonical own ASan/UBSan **7752 checks** rerun
exclusively after push, no report, followed by another exclusive complete
`make -j1 fuzz`: **zero findings**. No production edit beyond the original
three assigned Arabic ranges.

Fourth exclusive **31-repetition** cost run, same methodology, medians
**main / main-copy / current** milliseconds:

| Workload | Final refreshed cost ms |
| --- | --- |
| system | 47.425 / 46.800 / 48.992 |
| ordinary | 49.554 / 46.553 / 47.406 |
| greek-control | 46.879 / 44.718 / 44.165 |
| inherited | 43.618 / 43.031 / 42.526 |
| arabic-inherited | 46.703 / 45.878 / 45.325 |
| named-mark | 46.934 / 45.320 / 46.569 |
| supplement | 50.196 / 48.549 / 50.211 |
| unassigned-latin | 45.366 / 44.794 / 45.059 |
| unassigned-arabic | 47.330 / 44.774 / 46.848 |
| mixed | 47.522 / 47.021 / 46.318 |
| extended-mark | 45.738 / 44.868 / 45.541 |
| extended-installed | 45.230 / 44.991 / 44.807 |
| installed | 45.068 / 45.181 / 45.310 |

All ten invariant pixel rows remain exactly equal; only the three intended
rows change. System control is **1.567 ms /3.3% slower** in this run;
installed ordinary mark **0.242 ms /0.5% slower**. The prior Greek and Arabic
Inherited slowdowns do not reproduce here, but remain in the record. These
are full child-process render/PNG costs: no speedup or zero-overhead claim.
Peak-RSS median ranges **26308–27060 / 26312–27064 / 26188–27004 KiB**, no memory-saving claim.
Normal file bytes **17380856 →17380840**; configured **17394256 →17394256**.
Use the guarded main-control builder above with
`--main-ref 1f3da1e621ad0f53ba1088ccf91e2b5496860915` to reproduce final
same-main controls. Documentation/suite shape, number, Python compilation
and whitespace checks pass before the last push.
