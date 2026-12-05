# WOFF2 and CFF webfonts remain unsupported

Phase 652 closes the WOFF **1 TrueType-container** slice of ROADMAP.md Tier 1
item 1 / Wave 1 Fonts and shaping. WOFF 1 compressed/raw tables reconstruct a
bounded SFNT and reach the existing TrueType glyph parser, CSS selection,
layout and rasterization. The independent fontTools oracle and W3C container
corpus are described in the phase. Metadata is informational, not displayed.

Phase 801 closes the **WOFF 2 TrueType-container** slice: Brotli plus the
font-specific transformed glyf/loca/hmtx streams reconstruct a bounded SFNT
that reaches the same parser, and CSS `format("woff2")` is admitted behind
independent WOFF2/reference-font reconstructions and end-to-end
glyph/layout/raster checks, exactly as the acceptance below required before
that guard moved. The oracle, the fixture corpus with byte-exact goldens and
the W3C Format-corpus grade are described in
[Phase 801](../phases/801-woff2-webfonts.md).

**Still open:** CFF/OTTO outlines, whether delivered directly or inside WOFF
or WOFF 2 — a CFF renderer, not a container decoder, is the work. A generic
container decoder is not an OpenType sanitizer or a CFF renderer. Keep
URL/CORS, source fallback and input/output/decompression bounds intact.
Metadata presentation is optional and still absent.

The other roadmap font tasks (variable fonts, unicode-range face selection,
CSS font controls and shaping coverage) are separate; Phases 652 and 801 do
not claim to finish them.

## Files

`src/render/WoffDecoder.cpp`, `include/litebird/render/WoffDecoder.hpp`,
`src/render/Woff2Decoder.cpp`, `include/litebird/render/Woff2Decoder.hpp`,
`src/render/FontRenderer.cpp`, `include/litebird/render/FontRenderer.hpp`,
`src/css/DocumentStyles.cpp`, `tests/font/`, `tests/suites/652-woff1-webfonts.cpp`,
`tests/suites/801-woff2-webfonts.cpp`, `ROADMAP.md`.

## Described in

[Phase 652](../phases/652-woff1-webfonts.md),
[finding 652](../findings/652-woff-sources-were-never-loaded.md),
[Phase 801](../phases/801-woff2-webfonts.md),
[finding 801](../findings/801-woff2-sources-were-never-loaded.md), ROADMAP.md
Tier 1 item 1 / Wave 1 Fonts and shaping.

## Note

Use an independent font/tool oracle for table reconstruction and glyph
output, not two paths through the engine's own parser. WOFF1's existing
291-case W3C accept/refuse check and WOFF2's 296-case Format-corpus grade are
container checks, not CFF rendering conformance or a modern browser screenshot
comparison.
