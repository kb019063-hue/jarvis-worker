# Phase 686: match variation sequences across named fonts

## What was wrong

Phase 684 made cmap14 shape within a selected face. The earlier family
matcher still selected the first face covering the nominal base, even when
only a later family covered its variation sequence. Non-default UVS-only
bases were also ineligible without ordinary cmap coverage. This is the next
bounded slice of ROADMAP Tier 1 fonts / Wave 1, not general cluster fallback.

## What changed

`shape_text` looks ahead for FE0E/FE0F after a non-selector, non-join-control
base. It first tries the whole pair through the existing ordered named-family
and matching-composite traversal. `family_face` uses cmap14 sequence coverage
rather than nominal cmap when given a selector. A default UVS must still have
a nominal glyph; a non-default UVS need not. Style/weight selection remains
before coverage, composite entries newest first, and unicode-range checks the
base before fetching. A selector never independently loads a face.

A successful sequence choice overrides the legacy unrestricted-family RTL
run heuristic. Otherwise existing base-character matching and its heuristic
remain intact. Selector retention then keeps the chosen face for shaping.
No new cache, public matching API, storage or ownership mechanism is added.
One-codepoint APIs remain one-codepoint APIs. Cache failures and owners follow
the established registration and shared-owner contracts.

CSS Fonts 4 was read at CSSWG commit
`ccbabac02fdc3a45f406fb6cc855cd3ec6bf3321`,
[`css-fonts-4/Overview.bs`](https://github.com/w3c/csswg-drafts/blob/ccbabac02fdc3a45f406fb6cc855cd3ec6bf3321/css-fonts-4/Overview.bs),
sections **Cluster matching** and **font-variant-emoji**. The former requires
whole-sequence matching before nominal base fallback; the latter explicitly
says selectors other than FE0E/FE0F must not affect font selection. Those
other selectors still shape if supported by the already selected face.

## Independent verification

`686-make-sequence-fixtures.py` uses fontTools 4.69.1 and uharfbuzz 0.52.0 /
HarfBuzz 12.1.0. Three public-domain/CC0 Ahem derivatives have independently
read-back nominal/variation cmaps, glyph IDs, distinct advances and a sentinel
glyph identifying each face. The manifest records hashes and pinned versions.
Regeneration is byte-identical. It stores literal UTF-8 text: the internal
C++ JSON helper is not the script JSON parser and does not decode non-ASCII
Unicode escapes. Font attribution remains in `tests/font/README.md`.

Expected family decisions are explicit CSS matching contracts, **not** output
from HarfBuzz's nonexistent CSS family matcher. HarfBuzz independently shapes
each expected face run; tests compare glyph ID, advance, offsets, source-byte
cluster and the independent face sentinel. Cases cover ordinary text, later
and reversed lists, default/non-default UVS, FE0E/FE0F, heart, supplementary
base, UVS-only base, absent sequence, supplementary selector that must not
change selection, repeated selectors and RTL. Additional checks cover lazy
loads, selector-only ranges, weight/style-before-coverage, reverse composites,
synthetic slant, repeated measurement, glyph-cache access and actual CSS layout.

```sh
python3 -m pip install --target build/686-python-deps fonttools==4.69.1 uharfbuzz==0.52.0 lxml
PYTHONPATH=build/686-python-deps python3 tests/font/686-make-sequence-fixtures.py
make -j2 all
make suite SUITE=tests/suites/686-named-variation-sequence-matching.cpp
# After pushing:
make -j2 asan-suite SUITE=tests/suites/686-named-variation-sequence-matching.cpp
python3 tests/font/686-check-sequence-render.py --binary build/litebird
```

The real CLI check uses known square outlines/advances and an independent PNG
reader: ink extent and black area improve **6/14 → 14/14** against base
`84c2af64`. This is not an external-browser screenshot oracle.

Final suite, regression and controlled-cost results: pending.

## Still open

Installed-font discovery for sequence support is **not implemented**: when
no named family supports FE0E/FE0F, nominal base matching is used, even if an
unnamed installed font could support the sequence. This is a deliberate
incomplete portion of CSS cluster fallback, not full conformance. General
base/mark/grapheme matching, normalization-aware family eligibility, broader
script-specific shaping and emoji/color/presentation policy remain open.
Asynchronous loading, successful-source refetch after eviction and bounded
family-list-resolution storage remain separate. This change adds a second
named traversal for eligible pairs when none supports the sequence; it does
not promise a speed or RSS improvement.
