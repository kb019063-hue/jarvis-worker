# Missing Latin composites use covered canonical parts (Phase 240, finding 244).

**Missing Latin composites use covered canonical parts (Phase 240, finding 244).** Same-face canonical decomposition removes .notdef only when every part is covered; existing glyphs stay intact.

**The stacked-mark discrepancy is fixed in Phase 250 (finding 254):** executing GPOS in lookup order instead of type batches makes all seven reduced cases match HarfBuzz.

**Phase 501 (finding 501)** extends covered 1-step and alternate partial canonical decomposition across non-Indic scripts (`docs/phases/501-general-opentype-normalization.md`), and **Phase 534 (finding 534)** adds font-aware Hangul syllable/jamo decomposition (`docs/phases/534-hangul-shaping.md`).

## Files

`src/render/FontRenderer.cpp`, `tools/shaping/decomposition_diagnostic.py`, `tools/shaping/normalization_diagnostic.py`, `tools/shaping/hangul_diagnostic.py`

## Described in

`docs/phases/240-latin-covered-decomposition.md`, `docs/findings/244-missing-latin-composites.md`, `docs/phases/501-general-opentype-normalization.md`, `docs/findings/501-general-opentype-normalization.md`, `docs/phases/534-hangul-shaping.md`, `docs/findings/534-hangul-shaping.md`, `docs/phases/547-opentype-source-clusters.md`, `docs/findings/547-opentype-source-clusters.md`

## Note

The seven-case Latin diagnostic, 32-case general normalization diagnostic, 44-case Hangul diagnostic, and 36-case source-cluster diagnostic (`20` DejaVu plus `16` synthetic, Phase 547) pass; Indic (`dev2`) normalization, Indic/USE feature staging and cross-font fallback remain separate.
