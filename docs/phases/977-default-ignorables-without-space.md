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


## Final independent results on32f024b main vs019c4721 production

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


## Final published validation and reproducible commands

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

## Isolated main/copy/candidate cost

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


## Helper-requested executable-main refresh1 (in progress)

The first finished head8f1dd9cb passed all11 short CI jobs (run48183854091),
but the prior watch had ended before taking it. The landing session explicitly
said it was not taken and not tried; no independent landing validation is
claimed. The merge helper required current executable main **a01367e8**
(63 commits ahead) and started obsolete full CI on the old head. This branch
merged that main cleanly and remains draft/WIP while native, canonical own
sanitizer, broad gates, strict same-main pixels, independent geometry/ink,
exclusive fuzz and fresh isolated costs are repeated. Production logic and
all six strengthened fixtures are unchanged. No earlier run is substituted
for this refreshed acceptance.
