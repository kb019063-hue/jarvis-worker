# Phase 1536 — Indic dev2 two-part matra reordering

Resolves the remaining bounded part of [Finding 1536](../findings/1536-indic-two-part-matra.md): the `dev2` pre-base matras need visual reordering without changing the public shaped-glyph result types or the source-cluster contract from Phase 547.

## What was wrong

Unicode canonical normalization does not decompose Devanagari `U+093F` (I) or `U+094E` (prishthamatra E). They remain atomic codepoints, but their visual position is before the consonant. Litebird's normalization rounds therefore left `कि` in logical order, and a conjunct such as `क्रि` or `क्कि` could not place the matra after the standalone halant while retaining the correct source cluster.

A single unconditional adjacent swap is not sufficient. HarfBuzz 12.1 performs an initial visual-position reorder, applies the Indic GSUB stages, and then performs a final matra move. The final move is what puts the matra after a halant rather than leaving it at the syllable edge. Reordering also has to preserve attached nukta/joiner slots and merge clusters in the same ranges as `hb_buffer_t::merge_clusters_impl`.

There are two related timing details in the focused controls. `ccmp` is an early Indic feature, while `rlig` is a common feature applied after final reordering. Also, a face with only `DFLT`/`deva` GSUB tables uses HarfBuzz's old Indic fallback even though it has lookups; only an actual `dev2` script selects the new-spec path.

## Implementation

- Added private Indic source-codepoint, visual-position and syllable metadata to `TrueTypeFont::ShapingGlyph`. The metadata travels with GSUB copies and ligature results; `PositionedGlyph` and `FontRenderer::ShapedGlyph` are unchanged.
- Added a bounded `dev2` pass for the two visual left matras, `U+093F` and `U+094E`. It finds the syllable/base boundaries needed for this pass, stable-sorts visual positions, reverses the left-matra sequence while restoring attached marks, and leaves unrelated scripts and post-base matras alone.
- Split only the `dev2` GSUB plan needed by this pass. Early lookups run before the final matra move; `rlig`-only lookups are deferred until after that move. A lookup shared with an earlier feature stays in the early pass, and non-Indic runs retain their existing single-pass behavior.
- Added the final pre-base move after the early GSUB passes. This handles `क्रि` and `क्कि` after substitution and uses the existing `merge_slot_clusters` helper rather than inventing a general cluster fallback. Deferred `rlig` lookups then run before advances and default-ignorable hiding.
- Kept the old Indic fallback narrow and timing-aware. A terminal `Halant + ZWNJ` chunk is marked during the initial scan, but its cluster merge is applied to the run only after early GSUB. If `ccmp` consumed the halant, the merge is skipped; if the halant survived because `rlig` is deferred, the merge happens. DFLT/deva old-spec plans take this path, while an actual `dev2` plan does not.

The pass is deliberately not a complete Indic or USE syllable machine or a general OpenType stage scheduler. Repeated/malformed matra sequences, general consonant-position updates, dotted-circle insertion, cursor/selection behavior, per-glyph advance clusters, and other conjunct-specific feature stages remain separate work.

## Verification

The focused regression is `tests/suites/1536-indic-two-part-matra.cpp`, with one `TEST`. It builds synthetic SFNTs and checks both left matras, KA/KA and KA/RA conjunct placement, post-base matra preservation, source clusters, the layout-free ZWNJ boundary, a Latin control, and matched `ccmp`/`rlig` ligature cases with their different ZWNJ cluster outcomes.

```sh
python3 tools/ci/one_suite.py ./build/test_suite tests/suites/1536-indic-two-part-matra.cpp
# PASS: indic_two_part_matras_reorder_with_source_clusters

python3 tools/ci/one_suite.py ./build/test_suite tests/suites/955-devanagari-nukta-normalization.cpp
# Nukta955: 237 cases, 10265 checks, 0 failures

python3 tools/ci/one_suite.py ./build/test_suite tests/suites/547-opentype-source-clusters.cpp
# PASS: opentype_source_cluster_indices
```

The same focused suite was also run against a renderer compiled from `HEAD` before the change; it failed at the first glyph-order assertion, so it is a negative control rather than a test that passes for an unrelated reason. Latin mark-order, leading-mark, general normalization, and default-ignorable ligature suites were rerun successfully as non-Indic controls. A sequential current `build/test_suite` was rebuilt after the final source and test edits.

Focused HarfBuzz 12.1.0 / `uharfbuzz` 0.52.0 comparisons used the same font bytes and compared glyph ID, advances, offsets, and source cluster:

| Controlled input | Result |
| --- | ---: |
| Fresh minimal plain font, 48 cases | **48/48 exact matches** |
| Fresh minimal `ccmp` font, the same 48 cases | **48/48 exact matches** |
| Fresh minimal `rlig` font, the same 48 cases | **48/48 exact matches** |
| Fresh minimal `dev2` `ccmp` and `rlig` fonts, the same 48 cases each | **48/48 exact matches on each** |
| `tests/font/955-full.ttf`, the same 48 cases | **48/48 exact matches** |
| Focused 37-case matra/joiner set on each fresh font | **0 differences on plain, ccmp, and rlig** |

The controlled fonts and probe scripts are local measurement artifacts under `/tmp`; they are not added to Git. A 54-case stress comparison introduced no new differences versus the unmodified renderer. Its remaining repeated-virama/malformed-sequence differences are pre-existing broader Indic behavior, not acceptance evidence for this bounded pass.

## Repository-wide verification

- `make -j1 test` passed **1,320/1,320 engine suites** and **114 cross-origin checks**.
- The `conformance`, `js-conformance`, `dom-conformance`, `url-conformance`, `xml-conformance`, `wpt`, and `diff-trees` targets passed. The HTML corpus reported **1,973/1,973**; WPT reported **19,006/20,137** passing subtests against its **19,001** floor, with no unlisted failure.
- `diff-xml` passed after installing its declared `lxml` dependency: **4,000 documents, 0 differences**, and **3,000/3,000 round trips**.
- `make -j1 fuzz` passed all seven parts: parser, pipeline, XML, media (**2,400 cases**), color, Brotli, and network mutations reported no findings.
- `check_suites.py`, `check_docs.py --base origin/main`, and `check_numbers.py` report no failures.
- The permitted focused `asan-suite` command built the sanitizer engine, but compiling the all-suites test object reached the sandbox's **3.8 GiB** limit with no swap and was stopped. It produced no sanitizer test result; the full sanitizer jobs remain CI's responsibility.

## Remaining limits

- Full Indic/USE syllable reordering and font-specific `half`, `blwf`, `pstf`, `pref`, and related conjunct features are separate.
- General GSUB stage scheduling beyond the focused early/`rlig` split, general cluster fallback, per-glyph advance clusters, cursor/selection semantics, dotted-circle insertion, and real-font positioning differences remain open.
