# Finding 684: the variation cmap was never read

The cmap loader stopped after selecting ordinary format 12 (or used format
4), so optional format 14's Unicode variation sequences were never examined.
The shaper treated every selector as a surviving ignorable, even when the
selected font explicitly supplied another glyph. The renderer could also
match the selector to a different family before the shaper saw its base.

**Phase 684** validates and retains the optional table, exposes bounded
binary-search variation lookup, consumes supported selectors while mapping
normalization clusters, carries their glyph through recomposition to GSUB /
GPOS, and keeps selectors on their base face. Unsupported selectors remain
ignorable, rather than becoming visible missing-glyph boxes. Loading another
font's bytes, or rejecting a memory reload, cannot retain stale UVS offsets.

Independent fontTools/HarfBuzz evidence: exact six-field shaping **5/15 →
15/15**; real CLI independently known ink/area **4/11 → 11/11**. The focused
suite checks **547** assertions, including malformed optional subtable
boundaries, exact array sharing versus partial overlaps, reloads, lazy subset
isolation and CSS layout. See
[phase](../phases/684-cmap14-variation-glyph-selection.md) for commands,
validation status, costs and limits.

**Still open:** this does not change family eligibility from single-base
cmap coverage to variation/grapheme coverage. A first named font with the
ordinary base but without the requested UVS still wins over a later font
that supports it, and a UVS-only base is not enough to select a named face.
Complete cluster fallback, language/script-specific shaping (especially
Indic), emoji presentation policy and wider loading/cache lifecycle remain
open. Existing shaping preprocessing is retained, not replaced.
