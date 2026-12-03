# Phase 721: canonical font-pair equivalence is more than direct composition

## What was wrong

Phase 707/718's isolated base + one nonzero-CCC mark matcher only looked up
the original pair in the Unicode composition table. It missed singleton
aliases (`A + U+0341`, `Å + acute`), recursive decompositions and canonical
reordering across a precomposed base (`Â + dot below → Ậ`). A named or
installed font containing the single NFC equivalent could not win. This is
ROADMAP Tier 1 fonts / Wave 1 and task 656, not broader segmentation.

Selecting that font alone is insufficient: font-aware shaping can preserve
unsupported intermediate characters rather than discover the single target.
CSS Fonts' canonical-equivalent branch explicitly uses the equivalent glyph.
The old path passed the original input to the selected face regardless.

## What changed

Retain the fast direct-composition lookup. On a miss, use the shared Unicode
17 canonical **NFD**, CCC and composition tables to decompose the two input
scalars, stably reorder their nonzero-CCC components and require every
component to compose to a single NFC scalar. A 32-scalar stack buffer bounds
the work and fails closed if the trusted tables ever exceed it; there is no
new heap allocation or cache. This is a single-result test, not a replacement
for the engine's general Unicode normalizer. An uncomposed component means
NFC would contain multiple scalars and cannot qualify. Hangul plus a nonzero-
CCC mark cannot normalize to one scalar; no Hangul composition algorithm is
needed by this restricted operation. Compatibility decompositions are not used.

Named matching still chooses style/weight first and tries members newest
first. Range eligibility must correspond to the original pair or its single
NFC equivalent, and that representation's glyph coverage must succeed in one
physical member. Named support remains before installed discovery. Installed
matching retains requested primary, loaded, then lazily discovered order and
the 24 valid active-face cap. No nominal one-codepoint API changes meaning.

The internal matchers report whether only the canonical representation
succeeded. For that branch, append the supported NFC scalar to the shaping
run and consume the original mark, retaining the original base's UTF-8 byte
cluster. Literal-pair matches continue to shape the original text; this also
preserves the selected face's mark positioning and font-aware normalization.
Shared glyph owners, synthetic slant, selector handling and the legacy
single-family RTL path are reused. The isolated-pair recognizer is unchanged.

CSS Fonts 4 **Cluster matching**, step 1.2, pinned at CSSWG commit
[`ccbabac02fdc3a45f406fb6cc855cd3ec6bf3321`](https://github.com/w3c/csswg-drafts/blob/ccbabac02fdc3a45f406fb6cc855cd3ec6bf3321/css-fonts-4/Overview.bs),
asks for canonical equivalence to a single character and that character's
glyph, not merely a direct composition lookup. Installed combining-cluster
fallback remains the optional policy chosen in Phase 718, within existing
discovery limits. No new script or emoji presentation policy is introduced.

## Independent evidence and reproduction

`721-{base,composite,literal}.ttf` derive from the attributed public-domain/CC0 Ahem.
The generator uses fontTools **4.69.1**, Python Unicode **14.0.0** NFD/NFC
and uharfbuzz **0.52.0 / HarfBuzz 12.1.0**. It records actual cmap/metrics,
versions and hashes, plus **1165 enumerated canonical two-scalar spellings**
of single characters and 20 explicit named/installed expected-run cases.
The inventory comes from Python's independent canonical decompositions,
singleton alternatives and reordering candidates, not the engine's tables.
Each inventory face is restricted to the independently expected NFC scalar,
so the shared square glyph cannot hide a wrong normalization result.
It is not claimed to enumerate every Unicode 17 matching unit.

Expected CSS face decisions are explicit contracts. For the canonical branch,
Python NFC supplies the single input which HarfBuzz shapes; clusters are
mapped back to the original pair's base byte. HarfBuzz shapes the expected
runs, **not CSS family fallback**. In particular, running HarfBuzz directly
on `A + U+0341` in a composite-only font can leave .notdef glyphs; such raw
font-aware normalization is not this CSS branch's oracle. Original literal-
pair shaping remains covered by earlier font suites and CLI regressions.
A literal-alias font deliberately omits the canonical combining mark but
contains the original mark and NFC glyph. With an unrestricted range its
original two glyphs must survive; with a composite-only range the single NFC
glyph must be used. This catches confusing raw cmap presence with eligibility.
Known 20px square outlines, a positioned 4px mark, and 20/40/60px face
sentinels distinguish the chosen face. Real CLI checks use the independent PNG reader's ink extent/black area,
not browser screenshot parity.

The fixture host uses existing public objects to configure base-only primary
faces and fallback paths, then invokes the unmodified application entry point
(symbol renamed at compile time). It does not install system fonts or add a
production test switch. It is a configured host, not default OS discovery.
The standalone suite restores the renderer singleton and exercises installed
fixtures even on bitmap-only hosts; primary-specific checks are conditional.

```sh
python3 -m pip install --target build/721-python-deps fonttools==4.69.1 uharfbuzz==0.52.0 lxml
PYTHONPATH=build/721-python-deps python3 tests/font/721-make-normalized-pair-oracle.py
# Before engine edits, save baseline and fixture host:
make -j2 all
cp build/litebird build/litebird-before-721
python3 tests/font/721-build-cli-fixture.py --output build/721-cli-before
# After edits:
make -j2 all
make suite SUITE=tests/suites/721-normalized-font-pairs.cpp
python3 tests/font/721-build-cli-fixture.py
python3 tests/font/721-check-normalized-pair-render.py
# Push first; canonical own-suite sanitizer command:
make -j2 asan-suite SUITE=tests/suites/721-normalized-font-pairs.cpp
# Alone, after other checks finish:
python3 tests/font/721-measure-normalized-pair-cost.py --before build/721-cli-before --reps 31
```

Baseline `a284d0f1` / main `bf9005ce`: **7/20** configured CLI cases pass;
the standalone suite fails on the first singleton-mark equivalent.
The suite also checks style/weight before coverage, original versus NFC
unicode-range eligibility, lazy fetches, owners after registry reset,
compatibility/exclusion/multi-scalar negatives, larger-cluster/join-context
exclusions, nominal APIs, synthetic italic, original byte clusters and actual
CSS layout. The normal suite now passes **8910 checks**, including all
**1165** enumerated canonical pairs; configured real CLI improves
**7/20 → 20/20**. That baseline result was repeated against exact main
`5bcce9f2` after merging it into this branch at `ac1a6316` (engine change
`719b7964`, refined tests/representation contract `9978a6f5`). On that merged
tree:

- **8910 normal + 8910 canonical ASan/UBSan checks**, no sanitizer report.
- Full plain **750/750 engine suites + 114 cross-origin checks**.
- HTML **1973/1973**, JS **1153/1158**, DOM **678/678**, URL **1188/1188**,
  XML **1718/1718 + 261 canonical forms**, WPT **9570/9824** with 254 listed
  failures and zero new. No expectation or floor changes.
- Differential parse5 **6000** pages, zero corrected differences; XML
  **4000** documents, zero differences where both references agree;
  **3000** round trips unchanged.
- Render assertions **73/75 + 2 recorded failures**, body-origin **41/41**,
  Canvas PNG readback **45016/45016**.
- Existing font CLI: Phase 661 **12/12**, Phase 669 **3/3**, Phase 684
  **11/11**, Phase 686 **14/14**, Phase 707 **14/14**.

Remaining pixel regression, isolated fuzzing and controlled costs follow
when their runs end.

## Still open

Complete UAX #29/multi-mark matching, canonical matching of larger input
clusters, aggregation across composite subset members, installed matching of
larger clusters, wider script/emoji shaping and presentation, platform font
discovery beyond the current directories/cap, asynchronous loading,
successful-source eviction refetch, installed-file failure retention and
bounded family-list resolution remain open. Nominal cmap coverage is not
proof of every script's required shaping behavior. This is not complete CSS
cluster fallback or a change to general within-face shaping normalization.
