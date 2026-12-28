# Finding 955: covered Indic composites skipped normalization

Phase927's rich-font diagnostic was red on ten scalars: U+0929, U+0934,
U+0958..U+095F. Dev2 copied its original scalars into shaping without
normalization, so nominal coverage suppressed the additional nukta glyph.
This was independent of the repaired danda script resolver.

The fix is not NFD or unconditional expansion of those ten values.
HarfBuzz12.1.0's Indic shaper selects
`COMPOSED_DIACRITICS_NO_SHORT_CIRCUIT`, refuses decomposition of U+0931,
and refuses mark-first composition. Its generic normalizer only runs
recomposition when the **original** script run contains a mark after its
first scalar. Thus even NFC-composable U+0929 and U+0934 stay expanded in
an originally all-simple run; the same inputs with a following original
mark can recompose when the font covers the result. Unicode composition
exclusions U+0958..U+095F cannot recompose. Missing components prevent
expansion; variation clusters keep their cmap14 path.

Phase955 gives Dev2 that font-aware policy, modified-CCC stable ordering
(with HarfBuzz's32-mark sort bound), source clusters and existing anchor
positioning. Other scripts' normalization is unchanged.

## A rejected draft

An unmapped CGJ could select another face and split the source run before
normalization. The first browser trial found **two LOST** cases: main and
Chromium gave50/54px for U+0929/U+0934 followed by CGJ and X; the draft gave
80/80px. Changing only the fixture to nominally map CGJ would hide this.
The retained sixth font has no CGJ cmap glyph. The correction keeps an
invisible CGJ in its already selected Dev2 face run, as selectors/joiners
already are. It adds no face search, changes no non-Indic matching rule,
and preserves the original mark context. The revised350-question trial
has **60 mended, zero LOST** and the same eight old927 context mismatches.

## Verification status

See [Phase955](../phases/955-font-aware-devanagari-nukta-normalization.md)
for reproducible commands and the live completion status. Wider Indic
syllable/matra reordering, general cluster fallback and paragraph/digit
script context remain outside this repair.

Independent policy sources:

- [Indic callbacks and mode, HarfBuzz12.1.0](https://github.com/harfbuzz/harfbuzz/blob/12.1.0/src/hb-ot-shaper-indic.cc#L1510-L1574)
- [Font-aware decomposition, original all_simple and recomposition](https://github.com/harfbuzz/harfbuzz/blob/12.1.0/src/hb-ot-shape-normalize.cc)
- [32-mark ordering bound](https://github.com/harfbuzz/harfbuzz/blob/12.1.0/src/hb-ot-shaper.hh)


## Missing-space safety

A further bare-tail ink control rejected a draft that retained CGJ but
painted `.notdef` when that selected face lacked a space glyph. Main's
U+0929+CGJ had160 black pixels over10px; the draft had264 over47px, despite
equal30px advances. The corrected Dev2 path omits surviving ignorables
only after GSUB/GPOS and attachment propagation if space is absent, leaving
normal missing visible glyphs and non-Indic policy alone. Seven fonts,
237 contracts,10189 native checks and156 exact spatial-ink CLI contracts
include these tails without a covering X. The strengthened369-question
browser trial mends73 and loses none. The pre-existing
[non-Indic counterpart](../tasks/955-non-indic-ignorables-without-space-paint-notdef.md)
is explicitly left open.


## Mark-only fallback fragments

A final CSS-range probe rejected the previous ready draft before handoff:
U+0931 in the first face and acute+CGJ in a no-space second face painted
289/49 rather than main/HB185/35 (dot:295/49 rather than201/37). Whole-text
Dev2 context does not reach the face-local normalizer. The CGJ-retention
exception now requires strong Devanagari in the selected face fragment;
inherited-only fragments keep their previous matching policy. No general
script propagation or non-Indic ignorable-output policy changes.

Six two-face HB ink contracts supplement237 direct-face contracts;
10273 native/public-owner/paint checks and CLI89/162→162/162 pass. The
375-question browser trial mends73, loses none. Its14 remaining mismatches
are unchanged: the previous eight context questions plus six newly exposed
mark-fragment width questions (browser52px, main/candidate32px). They are
not claimed fixed by canonical nukta normalization. Final published full
validation is tracked in the phase file.
