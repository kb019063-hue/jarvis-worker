# Phase 977: invisible output when a font has no space glyph

Roadmap Wave1 fonts and shaping; task
[non-Indic missing-space notdef](../tasks/955-non-indic-ignorables-without-space-paint-notdef.md).

## Cause and bounded repair

Phase955 protected its new Dev2 CGJ retention from visible notdef when a
selected font lacks U+0020. Other scripts and visual RTL still replaced a
surviving invisible control with glyph0. Equal advances hid the extra ink.
HarfBuzz12.1 `hb_ot_hide_default_ignorables` instead deletes such output if
there is no real space glyph. Its `delete_glyphs_inplace` also merges a
removed cluster into its surviving neighbor when necessary.

The repair extends that policy to all script output directions, only after
normalization, GSUB, GPOS and attachment offset propagation. It compacts
surviving slots and merges source clusters with the pinned HB policy, then
emits logical or visual RTL output. It does not remove glyph0 generally:
missing visible characters still paint notdef. A real space preserves the
existing zero-advance slot; GSUB-consumed controls have their default-
ignorable flag cleared and survive. No normalization, matching/discovery,
script context, API/loading/cache or resource bound changes.

## Independent contracts and current status

`977-make-ignorable-fixtures.py` builds six CC0 geometric fonts from scratch
with fontTools4.61.1; uharfbuzz0.52.0/HarfBuzz12.1.0 generates690 contracts.
Space/no-space, mapped/unmapped controls and a Latin ccmp-consuming font
separate output deletion from coverage and GSUB behavior. Sixteen supported
script witnesses,33 control representatives, selectors/default/nondefault
cmap14, mark-base/mark-ligature/mark-mark positioning, visible missing glyphs,
leading/only controls and logical/visual RTL are represented. Source cluster
and position contracts come from HB, not engine answers.

The native suite passes **690 direct +576 public contracts,16992 checks**.
The public matcher cases check byte clusters and retained face ownership.
Leading selectors/controls-only (no named face selected yet), missing visible
characters (fallback policy), and unmapped non-selector controls that may
select another face are kept as direct contracts rather than incorrectly
forcing the direct-face oracle onto public matching. Consuming ccmp is
explicitly Latin; this is not a test of Nko joiner feature policy.

Final published-source acceptance is complete below. CI and watch-aware
landing follow; no active watch is bypassed.

## Sources

- [HB12.1 hide policy](https://github.com/harfbuzz/harfbuzz/blob/12.1.0/src/hb-ot-shape.cc#L828-L851)
- [HB12.1 deletion/cluster policy](https://github.com/harfbuzz/harfbuzz/blob/12.1.0/src/hb-buffer.cc#L656-L700)


## Initial acceptance on32f024b main vs019c4721 production

- Clean native main rebuilt against the final new suite: **829 failed
  assertions**. Candidate: **690 direct +576 public,16992 checks**, all pass.
- Configured real CLI: **339/516 →516/516** exact spatial-ink contracts.
  These are HB12.1+geometric-outline expectations, not candidate snapshots.
- Independent Chromium158 geometry trial: **526/526 main and candidate**.
  It mends nothing because advances were already correct: this is why a
  width-only browser trial was insufficient for this task.
- Independent actual Chromium PNG trial: **526 cases, main187 wrong,
  candidate10 wrong;177 mended, zero LOST**. It compares black-pixel area,
  extent and normalized spatial digest, not just dimensions or text color.
  Images include the whole800×600 viewport, not the advance-width crop that
  could conceal trailing ink. Pillow11.3 decodes browser RGB and engine RGBA.
- The remaining ten wrong ink answers are unchanged RTL joiner paint
  fragments in the consuming font: browser160 black pixels/10px,
  main/candidate328/22, despite all giving20px width. Full-text native/public
  shaping and explicit-Hebr HB return the base alone; layout paint splits
  the ZWJ into a Latin-shaped fragment and runs Latin ccmp. Both space and
  no-space fonts, across Hebrew/Arabic/Syriac/Nko/Thaana, are retained as
  `--diagnostic-fragments` and in both browser trials. This pre-existing
  context issue has its own [task](../tasks/977-rtl-joiner-loses-its-script-in-layout.md),
  not a regression moved out of acceptance.

The full native run passes **921 engine suites +114 cross-origin checks**.
One old Arabic synthetic-face assertion block assumed joiners always keep
an invisible slot even without space, and explicitly accepted notdef there.
It now asserts the same visible joining forms but omits those no-space
control outputs. The adjacent real-space DejaVu slot assertions are unchanged.
No suite is removed, no new suite is put into `tests/test_suite.cpp`, and no
floor is lowered. The final broad/fuzz/cost and published own sanitizer
results follow.


## Initial published validation and reproducible commands

Production is019c4721; the strengthened six-font fixture set is514d64c2.
Its notdef is deliberately taller than the base: otherwise a solid RTL base
can cover the zero-advance notdef and let incorrect output pass an ink check.
All690 HB glyph/position/cluster rows are unchanged by this strengthening.
The earlier149-mended ink trial with the weaker rectangle is superseded by
**177 mended, zero LOST** from the fresh self-contained526-case trial.

The original Phase955 task witness is retained separately: bare `A+U+E0100`
in `955-no-space.ttf`, without an X that could cover ink. Pinned HB12.1 returns
`[(glyph59, advance2000)]`; at20px the real CLI changes **504 black pixels/57px
→400/20**, exactly the independent Ahem-outline expectation.

Published own sanitizer was run canonically after push, and repeated after
exclusive fuzz/cost: **16992 ASan/UBSan checks**, zero failures. Normal final
native rerun: **921 suites +114 cross-origin checks**, zero failures.
Six fonts and the full690-contract manifest regenerate byte-identically.
The ten context-diagnostic CLI outputs compare byte-for-byte main/candidate
and remain0/10 against the explicit-script HB expectation; both independent
browser trials still include them. The older375-question Phase955 browser
trial is rerun too: main14 wrong/candidate14 wrong, zero LOST.

Broad gates retain their floors: HTML1973/1973; JS1154/1158; DOM678/678;
URL1188/1188; XML1718/1718,261 canonical forms/2585 documents;
WPT9570/9824 with254 listed failures and zero unlisted.6000 parse5 trees
agree;4000 XML inputs and3000 round trips pass. Render77/78 keeps its one
recorded failure; Canvas45016/45016. Strict **119 same-main pixel pages,
zero RGBA differences**, split78 general and41 body-origin pages. Prior955
CLI162/162 and927 script211/211, WOFF, range and failed-loading controls pass.

Full exclusive fuzz completed:400 parser,400 pipeline,600 XML,2400 media,
5009 colors, Brotli53 valid/49 cap/6 invalid plus2000 mutations,
network57 curated plus150 mutations, zero findings;4/4 planted faults caught.
An initial call before the sanitizer engine existed was refused and is not
counted as fuzz acceptance; the complete run follows the published canonical
own sanitizer. No other build/browser ran beside fuzz or timings.

```sh
python3 -m pip install --target build/977-python-deps fonttools==4.61.1 uharfbuzz==0.52.0 Pillow==11.3.0 lxml
PYTHONPATH=build/977-python-deps python3 tests/font/977-make-ignorable-fixtures.py
make -j2 all && make -j2 test
python3 tests/font/927-build-cli-fixture.py --output build/977-cli
python3 tests/font/977-check-ignorable-render.py
# Publish before this canonical own-suite sanitizer command.
make -j2 asan-suite SUITE=tests/suites/977-ignorables-without-space.cpp
python3 tests/font/977-build-browser-trial.py
# pm/litebird is a separately built32f024b main, TRY_LOT is the candidate.
WATCH_SANDBOX=$PWD WATCH_STATE=$PWD/build/977-watch TRY_LOT=$PWD/build/litebird bash tools/watch/try.sh build/977-trial/ignorables
PYTHONPATH=build/977-python-deps python3 tests/font/977-check-browser-ink.py --before build/977-cli-main --after build/977-cli
# Intentional existing diagnostic (exit1); compare main and candidate outputs.
python3 tests/font/977-check-ignorable-render.py --diagnostic-fragments
make conformance js-conformance dom-conformance url-conformance xml-conformance wpt diff-trees
PYTHONPATH=build/977-python-deps make diff-xml
make render-conformance
make diff-render BEFORE=build/977-main AFTER=build/litebird
make diff-render BEFORE=build/977-main AFTER=build/litebird DIFF_RENDER_ARGS="--suite tests/render/body-origin.json"
PYTHONPATH=build/977-python-deps make -j1 fuzz
python3 tests/font/977-measure-ignorable-cost.py --before build/977-cli-main --after build/977-cli --reps 31
```

The normal prior652/656/669 checkers take `build/litebird`, not the configured
host's count-prefixed CLI; prior955/927 take the configured host. The ink
trial materializes its own pages and uses no HB expected metrics as browser
answers. Its whole-viewport screenshots are compared by normalized exact
black-pixel signature, extent and area; baseline translation is not scored.

## Initial isolated main/copy/candidate cost

Fourteen workloads,200 lines each,31 measured repetitions plus one warmup,
rotating order, same32f024b main and its exact copy. Eleven invariant rows
are byte-identical pixels. Three hidden-control rows intentionally change
ink; their timings are not identical work. Median native child wall ms:
**main /copy /candidate**.

| Workload | Main /copy /candidate ms |
| --- | --- |
| system | 42.567 / 41.721 / 41.795 |
| space-plain | 32.081 / 32.460 / 32.369 |
| no-space-plain | 32.447 / 32.404 / 32.511 |
| greek-plain | 30.791 / 30.455 / 30.559 |
| rtl-plain | 29.447 / 27.957 / 30.147 |
| mark-space | 30.587 / 30.399 / 30.033 |
| mark-chain-space | 31.175 / 31.310 / 30.869 |
| variation-space | 31.416 / 30.924 / 30.196 |
| uvs-no-space | 30.506 / 31.110 / 30.331 |
| consume-no-space | 31.561 / 31.369 / 30.986 |
| dev2-control | 30.890 / 30.993 / 29.938 |
| latin-hidden | 31.292 / 30.631 / 30.354 |
| rtl-hidden | 31.019 / 30.456 / 30.934 |
| mark-hidden | 31.278 / 30.907 / 30.247 |

Slower invariant medians are disclosed: real-space plain **+0.288ms/0.9%**,
no-space plain **+0.064ms/0.2%**, RTL plain **+0.700ms/2.4%**. The RTL copy
is1.490ms/5.1% below its identical main, illustrating whole-process noise.
The other invariant medians are lower in this run; this is not a speedup or
zero-overhead claim. Startup/layout/render/PNG, not isolated shaping.

Median peak RSS ranges, KiB (main /copy /candidate): **26144–27160 / 26128–27148 / 25836–26884**.
Normal binary17573624→17577704 (+4080 bytes); configured CLI
17591136→17591128 (−8 bytes). Link/layout differences, not a size or memory
optimization claim. No cap or floor is reduced. Paragraph/context, general
matching/discovery/loading/cache, non-Indic normalization and Indic syllable
reordering remain separate; the only newly recorded task is the unchanged
RTL joiner paint-fragment issue, never a candidate-only regression.


## Helper-requested executable-main refresh1 (completed)

The first finished head8f1dd9cb passed all11 short CI jobs (run48183854091),
but the prior watch had ended before taking it. The landing session explicitly
said it was not taken and not tried; no independent landing validation is
claimed. The merge helper required current executable main **a01367e8**
(63 commits ahead) and started obsolete full CI on the old head. This branch
merged that main cleanly and repeated native, canonical own sanitizer,
broad gates, strict same-main pixels, independent geometry/ink, exclusive
fuzz and fresh isolated costs to completion on published f96c2e79. Production logic and
all six strengthened fixtures are unchanged. No earlier run is substituted
for this refreshed acceptance. The initial section above retains its
original source IDs and measurements; the final landing basis is below.


### Final refreshed acceptance

Fresh pinned main **a01367e8**, published candidate **f96c2e79**, same sole
production difference in `FontRenderer.cpp`. The official927 control builder
refuses any other executable source/header difference, reconstructs main's
renderer object, and links both ordinary and configured CLI controls against
this tree's freshly rebuilt other objects. No branch switch or cached old
executable is used for this same-main trial.

- **926 engine suites +114 cross-origin checks**, zero failures.
- **16992 canonical published own ASan/UBSan checks**, zero failures.
- **CLI339/516→516/516**, and original955 witness504/57→400/20.
- Fresh526-case geometry main/candidate both match Chromium; fresh526-case
  actual ink **main187 wrong/candidate10 wrong,177 mended, zero LOST**.
  All ten remaining wrong spatial signatures, including SHA256, compare
  exactly main/candidate; the separate diagnostics remain0/10 with identical
  output. The375-case955 trial again has14 wrong on both and zero LOST.
- Broad conformance and parse5/XML differentials rerun at the same scores
  above; strict **119 same-main pages, zero RGBA differences**. Prior955,
  927, WOFF, unicode-range and failed-loading CLI gates pass again.
- Complete exclusive fuzz is repeated to completion, same400 parser/
  400 pipeline/600 XML/2400 media/5009 colors/Brotli53+49+6+2000 mutations/
  network57+150, zero findings,4/4 planted faults caught. No build or browser
  ran beside it or the isolated cost run. Six deterministic fonts and full
  manifest remain the byte-identical514d64c2 fixtures.

Fresh fourteen-workload31-repetition rotating **main /copy /candidate**
child wall-ms medians follow. Eleven invariant pixel rows are exactly equal;
the same three intended hidden-control output rows differ.

| Workload | Refreshed main /copy /candidate ms |
| --- | --- |
| system | 41.603 / 42.600 / 41.810 |
| space-plain | 33.269 / 33.177 / 33.646 |
| no-space-plain | 33.023 / 33.527 / 33.493 |
| greek-plain | 31.794 / 30.917 / 31.201 |
| rtl-plain | 31.185 / 31.503 / 31.933 |
| mark-space | 31.562 / 31.192 / 31.050 |
| mark-chain-space | 31.064 / 31.064 / 31.511 |
| variation-space | 30.359 / 30.580 / 30.158 |
| uvs-no-space | 30.964 / 30.642 / 30.430 |
| consume-no-space | 31.044 / 30.482 / 30.692 |
| dev2-control | 30.825 / 30.369 / 29.830 |
| latin-hidden | 29.858 / 30.419 / 30.113 |
| rtl-hidden | 30.522 / 30.974 / 30.729 |
| mark-hidden | 31.467 / 31.440 / 31.737 |

Slower invariant rows are disclosed: system **+0.207ms/0.5%**, real-space
plain **+0.377ms/1.1%**, no-space plain **+0.470ms/1.4%**, RTL plain
**+0.748ms/2.4%**, mark-chain-space **+0.447ms/1.4%**. The identical-main
Greek copy differs by−0.877ms/2.8%; these whole-process medians are not
isolated shaping or an optimization claim. Other invariant rows are lower
this run; both runs, not only the favorable numbers, are retained.

Median peak RSS ranges, KiB (main /copy /candidate): **26264–27304 / 26200–27196 / 25376–26408**.
Refreshed normal binary17624696→17624672 (−24 bytes); configured
17638104→17638088 (−16 bytes). Reconstructed-main link/source-path/layout
differences, not a size or memory-saving claim; the initial run's growth
remains recorded above. No resource cap or floor changed.

To reproduce the refreshed controls, after the normal build and configured
host command above:

```sh
python3 tests/font/927-build-main-control.py --main-ref a01367e8fda5581a9f97c1c811454712b9930a8f
cp build/litebird-main-refresh-927 build/977-main
cp build/927-cli-main-refresh build/977-cli-main
mkdir -p build/977-watch/pm
cp build/977-main build/977-watch/pm/litebird
```

Then run the same published sanitizer, CLI/browser, broad/pixel/fuzz and cost
commands with those refreshed paths. Final short CI and watch-aware landing
follow. One helper-requested main refresh is complete; the moving-main
refresh limit still applies. No self-merge during either landing session's
active watch, and no push after handoff.
