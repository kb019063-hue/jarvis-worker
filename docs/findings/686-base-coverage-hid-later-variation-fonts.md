# Finding 686: base coverage hid a later font's variation sequence

## What was wrong

After within-face cmap14 support (Phase 684), `family_face` still tested only
`has_glyph(base)`. Thus `font-family: Plain, Variant` rendered the nominal
base from Plain even when Variant supported its FE0F sequence. A UVS-only
base could not choose Variant at all. Keeping the selector on the previous
face prevented splitting but could not repair the initial choice.

## Resolution — Phase 686

Look ahead for FE0E/FE0F before face-run assembly and try sequence coverage
across the ordered named list and matching composite. Preserve weight/style
selection before coverage, newest composite order, base unicode-range lazy
fetching and selected-face ownership. Default UVS requires its ordinary cmap
glyph, whereas explicit non-default UVS can supply a base absent from it.
Only a successful sequence match overrides the old RTL run heuristic. If
none matches, use the existing nominal base procedure. Non-emoji selectors
must not change selection per the pinned CSS Fonts draft; within-face
shaping remains available for them.

## Evidence

Independent fontTools/uharfbuzz fixtures and expected-run oracle, standalone
suite, real CSS layout and CLI known-ink checks are described in
[Phase 686](../phases/686-named-variation-sequence-matching.md).
Run `python3 tests/font/686-check-sequence-render.py --binary build/litebird`:
**6/14 before → 14/14 after**, with no re-recorded engine expectations.
Final sanitizer/regression/cost results are recorded in that phase.

## Still open

This fixes named-family FE0E/FE0F matching, not general grapheme fallback or
installed-font sequence discovery. If no named family supports a pair, the
nominal base procedure may miss an unnamed system font's sequence. Cluster
matching with combining marks, normalization-aware eligibility, emoji/color
policy, async loading and successful-source cache eviction remain open in
[the fallback task](../tasks/656-general-family-list-fallback.md).
