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
The native/public suite passes16992 checks. See
[Phase977](../phases/977-default-ignorables-without-space.md) for commands,
final acceptance status and remaining scope. Non-Indic normalization,
matching, paragraph script propagation and Indic syllable reordering are
not part of this output-only repair.
