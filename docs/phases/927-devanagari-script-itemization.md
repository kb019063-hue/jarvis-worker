# Phase 927: shared danda uses local context without losing Indic boundaries

Roadmap Tier1 fonts/shaping, task656; finding927.

## Defect and final scope

The old U+0900..097F predicate treats shared danda U+0964/U+0965 as strong
Devanagari everywhere. Unicode17 assigns them **Script=Common**, with
Devanagari among their **Script_Extensions**. Forcing Dev2 selects the wrong
OpenType plan inside Latin/Greek/Cyrillic text. Simply making them follow the
old Common fallback is not enough: a browser correctly retains the supported
Devanagari plan in mixed Indic/Latin contexts too.

The final candidate makes the core classifier exact, preserving **all164**
Devanagari scalars across the core and both extensions and Inherited
U+0951..0954. The Common-span resolver gives **only these two punctuation
scalars** the supported Dev2 preference at either Dev2 boundary. With neither
strong boundary, it preserves their legacy Dev2 plan: layout also shapes
isolated words, and losing the enclosing Indic context would regress main.
All other Common/Inherited/digit resolution is unchanged.

This is **bounded danda handling**, not a general ScriptExtensions algorithm,
full paragraph-context propagation, Indic normalization/reordering, matching,
discovery/loading/cache/owner/API or resource-policy change. There is no new
allocation or runtime dependency. Standalone, digit-containing and Latin
word-spaced danda mismatches remain explicitly open below.

## Independent oracle and fixtures

Pinned fontTools4.61.1 Scripts-17.0.0 and Node Unicode17 agree over every
Unicode scalar: **164 Script=Devanagari** in five exact ranges. Both independently
confirm the four Inherited core marks and two Common danda; both danda have
Devanagari ScriptExtensions membership. The exact inventories/ranges, versions
and source-font SHA are asserted and recorded in the manifest.

Four deterministic CC0 Ahem-derived fonts specify **211 explicit HarfBuzz
contracts**:164 single-scalar plans;34 danda contexts (two characters ×17,
including equal/mixed script, Latin/Indic edges, doubled punctuation,
space-separated Indic and digit-policy guards);8 Inherited controls;
4 named/installed matching controls;1 ordinary control. HarfBuzz12.1.0 via
uharfbuzz0.52.0 gets explicit font/script runs; no engine screenshot or
itemizer table supplies expected glyphs, advances, anchors, UTF8 clusters,
ink extents or black area. Compatibility-plan guards are explicitly not a
claim that every selected plan agrees with a browser.

The ten precomposed nukta scalars U+0929/U+0934/U+0958..095F use the separate
`nominal` font, without U+093C, to isolate script-plan identity from the
pre-existing Indic normalization gap. The rich font remains committed, with
independent HarfBuzz expectations in `normalization_diagnostic`; the CLI
`--diagnostic-normalization` remains **0/10**, exit1. Two Latin-spaced danda
expectations in `word_context_diagnostic` remain **0/2**, exit1. Neither red
diagnostic is a passing floor or silently converted to engine output.

All fixtures are LTR and isolate script choice from complex Indic syllable
reordering. The configured CLI host uses the existing public fallback-path
API then invokes unmodified `src/main.cpp`; no production test option.

## Rejected draft, browser feedback and bounded correction

Initial production `3ca1f64` only removed strong danda classification.
Its original195 contracts passed (pristine179/195), native5209 and own
sanitizer5209, broad890/895-suite gates, strict119-page pixels, full fuzz
and24 earlier CLI controls also passed. Those results **did not establish
browser non-regression**. They are superseded for final-candidate acceptance.

After merging the newly required browser-trial tooling, `tools/watch/try.sh`
against Chromium158 found **191 questions: main12 wrong, draft4 wrong,
12 mended but4 LOST**: both mixed Devanagari/Latin orders for both danda.
The explicit script-run contracts had incorrectly assumed Latin fallback in
those mixed cases. The browser, not the engine, supplied the correction:
retain the supported Devanagari ScriptExtensions preference there.

Expanded guards then exposed word-chunk context loss: a context-free Latin
fallback would also break leading/trailing/doubled/spaced Indic cases that
main gets right. The final bounded correction retains the legacy Dev2 plan
when neither boundary is available. No candidate with LOST cases is handed
off. The rejected draft and its broader historical cost runs are not a
basis for performance claims (first-run slower controls up to3.4% had not
reproduced on repeats).

The final **209-question independent Chromium158/main/PR trial** reports:

```
danda: 209 lines; differ from the browser: main 18, with it 8; mended 10, LOST 0
```

The eight unchanged wrong answers are two standalone cases (60 vs20px), four
digit-policy cases (180/200 vs200/220px) and two Latin-spaced cases
(160 vs120px). They are recorded in the new
[paragraph/word/digit-context task](../tasks/927-danda-loses-paragraph-context.md).
The separate ten-scalar normalization gap is recorded in
[the normalization task](../tasks/927-devanagari-nukta-normalization.md).
This is a ten-case browser improvement with **no lost trial case**, not
all-danda/browser parity.

## Baselines, main refreshes and final verification status

Initial pristine source `3b6e1d5e5`. A documentation-only conflict beside our
new task row prevented CI from starting on the first finished head
`e30557fed`; took back to draft and merged main `a1e5c52ec` in `3493b36a9`,
keeping main's referrer-policy wording and only our new task rows. Main's
subsequent tooling-only changes were merged from `014eabf7b` in `c59f88832`.
`git diff a1e5c52ec 014eabf7b -- src include tests/suites tests/font` is empty;
`make -q all` confirms no stale executable. This is the second main refresh;
no indefinite main chase.

The guarded `927-build-main-control.py` requires **only FontRenderer.cpp**
to differ across all executable sources/headers, compiles main's exact source
and relinks the same other objects. Thus same-main baseline and corrected
configured hosts use identical unrelated engine code.

Final behavior contracts: pristine configured CLI **201/211 →211/211**,
exactly ten Latin/Greek/Cyrillic/Latin-edge danda rows repaired. All164 strong
repertoire witnesses, Indic/mixed/edge/doubled/spaced/digit guards, Inherited
and matching controls are preserved. Final native **5917 checks** pass,
including face owners across reset/eviction, source/slant/weight/range/member
ordering, discovery cap,32-scalar bound, UTF8 clusters and actual layout.
Final browser trial has **zero LOST** as above. Final canonical sanitizer, broad gates and exclusive fuzz pass below.
Earlier CLI controls and isolated costs are complete below on the corrected
production/fixtures; prior-draft numbers are not substituted.

## Reproduce

```
python3 -m pip install --target build/927-python-deps fonttools==4.61.1 uharfbuzz==0.52.0 lxml
PYTHONPATH=build/927-python-deps python3 tests/font/927-make-devanagari-script-fixtures.py
make -j2 all
python3 tests/font/927-build-cli-fixture.py
python3 tests/font/927-check-devanagari-script-render.py
make suite SUITE=tests/suites/927-devanagari-script-itemization.cpp
# Push first; exclusively:
make -j2 asan-suite SUITE=tests/suites/927-devanagari-script-itemization.cpp
python3 tests/font/927-build-main-control.py --main-ref 014eabf7b15e827b030ed7e361b19e29d20508a9
python3 tests/font/927-build-browser-trial.py
mkdir -p build/927-watch/pm
cp build/litebird-main-refresh-927 build/927-watch/pm/litebird
WATCH_STATE="$PWD/build/927-watch" WATCH_SANDBOX="$PWD" TRY_LOT="$PWD/build/litebird" bash tools/watch/try.sh build/927-trial/danda
# Separate known red diagnostics, NOT passing gates:
python3 tests/font/927-check-devanagari-script-render.py --diagnostic-normalization
python3 tests/font/927-check-devanagari-script-render.py --diagnostic-context
# Run alone, not beside a build/fuzz/sanitizer:
python3 tests/font/927-measure-devanagari-script-cost.py --before build/927-cli-main-refresh --reps 31
```

The browser helper installs the pinned reference into excluded
`build/reference`; generated trial HTML/JS and uncached reference/main/PR
answers remain under excluded `build/927-trial`. The trial generator reads
text/family names, **not expected widths**, from the manifest. Its geometry
questions are answered independently by the real browser and both engines.
No generated build/reference binaries or runtime packages are committed.

## Corrected-candidate sanitizer and broad gates

Runtime source is final production `3f81a426d`, behavior fixtures `ed98d84f1`,
compared with same-main `014eabf7b`. The canonical own-suite sanitizer was
rerun **after publication of the production commit**, exclusively, with the
exact command above: **5917 ASan/UBSan checks**, no report. The earlier
pre-publication scratch run is not substituted for this published-head check.

- All **895 native suites +114 cross-origin checks** pass.
- HTML **1973/1973**, JS **1154/1158**, DOM **678/678**, URL **1188/1188**,
  XML **1718/1718 +261 canonical forms /2585 documents**; WPT **9570/9824**,
  **254 listed**, **zero unlisted** failures. No floor/expectation change.
- parse5 **6000** generated pages, zero corrected differences; XML **4000**
  differential documents, **3958** agree with both references, zero DIFFER,
  13 reference disagreements and29 invalid versions refused; **3000**
  unchanged round trips.
- Render **77/78 +1 recorded failure**, body-origin **41/41**, Canvas PNG
  **45016/45016**. Strict same-main RGBA **78+41=119 pages**: zero differences,
  tolerance zero.
- Complete exclusive `make -j1 fuzz`:400 parser mutations,400 pipeline runs,
  XML600 mutations /3074-document pool,2400 media,5009 colors,
  Brotli53 valid /49 cap /6 invalid /2000 mutations, network57 curated
  +150 mutations, all4/4 planted faults caught; **zero findings**.

Commands: `make -j2 test`; sequential `make conformance js-conformance
dom-conformance url-conformance xml-conformance wpt diff-trees diff-xml
render-conformance`; strict `make diff-render
BEFORE=build/litebird-main-refresh-927 AFTER=build/litebird`, repeated with
`DIFF_RENDER_ARGS="--suite tests/render/body-origin.json"`; exclusive
`PYTHONPATH=build/927-python-deps make -j1 fuzz`. All four fonts and the full
manifest regenerate byte-identically at pinned versions.

## Final earlier CLI controls and isolated costs

All **24** earlier CLI checks pass after rebuilding **19** configured hosts:
661 12/12;669 3/3;684 11/11;686 14/14;693 14/14;707 14/14;
718 15/15;721 20/20;734 26/26;742 26/26;753 83/83;768 194/194;
777 153/153;788 672/672;796 732/732;807 255/255;821 122/122;
825 292/292;833 303/303;854 134/134;863 96/96;871 162/162;
890 360/360;912 213/213. Run each numbered `tests/font/*-build-cli-fixture.py`
where present, then its `*-check-*-render.py` (669 uses
`669-check-failed-font-loading.py`). These are final production results,
not the superseded draft's earlier controls.

Two exclusive cost runs on documentation head `138718aba`, production
`3f81a426d`, fixtures `ed98d84f1`, compared with guarded same-main
`014eabf7b` configured CLI. **31 repetitions each**, one warmup, rotating
main/copied-main/current native child order; **200 lines** per workload.
Median wall milliseconds; each cell is **main /main-copy /current**:

| Workload | Run1 ms | Run2 ms |
| --- | --- | --- |
| system | 51.864 / 49.080 / 51.837 | 46.423 / 46.382 / 47.702 |
| ordinary | 50.012 / 50.054 / 48.100 | 49.681 / 50.121 / 50.195 |
| greek-control | 44.625 / 43.974 / 45.257 | 45.364 / 45.908 / 45.187 |
| latin-danda | 48.231 / 45.250 / 44.891 | 46.931 / 45.478 / 46.895 |
| deva-danda | 46.580 / 45.292 / 46.494 | 47.255 / 46.435 / 46.086 |
| greek-danda | 45.934 / 45.461 / 44.999 | 45.605 / 45.282 / 45.643 |
| mixed-danda | 46.384 / 46.512 / 46.276 | 47.700 / 45.769 / 45.448 |
| inherited | 43.899 / 43.926 / 44.853 | 44.883 / 45.086 / 45.109 |
| deva-inherited | 44.200 / 44.796 / 46.961 | 44.365 / 44.686 / 44.446 |
| extension | 45.721 / 44.996 / 46.179 | 46.011 / 45.477 / 46.282 |
| named-mark | 45.364 / 45.606 / 44.614 | 46.023 / 44.641 / 44.439 |
| installed | 44.570 / 45.474 / 43.646 | 45.383 / 44.535 / 44.258 |

All **ten invariant** rows retain exact RGBA equality, including mixed
Indic/Latin danda. Only the two intended Latin/Greek danda rows differ;
those do different work and are **not speedups**. Slower invariant controls
are not hidden: Devanagari Inherited **+2.761ms /6.2%** in run1,
**+0.081ms /0.2%** in run2; Latin Inherited **+0.954ms /2.2%** and
**+0.226ms /0.5%**; extension **+0.458ms /1.0%** and **+0.271ms /0.6%**.
System control is **+1.279ms /2.8%** in run2 (essentially equal in run1).
These are whole-process startup/render/PNG, not isolated shaping. There is
**no speedup, no zero-overhead claim, no lowered performance floor**.

Median peak-RSS ranges (main /copy /current):
- Run1: **26444–27116 / 26372–27180 / 26024–26784KiB**.
- Run2: **26440–27184 / 26468–27116 / 25996–26836KiB**.

These are not an attributable memory saving; no production allocation added.
Normal binary file bytes **17482912 →17482888**, configured CLI
**17504472 →17504472**, build/layout size noise, not an optimization claim.

The final fresh browser trial again reports **209 questions, ten mended,
zero LOST**, eight existing wrong answers retained. Both separate red CLI
diagnostics were also rerun on **main and current**: normalization **0/10**,
word context **0/2**, both exit1 before/after. The browser/main baseline copy
is byte-identical to the guarded same-main normal executable.

All four fonts and the manifest regenerate byte-identically; final docs/
suite shape, numbers, Python compilation and whitespace pass. Bounded task
complete, with the two named open tasks, no browser-loss tradeoff and no
performance optimization claim. CI and watch-aware landing follow.
