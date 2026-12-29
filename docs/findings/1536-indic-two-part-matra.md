# Finding 1536 — Devanagari left matras lacked visual reordering and cluster provenance

- **Severity**: Medium — Devanagari text can be shaped in logical rather than visual order, and its source clusters cannot be mapped reliably after the reorder.
- **Status**: Bounded `dev2` two-part-matra reordering resolved in Phase 1536; full Indic/USE shaping remains open.
- **Affected Files**: `include/litebird/render/FontRenderer.hpp`, `src/render/FontRenderer.cpp`, `tests/suites/1536-indic-two-part-matra.cpp`

## Problem

Phase 547 published source clusters but did not implement the Indic shaper's visual matra reorder. Unicode normalization leaves `U+093F` and `U+094E` atomic, so the existing normalization rounds cannot supply the required ordering. On a layout-free Devanagari face, `कि` remained `KA + I` instead of `I + KA`; in `क्रि` and `क्कि`, the matra also needed a final move after the standalone halant rather than remaining at the syllable edge.

The cluster side is equally important. Moving a slot without merging the corresponding source range can report a later consonant's cluster for the matra, while merging too broadly can erase the boundary before the next syllable. A font without an actual `dev2` script also exposes HarfBuzz's old Indic fallback for a terminal `Halant + ZWNJ`, including when its GSUB table contains only `DFLT`/`deva` lookups.

## Root cause and fix

1. **Keep the reorder out of Unicode normalization.** The new pass is bounded to the two Devanagari visual left matras. It does not invent canonical decompositions for split matras and does not change non-`dev2` normalization.
2. **Carry private shaping metadata.** `ShapingGlyph` now carries the source codepoint, visual position, and syllable ID through GSUB substitutions. Public `PositionedGlyph` and `ShapedGlyph` results retain their existing fields and meanings.
3. **Perform both reorder stages with the required feature timing.** The initial pass establishes visual positions and reverses the left-matra sequence with attached marks. The final pass after early GSUB moves the matra relative to the halant/base and merges the affected source clusters. `rlig`-only lookups are deferred until after that final move; shared lookups remain early, and non-Indic runs are unchanged.
4. **Handle the old-spec joiner boundary narrowly.** A terminal `Halant + ZWNJ` chunk is marked during the initial scan. Its cluster merge is applied after early GSUB only if the halant survived. Thus early `ccmp` consumption suppresses the merge, while deferred `rlig` leaves the halant in place and permits it. An actual `dev2` plan does not take this fallback.

## Verification

- `tests/suites/1536-indic-two-part-matra.cpp` passes with one `TEST`, covering both left matras, conjuncts, post-base matras, clusters, ZWNJ, a Latin control, and matched `ccmp`/`rlig` cases.
- The same test fails against the unmodified renderer at the first glyph-order assertion.
- Nukta regression: **237 cases, 10,265 checks, 0 failures**. Source-cluster, Latin mark-order, leading-mark, general normalization, and default-ignorable ligature suites also pass; the full plain run passed **1,320/1,320 engine suites** and **114 cross-origin checks**.
- Controlled HarfBuzz comparisons: fresh plain, `ccmp`, and `rlig` fonts each **48/48**; fresh `dev2` `ccmp` and `rlig` fonts each **48/48**; `955-full.ttf` **48/48**; and the focused 37-case set has **0 differences on each fresh font**.
- A 54-case stress comparison introduced no new differences versus the unmodified renderer; residual malformed/repeated-virama differences are pre-existing and outside this bounded pass.

## Remaining limits

This is not a full Indic or USE shaper or a general GSUB stage scheduler. General syllable reordering, general cluster fallback, per-glyph advance clusters, cursor/selection semantics, dotted-circle insertion, broader feature-stage ordering, and conjunct-specific GSUB features remain separate.
