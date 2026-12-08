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
and preserves the original mark context. The revised348-question trial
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
