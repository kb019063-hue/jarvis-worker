# Phase 955: font-aware Devanagari nukta normalization

The bounded repair is complete. Published sanitizer, broad conformance,
earlier CLI controls, exclusive fuzz and two isolated cost runs pass.
CI and watch-aware landing follow.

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
Unicode tables or shaping answers. Seven small deterministic fonts derive
from Phase927's CC0/public-domain Ahem fixtures. Composites have distinct
nominal glyphs/advances so recomposition cannot hide behind cmap aliases.
GSUB, mark-to-base and mark-to-mark positioning remain observable.

**237 final contracts** cover all11 canonical Devanagari composite scalars,
components missing separately/together, composites absent, original and
expanded spelling, U+0931, original remote marks, zero-CCC barriers,
reordering/blocking, default/nondefault/unsupported selectors, mark UVS,
missing CGJ, missing space, bare ignorable tails without a masking X,
and31/32/33/64-mark sort boundaries. Native direct-face rows
compare every glyph, advance, offset and source codepoint cluster; public
matching controls additionally check UTF8 byte clusters and face owners.
The CLI checks156 covered-input exact spatial-ink/area/extent contracts, not platform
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
checks) including bounded sorting. The218-case version passed9472 checks; the final237-case version passes
**10189 checks**. The earlier
216-case version linked against main fails100 direct contracts and59 public
matcher cases. Final retained CLI **83/156 →156/156**; the earlier137-case version
was79/137→137/137;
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
The final no-space-strengthened trial below has369 questions and73 mended.

## Published sanitizer and broad regression checks

The earlier published216-case canonical own sanitizer passed9346 checks.
After distinct-mark/spatial-ink strengthening, the full plain build passes
**914 engine suites +114 cross-origin checks** and9472 own checks.
Two old266/279 rows explicitly asserted the deferred unsorted Dev2 behavior;
only those Indic expectations now assert pinned canonical order. Their
non-Indic rows are unchanged. Distinct glyphs/GPOS anchors prevent cmap
aliases or overlapping ink from hiding an ordering error; long32/33-mark
rows visibly distinguish the sort bound.

The final218-case canonical own sanitizer on published fixture head
`f6917ed` passes **9472 ASan/UBSan checks**, no report. Production source is
`e4031b3`, unchanged since. Main refresh `e1001e1` incorporates
`161a6a2`; its five intervening commits change no executable source,
header or test, so the pristine5ada25f binaries are the same executable
baseline for this refreshed main.

Broad conformance passes: HTML1973/1973; JS1154/1158; DOM678/678;
URL1188/1188; XML1718/1718 plus261 canonical forms over2585 documents;
WPT9570/9824 with254 listed and zero unlisted failures. parse5:6000
generated pages, zero corrected differences. XML:4000 differential
documents,3958 agree with both references, zero DIFFER;3000 unchanged
round trips. Render77/78 plus one recorded failure; body-origin41/41;
Canvas PNG45016/45016. Strict same-main RGBA: **119 pages, zero differences,
zero tolerance**. All six fonts and the full manifest regenerate
byte-identically. No floor or corpus expectation reduction.

All **27 earlier font CLI checks** pass after rebuilding20 configured
hosts: 652 WOFF parity; 656 8/8; 661 12/12; 669 3/3; 684 11/11;
686 14/14; 693 14/14; 707 14/14; 718 15/15; 721 20/20; 734 26/26;
742 26/26; 753 83/83; 768 194/194; 777 153/153; 788 672/672;
796 732/732; 807 255/255; 821 122/122; 825 292/292; 833 303/303;
854 134/134; 863 96/96; 871 162/162; 890 360/360; 912 213/213;
927 211/211. Run each numbered `tests/font/*-build-cli-fixture.py`
where present, then its `*-check-*-render.py` (669 uses
`669-check-failed-font-loading.py`).

Exclusive `PYTHONPATH=build/955-python-deps make -j1 fuzz` passes:400 parser
mutations;400 pipeline runs;600 XML mutations over3074 documents;2400
media inputs;5009 colors; Brotli53 valid/49 cap/6 invalid/2000 mutations;
network57 curated plus150 mutations, all4 planted faults caught. Zero
findings. Commands for the other gates: `make -j2 test`; sequential
`make conformance js-conformance dom-conformance url-conformance
xml-conformance wpt diff-trees diff-xml render-conformance`;
`make diff-render BEFORE=build/litebird-before-955 AFTER=build/litebird`,
repeated with `DIFF_RENDER_ARGS="--suite tests/render/body-origin.json"`.

Cost harness: `955-measure-nukta-cost.py --before
build/955-cli-before --after build/955-cli --reps 31`.
No optimization or general Indic/browser parity claim.
An additional Chromium check confirms all nine used embedded faces are
loaded and all350 answers stay identical after `document.fonts.ready`.

Wider discovery, general cluster matching, WOFF2/CFF, Indic matra/syllable
reordering and [paragraph/digit danda context](../tasks/927-danda-loses-paragraph-context.md)
remain open. [Finding955](../findings/955-covered-indic-composites-skipped-normalization.md)
records the policy sources and rejected draft.


## Two isolated main/copy/candidate cost runs

Two runs,31 repetitions plus one warmup each, rotating main/copied-main/
candidate order;200 lines per workload. Native child median wall ms, not
Python PNG decoding time. Same preserved configured main executable in both
runs; no build, fuzz, sanitizer or other benchmark runs alongside it.
Each cell below is **main / main-copy / candidate**, milliseconds.

| Workload | Run1 ms | Run2 ms |
| --- | --- | --- |
| system | 47.496 / 47.143 / 47.597 | 46.402 / 47.239 / 46.579 |
| ordinary | 53.403 / 54.968 / 53.578 | 54.985 / 53.504 / 52.910 |
| greek-control | 50.108 / 48.923 / 50.467 | 48.133 / 48.713 / 48.911 |
| covered | 49.708 / 49.007 / 51.873 | 46.484 / 46.864 / 48.377 |
| excluded | 50.877 / 50.821 / 50.887 | 51.440 / 50.867 / 53.121 |
| expanded | 51.700 / 51.949 / 49.929 | 49.535 / 49.072 / 47.911 |
| mark-bearing | 53.404 / 51.553 / 53.050 | 48.052 / 48.333 / 49.787 |
| missing-nukta | 49.722 / 50.326 / 49.816 | 46.670 / 46.630 / 46.664 |
| nominal | 48.730 / 48.971 / 48.890 | 46.863 / 48.356 / 48.368 |
| variation | 48.670 / 49.298 / 50.690 | 50.281 / 49.712 / 48.140 |
| absent-cgj | 48.588 / 49.065 / 48.233 | 49.149 / 49.784 / 47.784 |
| rra-exempt | 48.198 / 47.793 / 47.860 | 47.951 / 48.437 / 48.023 |
| reorder | 46.078 / 46.499 / 47.607 | 46.342 / 46.982 / 47.324 |

All nine invariant workloads retain exact RGBA equality. The four changed
workloads (covered, excluded, expanded and reorder) intentionally do different
work and are not speedups. Slower invariant controls are disclosed: variation
+2.020ms/4.2% in run1, -2.141ms/-4.3% in run2; mark-bearing -0.354ms/-0.7%
in run1, +1.735ms/3.6% in run2; nominal +0.160ms/0.3% and +1.505ms/3.2%;
Greek control +0.359ms/0.7% and +0.778ms/1.6%. These are whole-process
startup/layout/render/PNG measurements, not isolated shaping. No optimization,
zero-overhead, memory-saving or performance-floor claim.

Median peak RSS ranges (main / copy / candidate), KiB:
- Run1: **26608–27220 / 26552–27124 / 26360–26968**.
- Run2: **26556–27112 / 26620–27124 / 26380–26896**.

Normal binary bytes17539832→17539832; configured CLI17557312→17557320,
link/code-alignment scale, not an optimization. The separate927 word-context
diagnostic was rerun and remains0/2 (exit1), while its original normalization
diagnostic is10/10. No remaining failure is relabeled as browser parity.

## Tooling-main refresh verification

Refresh `06c712f` incorporates main `c8e92a8` (Phase969 refusal tooling,
ledger and CI). It changes no engine source/header, existing unit suite or
build flags. The preserved main binary therefore remains the executable
control for current main. On the refreshed published tree: **914 engine
suites +114 cross-origin checks**, canonical own **9472 ASan/UBSan checks**
again pass; the new refusal harness's five self-test controls pass. The
final350-question browser trial again reports60 mended, zero LOST and the
same eight pre-existing context disagreements. Docs/suite shape, numbers,
Python compilation and whitespace checks pass. No source push follows a
watch handoff.

If the pristine baseline was not saved, `927-build-main-control.py
--main-ref c8e92a8` reconstructs it without changing the checkout: it refuses
any executable/header difference beyond FontRenderer.cpp, compiles only
main's FontRenderer object, and links the other identical objects. Run after
`make all` and `927-build-cli-fixture.py`; outputs are
`build/litebird-main-refresh-927` and `build/927-cli-main-refresh`.


## Executable-main refresh requested by the landing helper

All11 plain CI jobs passed on `9728ef5` (run48119393545). The first
`check_pr.py merge 955` required newer main and triggered full CI on that
old head. The PR was taken back to draft/WIP before updating. Main
`ed42a0628894a0eddeea77e1f961f9a6276f9326` (Phase961 content-string
serialization in DomStyleBindings.cpp plus its tests/ledger) is merged and
published in `5bb45ee`. Candidate engine/header differences from that
main are **FontRenderer.cpp only**. This is helper-requested refresh1.

Fresh same-main normal/configured controls were reconstructed with
`927-build-main-control.py --main-ref ed42a0628894a0eddeea77e1f961f9a6276f9326`.
The independent350-question trial against these controls again reports
**main68 wrong / candidate8 wrong /60 mended /zero LOST**. Refreshed native:
**915 suites +114 cross-origin checks**. Refreshed published canonical own
sanitizer: **9472 checks**, no report. Own CLI137/137 and all broad
conformance/differential/render gates pass again; fresh strict same-main
119-page pixels are unchanged. Relevant prior CLI controls (927 script211,
original normalization10, WOFF, unicode-range and failed-loading) pass again;
the earlier27-font sweep is on the same unchanged production FontRenderer
source. That run was stopped when a further no-space ink regression was
found, before its fuzz/cost stages finished. The final run below supersedes
it; the two older completed cost runs above remain historical data.


## No-space ink safety: a rejected width-only success

An extra bare-tail probe found a regression the350-question width trial
could not detect. With neither a CGJ cmap glyph nor a space glyph, retaining
CGJ let the generic hide-to-space path emit glyph0, whose `.notdef` has ink.
For U+0929 followed by CGJ **without X**, fresh main paints160 black pixels
at10px extent; the draft painted264 at47px. The advance/DOM width stays30px,
so an additional width question would not catch this. A trailing X could
also cover the erroneous glyph. This draft was rejected before landing.

Production `f742a22` keeps Indic default-ignorable slots through normalization,
GSUB, GPOS and attachment resolution, then omits surviving ignored outputs
when no real space glyph exists. This is HarfBuzz's missing-space behavior,
bounded to Dev2; non-Indic output policy is unchanged. It never suppresses
glyph0 for ordinary missing visible characters or GSUB-consumed controls.

The seventh font and eight bare-tail cases cover CGJ barriers, selectors,
joiners and component/exclusion behavior without space coverage. The draft
was150/156 CLI; corrected production is **156/156**, against fresh-main
**83/156**. Native direct/public-owner checks are **10189** over237 contracts.
The final independent **369-question** trial against fresh main reports
**81 wrong→8 wrong,73 mended, zero LOST**; the same eight927 context gaps
remain. A separately observed Latin A+U+E0100 no-space bug (504 black pixels,
extent57 instead of400/20; HarfBuzz emits only Y) is unchanged and recorded
as [a non-Indic follow-up](../tasks/955-non-indic-ignorables-without-space-paint-notdef.md),
not fixed by expanding this patch to non-Indic scripts.

Final published sanitizer for `f742a22` passes **10189 checks**; all **915
engine suites +114 cross-origin checks**, broad conformance/differentials,
156 own CLI cases and fresh strict119-page pixels pass. Exclusive fuzz and
fresh same-main isolated costs also pass. The final evidence below, not the
older width-only trial or interrupted validation, is the landing basis.


## Completed missing-space source and costs (superseded checkpoint)

At this checkpoint production was `f742a22`, published before its own sanitizer.
On main `ed42a062`, all **915 native suites +114 cross-origin checks** and
**10189 canonical own ASan/UBSan checks** pass. The full standard conformance,
parse5/XML differential, rendering and119 strict same-main pixel pages pass
again, with the same scores/floors listed above. Relevant prior CLI gates
pass again. The original927 normalization diagnostic is10/10. Complete
exclusive fuzz is rerun to completion after the missing-space fix:400 parser,
400 pipeline,600 XML,2400 media,5009 colors, Brotli53/49/6 plus2000 mutations,
network57 curated plus150 mutations, all4 planted faults caught, zero
findings. Seven fonts and the237-case manifest regenerate byte-identically.

The fresh cost run is against the reconstructed **ed42a062** configured
main, with candidate and copied-main controls. It is31 repetitions plus one
warmup, rotating order,200 lines/workload, exclusive after fuzz. Ten
pixel-invariant rows, including the new bare no-space CGJ, remain exactly
RGBA-equal; the same four intended normalization rows differ. Each cell:
**main / copy / candidate**, native child median wall ms.

| Workload | Fresh main /copy /candidate ms |
| --- | --- |
| system | 49.190 / 48.932 / 46.347 |
| ordinary | 55.108 / 55.994 / 54.752 |
| greek-control | 52.181 / 52.528 / 51.509 |
| covered | 51.979 / 52.540 / 55.529 |
| excluded | 51.067 / 50.563 / 52.528 |
| expanded | 54.857 / 52.445 / 51.168 |
| mark-bearing | 51.989 / 52.053 / 52.152 |
| missing-nukta | 52.723 / 54.950 / 54.222 |
| nominal | 50.795 / 51.562 / 53.814 |
| variation | 52.567 / 53.441 / 51.799 |
| absent-cgj | 51.653 / 51.940 / 51.514 |
| absent-space | 51.610 / 51.397 / 51.072 |
| rra-exempt | 52.344 / 57.147 / 54.446 |
| reorder | 50.792 / 50.907 / 50.200 |

Slower invariant controls are not hidden: nominal **+3.019ms/5.9%**;
rra-exempt **+2.102ms/4.0%** (its identical-main copy is slower still);
missing-nukta **+1.499ms/2.8%**; mark-bearing **+0.163ms/0.3%**.
Other invariant rows are lower in this run; the earlier runs show noise
in both directions. Whole-process startup/layout/render/PNG, not isolated
shaping. No speedup, zero-overhead, memory-saving or lowered-floor claim.

Median peak RSS ranges, KiB (main /copy /candidate):
**26796–27324 / 26788–27316 / 26724–27132**.

Fresh normal binary bytes17539856→17543936 (+4080 bytes); configured CLI
17557320→17557320. Source/link-layout growth is recorded, not called an
optimization. Fresh final369-question trial: **main81 wrong, candidate8
wrong,73 mended, zero LOST**. All remaining wrong answers are the same old
927 context cases. The extra non-Indic no-space ink witness is explicitly
left as its own pre-existing task. This checkpoint was superseded before handoff by the face-fragment probe
below. Its successful gates are not substituted for final-source validation.


## Face-fragment safety refinement

One last independent CSS-range ink probe rejected the `f742a22` draft:
U+0931 in a first face, then U+0301+CGJ in a second no-space face paints
**289 black pixels/49px** instead of main/HB's **185/35**. U+0323 likewise
paints295/49 instead of201/37. Whole-text itemization calls that inherited
mark sequence Dev2, but shaping re-itemizes each face fragment; the second
contains no strong Devanagari codepoint and cannot infer Dev2. Thus the
Indic-only final-output guard correctly does not run there, but newly
retaining CGJ in that non-Indic fragment creates visible notdef.

The repair bounds the earlier CGJ-retention exception to a selected face
fragment containing an actual strong Devanagari codepoint. Mark-only
fallback fragments keep main's matching policy. No non-Indic default-
ignorable hiding policy or paragraph-script propagation changes. A per-run
boolean avoids repeatedly scanning long control tails.

Six two-face HB-derived ink contracts (full /no-CGJ /no-space, acute/dot)
are added separately from the237 direct-face contracts. Public native checks
include independent with/without-CGJ paint equality, nonzero glyphs, clusters
and retained owners; an explicit CGJ-only third face keeps this witness
independent of platform fallback. The old production rebuilt against these
new tests fails both no-space fragments, as does its real CLI160/162.
New native checks pass **10273/10273**; the full published rerun and fresh
costs are completed below. Earlier acceptance sections above describe the named
older production, not final landing approval.


## Final acceptance: fragment-safe published source

Final production **02c67d2**, with the15th cost workload published in
**b358873**, was validated after push. The complete refresh script exits0:

- **915 native suites +114 cross-origin checks**, zero failures.
- Canonical own **ASan/UBSan:237 direct contracts plus six public fragment
  controls,10273 checks**, zero failures. No full sanitizer/deep sandbox run.
- Real configured CLI **89/162 main →162/162 candidate**; the rejected
  missing-fragment guard draft is160/162. All prior237 contracts and seven
  font digests are unchanged; regenerated fonts/full manifest are identical.
- Independent Chromium **375 questions**, main87 wrong/candidate14 wrong,
  **73 mended, zero LOST**. Fourteen unchanged wrong widths comprise the
  old eight927 context questions and six new inherited-only fragment cases
  (browser52px vs both engines32px). Canonical nukta normalization does not
  claim to repair mark-only dotted-circle/context propagation.
- Broad conformance and differential gates retain the earlier scores:
  HTML1973/1973; JS1154/1158; DOM678/678; URL1188/1188;
  XML1718/1718; WPT9570/9824 (254 listed failures, zero unlisted);
 6000 parse5 trees and4000 XML inputs/3000 round trips pass. Render77/78
  retains its recorded failure. Strict **119 pages, zero RGBA differences**.
- Own/prior927 CLI, WOFF, unicode-range and failed-loading controls pass;
  original927 normalization diagnostic10/10. The earlier27-font CLI sweep
  remains recorded separately, not misrepresented as repeated in full here.
- Full exclusive fuzz reruns to completion:400 parser,400 pipeline,
 600 XML,2400 media,5009 colors, Brotli53 valid/49 cap/6 invalid plus2000
  mutations, network57 curated plus150 mutations. Zero findings;4/4 planted
  network faults caught. No interrupted fuzz run is used as acceptance.

### Final15-workload isolated cost run

Same **ed42a062** main, identical-main copy and final candidate;31 measured
repetitions plus one warmup, rotating order, exclusive after complete fuzz.
Eleven invariant workloads are exactly pixel-equal, including both bare
missing-space CGJ and inherited-only mark-fragment cases. Four intended
normalization outputs differ. Median child wall ms: **main /copy /candidate**.

| Workload | Main /copy /candidate ms |
| --- | --- |
| system | 49.433 / 49.093 / 50.380 |
| ordinary | 66.405 / 67.132 / 65.209 |
| greek-control | 61.739 / 61.910 / 62.352 |
| covered | 59.367 / 59.642 / 60.904 |
| excluded | 62.625 / 60.722 / 61.386 |
| expanded | 65.510 / 63.617 / 61.647 |
| mark-bearing | 70.139 / 69.242 / 65.560 |
| missing-nukta | 60.064 / 60.437 / 60.904 |
| nominal | 59.646 / 58.912 / 60.280 |
| variation | 60.610 / 61.896 / 60.960 |
| absent-cgj | 62.596 / 62.041 / 60.645 |
| absent-space | 58.168 / 57.842 / 56.808 |
| mark-fragment | 59.648 / 59.583 / 59.594 |
| rra-exempt | 59.725 / 59.072 / 60.454 |
| reorder | 61.450 / 60.932 / 61.246 |

Slower invariant rows remain disclosed: system **+0.947ms/1.9%**,
Greek **+0.613ms/1.0%**, missing-nukta **+0.840ms/1.4%**,
nominal **+0.634ms/1.1%**, variation **+0.350ms/0.6%** and
rra-exempt **+0.729ms/1.2%**. Other invariant rows are lower this run;
previous runs show noise and slowdowns in both directions. Fragment control
is59.648/59.583/59.594ms. Whole-process startup/layout/render/PNG, not
isolated shaping: no speed, zero-overhead or memory-saving claim.

Median peak RSS ranges, KiB (main /copy /candidate): **27008–27256 / 27000–27320 / 26940–27188**.
Normal binary17539856→17544016 (+4160 bytes); configured CLI
17557320→17557400 (+80 bytes). No API, resource cap, loading/cache, discovery,
general script/cluster fallback, non-Indic normalization, paragraph-context
or syllable/matra-reordering policy is broadened. Final CI and watch-aware
landing follow; no self-merge during an active watch.
