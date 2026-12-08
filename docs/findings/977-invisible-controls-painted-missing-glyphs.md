# Finding 977: invisible controls painted a missing-glyph box

A default-ignorable surviving shaping became a zero-advance space glyph.
Without nominal U+0020 coverage this is glyph0, whose visible notdef outline
was painted. Phase955's Dev2-only output exception did not cover non-Indic
or visual RTL output. A width-only trial cannot detect that extra ink.

Phase977 uses HarfBuzz12.1's missing-space output deletion policy across
script directions, after all shaping/attachment work so indices and
normalization barriers are intact. An in-place compaction merges removed
source clusters like HB. Only surviving default-ignorables are removed;
GSUB-produced visible substitutions and actual missing visible characters
remain. Existing real-space hidden slots remain unchanged.

Six deterministic fonts and690 independent HB contracts cover controls,
coverage, selectors, consumed controls, mark attachment and source clusters.
The native/public and canonical published sanitizer suites pass16992 checks;
real CLI339/516→516/516. The526-case independent browser ink trial mends177
and loses none, leaving ten unchanged RTL paint/context diagnostics. All
921 engine suites +114 cross-origin checks, strict119-page same-main pixels,
full exclusive fuzz and isolated main/copy/candidate costs pass. See
[Phase977](../phases/977-default-ignorables-without-space.md) for commands,
final acceptance status and remaining scope. Non-Indic normalization,
matching, paragraph script propagation and Indic syllable reordering are
not part of this output-only repair.
