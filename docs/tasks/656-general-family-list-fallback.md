# General font-family character and cluster fallback

Phase 656 implements `unicode-range` composite webfont selection from the
roadmap's Tier 1 fonts item. For lists containing restricted faces it retains
the remaining named families, so `OnlyX, Base` can draw Y from Base without
fetching OnlyX. The rule's descriptor is intersected with cmap, members are
tried newest first, and the supported style/weight matching precedes coverage.

**Still open:** lists with no restricted webfonts retain the older
collapse-to-first-family representation and then use host fallback on a cmap
miss; they do not consistently try each remaining CSS family. Generalize
list resolution without breaking stable family IDs/introspection or the
existing RTL fallback-run preservation. Add independent cmap/advance fixtures
and real CLI ink/layout checks for multiple named families, generics, missing
characters, combining sequences and variation selectors. Per-codepoint face
selection alone is not full grapheme/variation-sequence fallback.

The eight-entry loaded-family cache now uses shared font owners so an emitted
shaped glyph remains valid across cache eviction. The wider fallback/cache
model, repeated failed-source fetches, font-loading lifecycle and bounded
list-resolution-cache design are separate remaining concerns, not completion
claims made by the unicode-range fix. The legacy codepoint glyph-cache key
packs only 13 family-id bits; general list-id expansion should give it full
identity rather than rely on that limit, and the shaped-glyph cache's folded
face-pointer identity also deserves independent collision tests.

## Files

`src/render/FontRenderer.cpp`, `include/litebird/render/FontRenderer.hpp`,
`tests/font/`, `tests/suites/656-unicode-range-webfonts.cpp`, `ROADMAP.md`.

## Described in

[Phase 656](../phases/656-unicode-range-webfonts.md),
[finding 656](../findings/656-unicode-range-was-not-a-font-boundary.md),
CSS Fonts 4 font matching and first available font.

## Note

Use fonts whose actual cmap and advance differ, not family-registration tests
alone. Preserve style/weight-before-coverage and reverse order within a
matching composite. Do not treat a family whose glyph is missing as permission
to select an unrelated weight of that same family.
