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
separate output deletion from coverage and GSUB behavior. All16 supported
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
