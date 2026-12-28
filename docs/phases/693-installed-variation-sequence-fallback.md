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

Baseline `872a823a` fixture-host CLI: **4/14 → 14/14** after.
Final engine `5c9b5608`, test-only portability/scope head `c3f481ad`:

- **526 plain + 526 canonical ASan/UBSan checks**, no sanitizer report.
  Primary-specific checks are conditional on a loaded system primary; the
  installed fixtures also run on bitmap-only hosts. This host has separate
  regular/bold primaries and exercises both.
- Full plain **722/722 suites + 114 cross-origin checks**. Final suite and
  full plain binary were rebuilt after the test-only guard refinement.
- HTML **1973/1973**, JS **1153/1158**, DOM **678/678**, URL **1188/1188**,
  XML **1718/1718 + 261 canonical forms**, WPT **9570/9824** with 254 listed
  failures and zero new. No expectation or floor was lowered.
- Differential parse5 **6000** pages, zero corrected differences; XML
  **4000** documents, zero differences where both oracles agree; **3000**
  round trips unchanged.
- Existing render assertions **73/75 + 2 recorded failures**, body-origin
  **41/41**, Canvas PNG readback **45016/45016**. Strict before/after RGBA
  difference across **116 existing pages: zero changed pixels**, tolerance 0.
- Existing font CLI: Phase 661 **12/12**, Phase 669 **3/3**, Phase 684
  **11/11**, Phase 686 **14/14**. Configured new CLI host **14/14**.
- Isolated `make -j1 fuzz`: zero findings, 400 parser mutations, 400 pipeline
  runs, 1927 XML documents / 600 mutations, 2400 media cases, 5009 colors;
  Brotli 53 valid / 49 cap / 6 invalid / 2000 mutations. Generic regression
  fuzzing, not a new font-specific mutation campaign.
- Byte-identical fixture regeneration, Python compilation, documentation /
  suite shape, `make check-numbers` and `git diff --check` pass.

### Controlled cost and variability

Run after all other checks finished, with no other workload:

```sh
python3 tests/font/693-measure-installed-cost.py --before build/693-cli-before --after build/693-cli --reps 31
```

Native child-process medians with **31 rotating repetitions plus one warmup**,
base `872a823a`, an identical copy, and engine `5c9b5608`. Each font workload
has 200 text elements. The first four have exactly identical RGBA; installed
sequence output intentionally changes. The missing-sequence case supplies
24 valid plain faces to exercise the active cap.

| Workload | Base ms / RSS KiB | Identical copy ms / RSS KiB | Current ms / RSS KiB |
| --- | ---: | ---: | ---: |
| System control | 47.876 / 27120 | 45.720 / 27120 | 48.178 / 26800 |
| Ordinary named text | 44.420 / 26268 | 44.965 / 26268 | 43.408 / 25936 |
| Named UVS support | 43.750 / 26428 | 43.776 / 26508 | 43.386 / 25980 |
| Missing UVS, 24 faces | 50.458 / 26372 | 47.652 / 26368 | 51.438 / 26576 |
| Installed UVS support | 49.278 / 26440 | 53.448 / 26156 | 49.988 / 26152 |

Current wall time ranges -2.3% to +1.9% against base in this longer pass;
identical-copy drift reaches 8.5%. This does **not** establish a speed/RSS
gain or exclude a small regression. Two preceding 11-repetition exploratory
passes were less stable; for transparency their wall-time medians were:

| Workload | Pass 1 base / copy / now ms | Pass 2 base / copy / now ms |
| --- | ---: | ---: |
| System | 43.557 / 43.708 / 44.132 | 42.812 / 44.700 / 41.766 |
| Ordinary | 44.788 / 44.552 / 45.766 | 43.086 / 41.785 / 44.511 |
| Named UVS | 41.465 / 42.027 / 49.550 | 40.214 / 42.118 / 42.994 |
| Missing UVS | 39.965 / 42.828 / 45.119 | 44.259 / 41.580 / 41.864 |
| Installed UVS | 43.009 / 44.278 / 45.064 | 40.012 / 40.694 / 41.666 |

Named-UVS slowdowns of 19.5% / 6.9% in those short passes did not reproduce
in the 31-repetition pass; they are not omitted or treated as proof that the
change is cost-free. The correctness change adds real work on unsupported
pairs: loading the remaining discovered faces once, then scanning them on
later misses. Each active fallback now has a shared allocation/control block;
callers retaining old glyphs may keep additional faces alive across resets.
The production binary changes **16,444,904 → 16,441,128 bytes** on this
compiler; the configured CLI host **16,454,120 → 16,454,440 bytes**. These are
size observations, not a general memory or performance improvement.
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
