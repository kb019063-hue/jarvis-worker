# Covered Devanagari nukta composites do not decompose for shaping

**Repaired in Phase 955** ([phase](../phases/955-font-aware-devanagari-nukta-normalization.md),
[finding](../findings/955-covered-indic-composites-skipped-normalization.md)).

Before Phase955, nominal cmap coverage for precomposed forms suppressed the
canonical expansion used by HarfBuzz's Indic shaper. Phase927 discovered
ten red rich-font witnesses (U+0929, U+0934, U+0958..U+095F followed by X):
missing nukta ink, with equal overall extent. Its separate nominal font
without U+093C correctly isolated script identity from normalization.
This was not a regression from the Phase927 danda repair.

Dev2 now uses HarfBuzz12.1.0's font-aware no-short-circuit normalization:
covered composites may expand; missing components prevent expansion;
U+0931 never decomposes; original mark-bearing runs may recompose covered
NFC forms, while originally all-simple runs skip recomposition. Variation
clusters retain cmap14, marks order stably by modified CCC within the
32-mark bound, and source clusters/mark anchors survive. Non-Indic
normalization is unchanged. An unmapped CGJ stays in its already selected
Dev2 face run so normalization does not lose original mark context.

Seven deterministic fonts and237 independent contracts include missing
components/composites, default/nondefault/unsupported selectors, distinct
mark outlines/IDs, exact spatial ink, source byte clusters, owners and the
sort-cap boundaries. Native and canonical published sanitizer:10273 checks;
real CLI89/162→162/162. The original diagnostic now passes10/10:

```sh
make -j2 all
python3 tests/font/927-build-cli-fixture.py --output build/955-cli
python3 tests/font/927-check-devanagari-script-render.py --binary build/955-cli --diagnostic-normalization
python3 tests/font/955-check-nukta-render.py
```

The independent375-question Chromium/main/candidate trial mends73 and
loses none. The initial draft lost two absent-CGJ cases and was rejected;
those inputs remain as controls, not follow-up regressions.

**Still separate:** Indic syllable/matra reordering, wider cluster fallback
and [paragraph/digit danda context](927-danda-loses-paragraph-context.md).
Eight pre-existing browser context disagreements remain unchanged. No
claim of full Indic shaping or general ScriptExtensions parity.

## Files

`src/render/FontRenderer.cpp`, `tests/font/955-*`,
`tests/suites/955-devanagari-nukta-normalization.cpp`, `tools/shaping/README.md`.

## History

[Phase927](../phases/927-devanagari-script-itemization.md),
[finding927](../findings/927-danda-punctuation-forced-devanagari.md),
[Phase955](../phases/955-font-aware-devanagari-nukta-normalization.md).

Phase955 also retains no-space/absent-CGJ tail controls: Indic ignorables
without a space glyph are omitted only after GSUB/GPOS, avoiding visible
notdef ink while preserving normalization barriers and mark indices. The
[unchanged non-Indic counterpart](955-non-indic-ignorables-without-space-paint-notdef.md) remains open.

Phase955 retains six separate two-face ink contracts as well as237 direct-face
contracts. CGJ retention requires strong Devanagari in the selected face
fragment; mark-only fallback fragments keep their previous matching policy.
The375-question trial has14 unchanged disagreements: eight old927 context
cases and six inherited-only fragment geometries (browser52px vs engine32px);
73 mended, zero LOST. Canonical final published validation is recorded in the
phase file; prior source-specific runs are not substituted for it.
