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

## Independent fixtures (verification pending)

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
Broad regression and isolated cost gates pending. No performance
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

Earlier configured-host CLI controls and isolated costs remain pending.
