# Covered Devanagari nukta composites do not decompose for shaping

**Still open:** with nominal cmap coverage for both the precomposed form and
its components, Dev2 shaping does not perform the canonical decomposition
that HarfBuzz's Indic shaper uses. Phase 927 found this while independently
checking script identity; it exists before the danda repair and is not
changed by it. It is normalization, not a script-classification failure.

Ten single-scalar strings expose it with the deterministic rich Phase927
font: U+0929, U+0934, U+0958..U+095F each followed by ASCII X. HarfBuzz12.1.0
returns an additional nukta mark whose outline contributes 32 pixels at20px;
the engine retains the nominal glyph (1000 vs1032 black pixels, equal ink
extent80px). The ordinary Phase927 repertoire guards use a separate nominal
font without U+093C for these ten scalars, so decomposition cannot obscure
the script-plan witness. Both fonts are committed and the failing diagnostic
is retained, not converted into a passing expectation.

Reproduce after building Phase927's configured CLI:

```
python3 tests/font/927-check-devanagari-script-render.py --diagnostic-normalization
```

Expected current result **0/10**, exit1. Run without that flag for the separate
script-itemization contracts. Do not change the general non-Indic normalizer
or patch only these glyphs: specify the intended Indic normalization policy
against independent HarfBuzz data, preserve clusters, fallback face coverage,
mark anchors and all earlier script diagnostics. Multi-codepoint syllable
reordering remains another part of the existing Indic shaping gap.

## Files

`src/render/FontRenderer.cpp`, `tests/font/927-make-devanagari-script-fixtures.py`,
`tests/font/927-check-devanagari-script-render.py`, `tools/shaping/`.

## Described in

[Phase 927](../phases/927-devanagari-script-itemization.md),
[finding 927](../findings/927-danda-punctuation-forced-devanagari.md).

## Note

Pre-existing gap, not a regression introduced by Phase927. Keep the diagnostic
red until repaired, rather than relaxing an expectation or deleting a witness.
