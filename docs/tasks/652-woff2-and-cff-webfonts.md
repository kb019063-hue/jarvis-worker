# WOFF2 and CFF webfonts remain unsupported

Phase 652 closes the WOFF **1 TrueType-container** slice of ROADMAP.md Tier 1
item 1 / Wave 1 Fonts and shaping. WOFF 1 compressed/raw tables reconstruct a
bounded SFNT and reach the existing TrueType glyph parser, CSS selection,
layout and rasterization. The independent fontTools oracle and W3C container
corpus are described in the phase. Metadata is informational, not displayed.

**Still open:** WOFF2 containers (Brotli plus the font-specific transforms),
and CFF/OTTO outlines, whether delivered directly or inside WOFF. Do not admit
CSS `format("woff2")` merely to fetch an unusable face. Add independent
WOFF2/reference-font reconstructions and end-to-end glyph/layout/raster
checks before changing that guard. A generic container decoder is not an
OpenType sanitizer or a CFF renderer. Keep URL/CORS, source fallback and
input/output/decompression bounds intact. Metadata presentation is optional
and still absent.

The other roadmap font tasks (variable fonts, unicode-range face selection,
CSS font controls and shaping coverage) are separate; Phase 652 does not
claim to finish them.

## Files

`src/render/WoffDecoder.cpp`, `include/litebird/render/WoffDecoder.hpp`,
`src/render/FontRenderer.cpp`, `include/litebird/render/FontRenderer.hpp`,
`src/css/DocumentStyles.cpp`, `tests/font/`, `tests/suites/652-woff1-webfonts.cpp`,
`ROADMAP.md`.

## Described in

[Phase 652](../phases/652-woff1-webfonts.md),
[finding 652](../findings/652-woff-sources-were-never-loaded.md), ROADMAP.md
Tier 1 item 1 / Wave 1 Fonts and shaping.

## Note

Use an independent font/tool oracle for table reconstruction and glyph
output, not two paths through the engine's own parser. WOFF1's existing
291-case W3C accept/refuse check is a container check, not CFF rendering
conformance or a modern browser screenshot comparison.
