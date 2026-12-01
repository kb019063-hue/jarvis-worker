# Finding 652 — WOFF sources were never loaded

## What was wrong

Roadmap Tier 1 fonts supported TrueType SFNT data but skipped CSS WOFF 1
format hints without fetching. Unhinted WOFF data reached the same TrueType
parser and failed the signature check. Existing webfont tests even pinned
WOFF as unsupported. A site's valid TrueType font could therefore be unusable
solely because it was packaged in the standard WOFF 1 container.

## What changed

Phase 652 adds a bounded WOFF 1-to-SFNT decoder at the shared font memory
loading boundary and admits CSS `format("woff")`. Header/directory/layout,
lengths, padding, zlib streams and checksums are checked before use; metadata
is informational and is never inflated or interpreted. The restored SFNT
then goes through existing TrueType outline validation. Source fallback and
URL/CORS policy remain unchanged. WOFF2 is still skipped/refused; CFF outlines
are still unsupported. The old unsupported-format assertion now covers WOFF2,
not a removed limitation disguised as an expected result.

## Verification

Independent **fontTools 4.69.1 / zlib 1.2.13** fixtures, manifest and generator
live in `tests/font/`. Both raw and compressed containers reconstruct the
**21,768-byte / 11-table** Ahem SFNT byte-for-byte. The saved base refuses the
same WOFF fixture. The standalone suite has **5,695** checks including CSS
selection/layout, corruption/bounds and 1,200 deterministic mutations. An
additional seven-font differential gives **14/14** exact reconstructions.
Pinned W3C contract, reproducible commands, honest oracle limits and full
validation results are in
[Phase 652](../phases/652-woff1-webfonts.md).

## Still open

WOFF2 and CFF/OTTO outlines, full OpenType sanitization, metadata presentation
and the remaining CSS/font/shaping features explicitly listed in the roadmap.
This repairs one Tier 1 dependency slice, not all webfont or font rendering
support.
