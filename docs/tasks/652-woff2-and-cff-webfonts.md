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

Phase 995 closes the **CFF/OTTO-outline** slice: an OTTO face (CFF
`CharStrings`, no `glyf`/`loca`) loads through the same `load_memory`
boundary, a bounded Type 2 charstring interpreter feeds the existing edge
pipeline, and the WOFF 1 and WOFF 2 decoders pass the OTTO flavor through
unchanged. The same slice narrowed the CSS
source-hint set to the keywords browsers accept, removing the engine's
nonstandard `otf`/`ttf` admissions (55 lost answers in the landing
session's face tour before the narrowing). Independent fontTools fixtures
and an oracle grade byte parity on a straight-line face, oracle-read
advances and bounds on a curved face, subroutine resolution, a recursion
depth guard and a refusal corpus; see
[Phase 995](../phases/995-cff-otto-webfonts.md) and
[finding 995](../findings/995-cff-sources-were-never-loaded.md).

Phase 1042 closes the **CID-keyed** slice: ROS, FDArray, FDSelect (formats 0
and 3), per-FD Private DICTs with their own Local Subrs and per-FD
FontMatrix overrides, into the same Type 2 interpreter; see
[Phase 1042](../phases/1042-cid-cff-webfonts.md) and
[finding 1042](../findings/1042-cid-sources-were-never-loaded.md).

Phase 1097 closes the **CFF2-variable** slice: a CFF2 OTTO face loads through
the same `load_memory` boundary — whitelisted Top DICT, 32-bit INDEX counts,
FDSelect formats 0/3/4, per-FD Private DICTs, an ItemVariationStore — and its
default master renders through the same Type 2 interpreter, the blend
operators applying the default coordinates (every delta zero, the identity);
malformed CFF2 structures refuse the face. No instancing: no avar, no HVAR,
no user-space coordinates. See [Phase 1097](../phases/1097-cff2-webfonts.md)
and [finding 1097](../findings/1097-cff2-sources-were-never-loaded.md).

Phase 1640 closes the **name-keyed CFF 1 seac** slice: `endchar` composes the
base and accent named by StandardEncoding character codes through the font's
charset, with the accent offset and the existing transform/edge pipeline. See
[Phase 1640](../phases/1640-cff-seac-composition.md) and
[finding 1640](../findings/1640-cff-seac-operands-were-codes.md).

**Still open:** hinting
is parsed but unused, and metadata presentation is optional and still absent.
Phase 1640 does not claim CID-keyed or CFF2 seac composition; their behavior
is unchanged. URL/CORS, source fallback and input/output/decompression bounds
are kept as they were.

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

[Phase 1042](../phases/1042-cid-cff-webfonts.md),
[finding 1042](../findings/1042-cid-sources-were-never-loaded.md),
[Phase 1097](../phases/1097-cff2-webfonts.md),
[finding 1097](../findings/1097-cff2-sources-were-never-loaded.md),
`tests/suites/652-woff1-webfonts.cpp`,
`tests/suites/801-woff2-webfonts.cpp`, `tests/suites/995-cff-otto-webfonts.cpp`,
`tests/suites/1042-cid-cff-webfonts.cpp`,
`tests/suites/1097-cff2-webfonts.cpp`, `ROADMAP.md`.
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
