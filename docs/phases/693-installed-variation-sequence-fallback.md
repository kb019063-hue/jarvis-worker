# Phase 693: try installed fonts before ignoring FE0E/FE0F

## What was wrong

Phase 686 matched FE0E/FE0F across named families, but a miss immediately
matched the nominal base. A supporting installed face was never searched if
a named font or the primary covered the base. Explicit UVS-only bases were
also missed. This continues ROADMAP Tier 1 fonts / Wave 1, not general
cluster fallback or color/emoji presentation policy.

A necessary lifetime dependency accompanied the search: installed fallback
faces were values in a growing vector. Loading another face invalidated raw
pointers already stored in face runs. Clearing the bitmap cache on growth
did not repair those pointers. Sequence searching can exercise this in one
string, so retaining stable installed faces is part of this slice.

## What changed

- After named-family/composite sequence matching misses, search the requested
  weight's primary, loaded installed faces, then remaining discovered paths
  for complete FE0E/FE0F coverage. Reuse cmap14 lookup; explicit non-default
  mappings need not have nominal base cmap coverage. Return null on a failed
  pair search, then run the existing nominal named/base fallback procedure.
- Extract installed lookup shared with one-codepoint matching. Preserve
  regular/bold primary selection, discovery order, lazy stop at the first
  match and the **24 valid loaded-face cap**. Missing and invalid paths are
  skipped as before. No fresh discovery service or unbounded scan is added.
- Keep installed faces in shared owners with stable addresses, and retain
  those owners in face runs/emitted glyphs just as for named webfont faces.
  Adding another installed face no longer needs to empty bitmap caches;
  `set_fallbacks` still does. Old glyphs retain their data across replacement
  of the fallback list. The active registry cap does not cap faces retained
  by callers holding old shaped glyphs.
- Keep selectors on their preceding face; successful sequence matching can
  override the legacy single-family RTL run heuristic. Other selectors do
  not change font selection. Installed faces synthesize requested italic as
  before; named style/weight/unicode-range matching is unchanged.

CSS Fonts 4's **Cluster matching** and **font-variant-emoji** sections, pinned
and read in Phase 686 at CSSWG commit
[`ccbabac02fdc3a45f406fb6cc855cd3ec6bf3321`](https://github.com/w3c/csswg-drafts/blob/ccbabac02fdc3a45f406fb6cc855cd3ec6bf3321/css-fonts-4/Overview.bs),
require installed sequence fallback before nominal base fallback and say
selectors other than FE0E/FE0F do not affect font selection. This change
implements that search **within the engine's existing discovered set/cap**,
not every installed font on an arbitrary platform.

## Independent evidence and reproduction

`693-make-installed-oracle.py` uses **fontTools 4.69.1**, **uharfbuzz 0.52.0 /
HarfBuzz 12.1.0**. It reuses the attributed public-domain/CC0 Ahem derivatives
from Phase 686 and generates one disjoint installed face with a 4em UVS
advance. It reads back its cmap14 and metrics and asserts the intended
mapping. File hashes and pinned versions are in `693-installed-oracle.json`.
The expected matching decisions are explicit CSS contracts; HarfBuzz shapes
the expected runs, **not** CSS family fallback. Tests compare glyphs,
advances, offsets, UTF-8 byte clusters and an independent per-face sentinel.
The manifest uses literal UTF-8 for the internal C++ JSON helper.

The standalone suite covers named-before-installed, installed default and
non-default sequences, FE0E/FE0F, supplementary/UVS-only bases, RTL, unsupported
and repeated selectors, non-emoji selectors, two installed faces in one run,
regular/bold primaries, synthetic italic, lazy stopping, already-loaded
nominal misses, invalid paths, the cap/reset contract and actual CSS layout.
Emitted glyphs are used again after vector growth, file deletion and registry
reset. Ordinary one-codepoint fallback also gets explicit ownership coverage.

The CLI fixture host calls only the existing public `set_fallbacks`, then
invokes **the unmodified application entry point** compiled with its symbol
renamed. This avoids installing test fonts into host system directories or
adding a production CLI/environment switch solely for tests. It is a
configured host running the real HTML/CSS/layout/paint/PNG CLI, not a claim
that default OS discovery found these fixtures. Its independent PNG reader
checks known 20px-square ink extent and black area, not browser screenshots.

```sh
python3 -m pip install --target build/693-python-deps fonttools==4.69.1 uharfbuzz==0.52.0 lxml
PYTHONPATH=build/693-python-deps python3 tests/font/693-make-installed-oracle.py
make -j2 all
python3 tests/font/693-build-cli-fixture.py
python3 tests/font/693-check-installed-render.py --binary build/693-cli
make suite SUITE=tests/suites/693-installed-variation-sequences.cpp
# Push first, then the canonical own-suite sanitizer command:
make -j2 asan-suite SUITE=tests/suites/693-installed-variation-sequences.cpp
```

Baseline `872a823a` fixture-host CLI: **4/14**. Final results pending.
Preserve a baseline configured-host binary before changing the engine:
`python3 tests/font/693-build-cli-fixture.py --output build/693-cli-before`.
No expectations or floors are lowered.

## Still open

General grapheme/base-mark and normalization-aware family matching,
script-specific shaping beyond existing preprocessing, emoji/color/presentation
policy, platform font discovery beyond the current directories/cap, async
loading, installed-file failure retention and successful-source refetch after
webfont cache eviction remain open. Direct pointers returned by `face_for`
have their existing registry lifetime; callers needing survival across resets
must retain the owners in `ShapedGlyph`. Primary faces still belong to the
renderer itself. This is not complete CSS cluster fallback.
