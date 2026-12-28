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

Results on engine commit `3775b165`, strengthened suite head `f5d0535d`:

- **580 plain + 580 canonical ASan/UBSan checks**, no sanitizer report.
- Full plain **707/707 engine suites + 114 cross-origin checks**.
- HTML **1973/1973**, JS **1153/1158**, DOM **678/678**, URL **1188/1188**,
  XML **1718/1718 + 261 canonical forms**, WPT **9570/9824**, 254 listed
  failures, zero new. No expectation or floor lowered.
- Differential parse5 **6000** pages: zero corrected differences; XML
  **4000** documents: zero differences where both oracles agree; **3000**
  round trips unchanged.
- Existing render assertions **73/75 + 2 recorded failures**, body-origin
  **41/41**, Canvas PNG readback **45016/45016**. Strict before/after pixel
  diff: **116 existing pages, zero pixels different**, tolerance zero.
- Existing font CLI: Phase 661 **12/12**, Phase 669 **3/3**, Phase 684
  **11/11**. New known-ink CLI **14/14**.
- Isolated `make -j1 fuzz`: zero findings, 400 parser mutations, 400 pipeline
  runs, 1927 XML documents / 600 mutations, 2400 media cases, 5009 colors;
  Brotli 53 valid / 49 cap / 6 invalid / 2000 mutations. This is generic
  regression fuzzing, not a new font mutation campaign.
- Documentation/suite shape, byte-identical fixture regeneration,
  `make check-numbers`, Python compilation and `git diff --check` pass.

### Controlled cost

Run alone, after the fuzz job finished:

```sh
python3 tests/font/686-measure-sequence-cost.py --before build/litebird-before-686 --after build/litebird
```

Native child-process medians, **11 rotating repetitions plus one warmup**;
base `84c2af64`, an identical copy of that binary, and engine `3775b165`.
Each font workload has 200 repeated text elements. First four have exactly
identical full RGBA; the last intentionally changes output.

| Workload | Base ms / RSS KiB | Base copy ms / RSS KiB | Current ms / RSS KiB |
| --- | ---: | ---: | ---: |
| System control | 39.614 / 26968 | 40.635 / 26868 | 40.160 / 26852 |
| Ordinary named text | 40.573 / 26180 | 39.988 / 26244 | 40.485 / 26084 |
| First family supports UVS | 41.085 / 26336 | 40.326 / 26360 | 41.088 / 26364 |
| No named family supports UVS | 40.054 / 26296 | 40.384 / 26404 | 42.011 / 26184 |
| Later family supports UVS | 41.622 / 26352 | 41.351 / 26292 | 40.871 / 26232 |

The missing-sequence workload is **4.9% slower than base** (copy drift 0.8%),
consistent with the extra unsuccessful named traversal. This is a cost,
not dismissed as noise. Others are within 1.4% of base, with system-control
copy drift 2.6%; no general speed or RSS improvement is claimed. No new
persistent fields or per-glyph storage were added. The optimized binary
stays **16,387,552 bytes** on this toolchain; unchanged size is not a claim
that generated instructions are identical.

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
