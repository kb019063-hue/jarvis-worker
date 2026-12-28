# Finding 753: block boundaries lost Devanagari script identity

## What was wrong

`classify_codepoint_script` recognized only the basic U+0900..097F block.
Unicode 17 Script=Devanagari also contains U+A8E0..A8FF and U+11B00..11B09:
42 characters fell through to Common. Between a Devanagari base and Latin,
they resolved as Latin, splitting same-script base/mark fallback units and
losing script-specific OpenType features even inside one selected font.
Phase 742 explicitly deferred U+A8FF for this reason. On pristine main
`fd483e2f`, the configured real CLI passes only **3/83** independent contracts;
the focused suite fails check 16 on U+A8E0.

## What changed

Phase 753 adds exactly those two Unicode 17 strong-script ranges to the
existing Dev2 classifier. Inherited handling still precedes it. No matching,
normalization, run-splitting, loader, cache, ownership or shaper algorithm changes.
The old Phase 742 deferred case is now a positive regression. This is script
identity preservation, not full Indic shaping or cross-script unit matching.

## Verification

Node's exhaustive Unicode 17 Script property inventory is cross-checked with
fontTools. Three generated Ahem-derived fonts distinguish physical faces,
position marks and expose Dev2-only substitutions. HarfBuzz predicts 83 exact
runs independently: all 42 extension feature witnesses, named and installed
fallback for all 19 extension marks, and three unchanged controls. The focused
suite passes **3069 normal + 3069 canonical ASan/UBSan checks**, with no report,
comparing glyph IDs, offsets, advances, font identities and original byte
clusters; the configured unmodified CLI independently passes predicted ink and
solid-area checks **3/83 → 83/83**.

Initial **767-suite** regressions pass; strict existing RGBA pixels are unchanged
across **117** pages. After two clean main integrations, final **770-suite**
regressions, the 3069-check canonical sanitizer suite, all conformance gates,
CLI 83/83 and isolated full fuzzing pass again. Commands, regression results and controlled costs are in
[Phase 753](../phases/753-devanagari-extension-itemization.md).

## Still open

Indic syllable/conjunct shaping, general Unicode script itemization and
ScriptExtensions, over-bound/general grapheme units, cross-member aggregation,
platform discovery and asynchronous loading remain open under task 656 and
the roadmap. These synthetic witnesses make no universal real-font claim.
