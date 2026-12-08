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

Canonical own sanitizer (after push), real CLI red/green, independent
Chromium/main/candidate with ink, broad gates, strict same-main pixels,
exclusive fuzz, deterministic regeneration and isolated costs are pending.
Draft/WIP until complete.

## Sources

- [HB12.1 hide policy](https://github.com/harfbuzz/harfbuzz/blob/12.1.0/src/hb-ot-shape.cc#L828-L851)
- [HB12.1 deletion/cluster policy](https://github.com/harfbuzz/harfbuzz/blob/12.1.0/src/hb-buffer.cc#L656-L700)


## Targeted independent results on32f024b main vs019c4721 production

- Clean native main rebuilt against the final new suite: **829 failed
  assertions**. Candidate: **690 direct +576 public,16992 checks**, all pass.
- Configured real CLI: **367/516 →516/516** exact spatial-ink contracts.
  These are HB12.1+geometric-outline expectations, not candidate snapshots.
- Independent Chromium158 geometry trial: **526/526 main and candidate**.
  It mends nothing because advances were already correct: this is why a
  width-only browser trial was insufficient for this task.
- Independent actual Chromium PNG trial: **526 cases, main159 wrong,
  candidate10 wrong;149 mended, zero LOST**. It compares black-pixel area,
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
floor is lowered. Full broad/fuzz/cost and published own sanitizer completion
remain pending below.
