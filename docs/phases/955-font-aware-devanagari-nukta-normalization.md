# Phase 955: font-aware Devanagari nukta normalization

**In progress; PR955 remains draft/WIP.** No landing claim until the
published canonical own sanitizer, broad gates and isolated costs finish.

## What was wrong

Covered Dev2 scalars bypassed canonical normalization. The ten rich-font
Phase927 witnesses each lost nukta ink despite having both components.
The independent policy also distinguishes nominal coverage from canonical
expansion, NFC exclusions from recomposable forms, original mark-bearing
runs from all-simple ones, and the Indic U+0931 exception.

## What changed

`src/render/FontRenderer.cpp` normalizes Dev2 with font-aware canonical
expansion without the nominal-glyph short circuit. It preserves source
clusters, variation-cluster handling and the U+0931 exception. Dev2 mark
ordering uses modified CCC, stable equal classes and the32-mark bound.
Recomposition is enabled only for originally non-simple Indic runs,
requires a covered composite and cannot start with a mark. The general
non-Indic normalization path is unchanged.

The narrow public matcher exception retains invisible CGJ in an already
selected Dev2 face run even when that face has no nominal CGJ glyph.
This is required to preserve original normalization context, not a new
fallback search policy. The first independent trial rejected a draft
without it: **two LOST**, retained as absent-CGJ controls, not suppressed.

## Deterministic independent contracts

`tests/font/955-make-nukta-fixtures.py` pins fontTools4.61.1,
unicodedata2 17.0.0 and uharfbuzz0.52.0/HarfBuzz12.1.0. It imports no engine
Unicode tables or shaping answers. Six small deterministic fonts derive
from Phase927's CC0/public-domain Ahem fixtures. Composites have distinct
nominal glyphs/advances so recomposition cannot hide behind cmap aliases.
GSUB, mark-to-base and mark-to-mark positioning remain observable.

**218 contracts** cover all11 canonical Devanagari composite scalars,
components missing separately/together, composites absent, original and
expanded spelling, U+0931, original remote marks, zero-CCC barriers,
reordering/blocking, default/nondefault/unsupported selectors, mark UVS,
missing CGJ and31/32/33/64-mark sort boundaries. Native direct-face rows
compare every glyph, advance, offset and source codepoint cluster; public
matching controls additionally check UTF8 byte clusters and face owners.
The CLI checks137 covered-input exact spatial-ink/area/extent contracts, not platform
notdef ink or the deliberately tall native-only sort stress cases.

```sh
python3 -m pip install --target build/955-python-deps \
  fonttools==4.61.1 uharfbuzz==0.52.0 unicodedata2==17.0.0
PYTHONPATH=build/955-python-deps python3 tests/font/955-make-nukta-fixtures.py
make -j2 all
make -j2 suite SUITE=tests/suites/955-devanagari-nukta-normalization.cpp
python3 tests/font/927-build-cli-fixture.py --output build/955-cli
python3 tests/font/955-check-nukta-render.py
python3 tests/font/927-check-devanagari-script-render.py --binary build/955-cli
python3 tests/font/927-check-devanagari-script-render.py --binary build/955-cli --diagnostic-normalization
# Push first; exclusive canonical own sanitizer:
make -j2 asan-suite SUITE=tests/suites/955-devanagari-nukta-normalization.cpp
```

Measured so far: initial direct-face suite on main failed107 of195 cases;
after policy implementation195/195 (4146 checks), then199/199 (5162
checks) including bounded sorting. Final218-case direct/public-owner suite: **9472 checks pass**. The earlier
216-case version linked against main fails100 direct contracts and59 public
matcher cases. Final retained CLI **79/137 →137/137**;
earlier118-case version75/118 on main and118/118 with the patch. Prior927 script contracts211/211 and its
normalization diagnostic **10/10** (formerly0/10).

## Independent browser trial

`955-build-browser-trial.py` reads input strings/families only, never
expected geometry. Embedded fonts are loaded by the real browser driver.

```sh
python3 tests/font/955-build-browser-trial.py
# Pin main's built binary as build/955-watch/pm/litebird; candidate is current.
WATCH_SANDBOX=$PWD WATCH_STATE=$PWD/build/955-watch \
  TRY_LOT=$PWD/build/litebird tools/watch/try.sh build/955-trial/nukta
```

Chromium158, pristine main5ada25f3524d02d25c39db6e914bf0b16b8f4842,
and candidate: **350 questions; main68 wrong, candidate8 wrong,
60 mended, zero LOST**. Eight unchanged disagreements are the previously
recorded927 no-boundary/paragraph/digit-context gaps. The earlier348-question draft before retaining
unmapped CGJ in Dev2 source runs: candidate10 wrong,60 mended, **two LOST**.
Neither the rejected draft nor a same-tree comparison is the final trial.

## Remaining completion checks

The earlier published216-case canonical own sanitizer passed9346 checks.
After distinct-mark/spatial-ink strengthening, the full plain build passes
**914 engine suites +114 cross-origin checks** and9472 own checks.
Two old266/279 rows explicitly asserted the deferred unsorted Dev2 behavior;
only those Indic expectations now assert pinned canonical order. Their
non-Indic rows are unchanged. Distinct glyphs/GPOS anchors prevent cmap
aliases or overlapping ink from hiding an ordering error; long32/33-mark
rows visibly distinguish the sort bound.

The final218-case published canonical own sanitizer, other broad
regressions, earlier font CLI controls, strict unchanged-page pixels,
exclusive fuzz, deterministic regeneration and isolated main/copy/candidate
costs are pending. Cost harness: `955-measure-nukta-cost.py --before
build/955-cli-before --after build/955-cli --reps 31`.
No optimization or general Indic/browser parity claim.
An additional Chromium check confirms all nine used embedded faces are
loaded and all350 answers stay identical after `document.fonts.ready`.

Wider discovery, general cluster matching, WOFF2/CFF, Indic matra/syllable
reordering and [paragraph/digit danda context](../tasks/927-danda-loses-paragraph-context.md)
remain open. [Finding955](../findings/955-covered-indic-composites-skipped-normalization.md)
records the policy sources and rejected draft.
