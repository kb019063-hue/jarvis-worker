# Phase 927: shared danda punctuation is contextual, not strong Devanagari

Roadmap Tier 1 fonts/shaping, task 656; finding 927.

## Scope

Independent exhaustive Unicode17 Node and fontTools4.61.1 Script inventories
agree on **164** Devanagari scalars. In the core block the only non-Devanagari
values are Inherited U+0951..0954 (already handled first) and Common
U+0964/U+0965. The existing whole-block predicate incorrectly forces the
latter into Dev2 even in Latin or Greek contexts.

Bound the core predicate to actual Script=Devanagari. Preserve both extension
blocks, all164 positive scalars and existing Inherited/digit/Common-context
policies. This is not a new ScriptExtensions algorithm, Indic normalization,
reordering/syllable work, matching/discovery/loading/cache/API/resource change.
Danda has Script_Extensions including Devanagari and other Indic scripts;
this task must not claim punctuation can never shape with Dev2. Identical
Devanagari neighbors must keep it in that plan.

## Independent fixtures

`tests/font/927-make-devanagari-script-fixtures.py` generates four deterministic
Ahem-derived fonts and **195** explicit HarfBuzz contracts: **164** individual
scalar plans, **18** danda contracts (two characters in nine contexts),
**8** Inherited-mark contracts, **4** named/installed matching controls and
one ordinary control. Each scalar is isolated from Indic syllable reordering,
which remains open. Fonts have no dotted-circle glyph. HarfBuzz12.1.0 via
uharfbuzz0.52.0 shapes explicit font/script runs. No engine output supplies
expected glyphs/advances/clusters/ink. All paragraphs are LTR; the fixtures
do not exercise bidi or complex Indic syllables.

## Reproduce

```
python3 -m pip install --target build/927-python-deps fonttools==4.61.1 uharfbuzz==0.52.0 lxml
PYTHONPATH=build/927-python-deps python3 tests/font/927-make-devanagari-script-fixtures.py
make -j2 all
python3 tests/font/927-build-cli-fixture.py
python3 tests/font/927-check-devanagari-script-render.py
make suite SUITE=tests/suites/927-devanagari-script-itemization.cpp
# After pushing, alone:
make -j2 asan-suite SUITE=tests/suites/927-devanagari-script-itemization.cpp
```

## Status

Pristine `3b6e1d5e5` native fails check **4116**, first Latin U+0964
context. Configured real CLI **179/195**, exactly16 failed danda rows;
all164 strong repertoire witnesses, both Dev2-surrounded danda and all
Inherited/matching/ordinary controls pass. Production `3ca1f64` repairs exactly those16 contracts: **195/195 CLI**,
**5209 native checks** pass. All164 repertoire guards, equal-Devanagari
danda and Inherited/matching controls are unchanged. Canonical own **ASan/UBSan5209 checks pass**, no report. Exact command
`make -j2 asan-suite SUITE=tests/suites/927-devanagari-script-itemization.cpp`
ran exclusively after production/fixture push (`3ca1f64` production,
`37fbf11` behavior fixtures; documentation/provenance head `e97061f`).
Broad regression, earlier CLI and isolated cost gates pass below. No performance
claim. General ScriptExtensions, Indic syllable reordering and broader
cluster matching remain open.

## Independent oracle refinement and separate normalization finding

The initial full-coverage font exposed **ten pre-existing Indic normalization
mismatches** in addition to the16 targeted danda rows: U+0929/U+0934 and
U+0958..095F. HarfBuzz decomposes those into a covered nukta; the engine's
Dev2 path does not. Do not change that algorithm in this task. A fourth
`nominal` font has identical features but no U+093C cmap entry, isolating
these ten scalar script-plan witnesses from the separate normalization gap.
The rich font remains committed and `--diagnostic-normalization` runs the
unaltered independent HarfBuzz expectations: **0/10**, exit1, before repair.
[Open task](../tasks/927-devanagari-nukta-normalization.md) records exact
reproduction. This is not all-Indic shaping parity and the gap is not hidden
in a passing floor. The same ten diagnostic failures remain after repair. All164 single-scalar script plans remain guarded.

The final provenance-only manifest refinement records danda ScriptExtensions
and inherited core lists explicitly. Node confirms Script=Common and
Script_Extensions=Devanagari for both danda; independent fontTools agrees.
The five exact Devanagari ranges are asserted. No shaping contract changed.
Regeneration is byte-identical for all four fonts and the full manifest;
Python compilation, docs/suite shape, numbers and whitespace checks pass.

## Broad regression results

On production `3ca1f64`, behavior fixtures `37fbf11`, provenance/documentation
`d3d72a4`, against pristine main `3b6e1d5e5`:

- **890 engine suites +114 cross-origin checks** pass, including earlier
  script-identity, matching, normalization and resource-bound suites.
- HTML **1973/1973**, JS **1154/1158**, DOM **678/678**, URL **1188/1188**,
  XML **1718/1718 +261 canonical forms /2585 documents**; WPT **9570/9824**,
  **254 listed**, **zero unlisted** failures. No expectation/floor change.
- parse5 **6000** generated pages, **zero corrected differences**. XML
  **4000** differential documents: **3958** agree with both references,
  **zero DIFFER**,13 reference disagreements,29 invalid versions refused;
  **3000** unchanged round trips.
- Render **77/78 +1 recorded failure**, body-origin **41/41**, Canvas PNG
  **45016/45016**. Strict RGBA pristine/current **78+41=119 pages**:
  **zero differences**, tolerance zero.
- Complete exclusive `make -j1 fuzz`: **400** parser mutations, **400**
  pipeline runs, XML **600 mutations /3074-document pool**, **2400** media,
  **5009** colors, Brotli **53 valid /49 cap /6 invalid /2000 mutations**,
  network **57 curated +150 mutations**, all **4/4** planted faults caught.
  **Zero findings.**

Commands: `make -j2 test`, then `make conformance js-conformance
dom-conformance url-conformance xml-conformance wpt diff-trees diff-xml
render-conformance` sequentially; `make diff-render
BEFORE=build/litebird-before-927 AFTER=build/litebird`, then repeat with
`DIFF_RENDER_ARGS="--suite tests/render/body-origin.json"`; isolated
`PYTHONPATH=build/927-python-deps make -j1 fuzz`. Pinned dependencies live
only in excluded `build/927-python-deps`; no runtime dependency added.

Earlier configured-host CLI controls and isolated costs are complete below.

## Earlier CLI controls and measured costs

All **24** earlier real CLI checks pass after rebuilding **19** configured
hosts:661 12/12;669 3/3;684 11/11;686 14/14;693 14/14;707 14/14;
718 15/15;721 20/20;734 26/26;742 26/26;753 83/83;768 194/194;
777 153/153;788 672/672;796 732/732;807 255/255;821 122/122;
825 292/292;833 303/303;854 134/134;863 96/96;871 162/162;
890 360/360;912 213/213. Rebuild `tests/font/N-build-cli-fixture.py` for
N=693,718,721,734,742,753,768,777,788,796,807,821,825,833,854,863,871,890,912;
then run each numbered `*-check-*-render.py` (669 instead uses
`669-check-failed-font-loading.py`;684 uses `684-check-variation-render.py`).

Two exclusive cost runs on `d48c25feb` (production `3ca1f64`) versus preserved
pristine configured CLI from `3b6e1d5e5`. Each uses **31 repetitions**, one
warmup, rotating pristine/copied-pristine/current native child order and
**200 lines** per workload. Median wall milliseconds, each cell
**pristine / pristine-copy / current**:

| Workload | Run 1 ms | Run 2 ms |
| --- | --- | --- |
| system | 46.523 / 46.541 / 45.538 | 45.074 / 45.118 / 44.787 |
| ordinary | 48.401 / 48.834 / 46.604 | 47.904 / 48.229 / 47.836 |
| greek-control | 43.383 / 44.469 / 44.499 | 45.686 / 44.365 / 45.289 |
| latin-danda | 46.322 / 48.736 / 45.721 | 45.945 / 45.910 / 45.547 |
| deva-danda | 46.142 / 46.584 / 46.351 | 45.891 / 44.848 / 45.880 |
| greek-danda | 46.197 / 45.973 / 45.230 | 44.960 / 45.983 / 45.630 |
| mixed-danda | 46.002 / 45.486 / 45.352 | 48.028 / 50.661 / 47.951 |
| inherited | 45.379 / 42.967 / 43.376 | 44.798 / 45.331 / 45.263 |
| deva-inherited | 45.279 / 45.060 / 44.085 | 46.172 / 46.684 / 45.534 |
| extension | 44.154 / 44.226 / 45.107 | 46.422 / 47.675 / 46.007 |
| named-mark | 44.271 / 45.303 / 45.445 | 45.170 / 45.746 / 45.224 |
| installed | 43.381 / 43.222 / 44.872 | 45.377 / 45.476 / 45.258 |

All **nine invariant** pixel rows retain exact RGBA equality. Only the three
intended Latin/Greek/mixed danda rows differ; those do **different work**,
not a speedup. The first run includes slower invariant controls: installed
**1.491ms /3.4%**, named mark **1.174ms /2.7%**, Greek **1.116ms /2.6%**,
extension **0.953ms /2.2%** against pristine. These slowdowns do not reproduce
in run2 (named **+0.054ms /0.1%**, the others faster), but remain recorded.
This is whole-process startup/render/PNG, not isolated shaping. There is
**no speedup, no zero-overhead claim, no changed performance floor**.

Peak-RSS median ranges (pristine /copy /current):
- Run1: **26344–27112 / 26360–27120 / 26312–27100KiB**.
- Run2: **26340–27128 / 26332–27140 / 26320–27112KiB**.

These differences are not an attributable memory saving; no production
allocation was added. Normal binary bytes **17448216 →17448216**;
configured CLI **17465728 →17465728**. Build-file sizes are not resident size.

Reproduce alone:
`python3 tests/font/927-measure-devanagari-script-cost.py --before build/927-cli-before --reps 31`.
Preserve the pristine configured host with
`927-build-cli-fixture.py --output build/927-cli-before` before applying the
predicate repair. Source/font/oracle generation is deterministic at pinned
versions. All final documentation/suite-shape, number, Python compilation
and whitespace checks pass. The bounded task is complete; CI and
watch-aware landing follow. General ScriptExtensions, Indic normalization/
reordering, broader clusters and discovery/loading/cache policies remain open.

## Main refresh for the documentation conflict

The first finished head `e30557fed` became conflicting only in AGENTS.md's
neighboring referrer-policy task row, so GitHub never started its CI. Took
it back to draft before pushing. Merged main `a1e5c52ec` in `3493b36a9`,
retaining main's updated row text and only our two new normalization-task
lines. No script/matching production change was needed.

On pushed `bba144e34`, all normal gates rerun: **895 engine suites +114
cross-origin checks**, the same conformance/corpus/tree/XML/render results,
strict same-main **119-page** pixels unchanged. The guarded
`927-build-main-control.py` asserts **only FontRenderer.cpp differs in all
executable sources/headers**, compiles main's exact version and relinks
against the same other objects. Same-main configured CLI **179/195 →195/195**,
exactly16 repaired rows; the separate normalization diagnostic remains
**0/10**, exit1. Canonical own **ASan/UBSan5209 checks** rerun exclusively
after push, no report; complete exclusive `make -j1 fuzz` rerun, zero findings.
The earlier24 CLI results above are historical on the pre-refresh head;
refreshed native gates cover their suites again.

A third exclusive **31-repetition** cost run, same methodology, medians
**main /main-copy /current** milliseconds:

| Workload | Refreshed ms |
| --- | --- |
| system | 48.469 / 46.123 / 46.872 |
| ordinary | 47.988 / 49.151 / 47.956 |
| greek-control | 44.531 / 43.122 / 43.617 |
| latin-danda | 46.411 / 46.110 / 45.290 |
| deva-danda | 47.654 / 47.288 / 46.513 |
| greek-danda | 45.175 / 44.885 / 44.682 |
| mixed-danda | 46.583 / 46.165 / 45.994 |
| inherited | 44.069 / 43.627 / 44.216 |
| deva-inherited | 45.037 / 43.803 / 44.353 |
| extension | 44.832 / 44.694 / 44.904 |
| named-mark | 45.439 / 46.027 / 45.334 |
| installed | 47.637 / 47.462 / 46.037 |

Nine invariant pixel rows remain exactly equal, three intended rows differ.
Inherited control **+0.147ms /0.3%** and extension **+0.072ms /0.2%** are slower
in this run; earlier installed/named/Greek slowdowns do not reproduce, but
remain recorded. No speedup or zero-overhead claim. Median peak-RSS ranges
**26452–27120 / 26356–27116 / 26052–26772KiB**, not an attributable saving.
Normal binary file bytes **17482912 →17482888**, configured CLI
**17504472 →17504472** (build/layout noise, not an optimization).

Reproduce after `make all` and `927-build-cli-fixture.py`:
`python3 tests/font/927-build-main-control.py --main-ref a1e5c52ec58a348970ce36f1189fac88def835f7`;
use `build/litebird-main-refresh-927` as strict diff BEFORE and
`build/927-cli-main-refresh` as CLI `--binary` /cost `--before`. No build
artifacts committed. Final docs/suite shape, numbers, Python compilation,
fixture determinism and whitespace checks pass before handback.
