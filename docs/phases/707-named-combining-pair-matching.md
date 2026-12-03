# Phase 707: choose one named face for an isolated combining pair

## What was wrong

Named-family matching asked each codepoint separately. A first family that
covered A but not its combining ring won A, even if a later family covered
the entire pair or its canonical single-character equivalent. Mark shaping
cannot repair a font boundary already inserted between the base and mark.
This is the next bounded slice of ROADMAP Tier 1 fonts / Wave 1 and task 656.

## What changed

For an isolated base followed by one nonzero-CCC combining mark, try the
ordered named families before nominal per-codepoint fallback. Within each
family, choose style/weight first and inspect eligible physical members
newest first, accepting nominal coverage of both characters or a supported
direct canonical composite. Keep the mark on the successful base face, then
let the existing font-aware normalization and shaping operate on the run.
No public one-codepoint API changes its nominal-cmap meaning.

Range eligibility is computed before loading: the original pair must both
be in the member's unicode-range, or its canonical composite must be in it.
The corresponding glyph coverage must also succeed in that same physical
member. This slice does not assemble a pair from disjoint range-subset
members. Failed source lists retain the existing memoized state; successful
emitted webfont glyphs retain shared owners across registry/cache resets.
Synthetic italic and UTF-8 source-cluster mapping use the existing run path.

The pair recognizer uses the shared Unicode CCC and composition tables. It
rejects a mark/ignorable/C0 control as a base, adjacent join controls, a third
mark/selector/continuation, and script boundaries. This is deliberately
**not UAX #29 segmentation**. Direct composition includes Å + acute → Ǻ;
it is not a new general NFC normalizer for arbitrary singleton mappings or
decomposable second characters. Unmatched pairs retain the existing nominal
fallback. FE0E/FE0F matching and the legacy single-family RTL heuristic are
left in place; a successful named pair, like a successful variation sequence,
can override that heuristic for the pair itself.

CSS Fonts 4 **Cluster matching**, pinned at CSSWG commit
[`ccbabac02fdc3a45f406fb6cc855cd3ec6bf3321`](https://github.com/w3c/csswg-drafts/blob/ccbabac02fdc3a45f406fb6cc855cd3ec6bf3321/css-fonts-4/Overview.bs),
tries supported sequences and canonically equivalent single characters in
each family before advancing. This implements only the bounded named-pair
slice above, not complete support for that algorithm or arbitrary scripts.

## Independent evidence and reproduction

The three committed fonts are derivatives of the attributed public-domain /
CC0 Ahem in `tests/wpt/fonts/Ahem.ttf`. The generator uses fontTools 4.69.1,
Python Unicode 14.0.0 NFC, and uharfbuzz 0.52.0 / HarfBuzz 12.1.0. It reads
back actual cmap/metrics, records hashes/versions, and shapes explicitly
chosen expected family runs. HarfBuzz supplies independent glyphs, advances,
offsets and clusters; it **does not choose CSS fallback families**. The CSS
family choices are explicit contracts, not results copied from this engine.

All ordinary outlines are 20px squares, with distinct 20/40/60px sentinel
advances. Whole-pair fonts also contain a zero-advance 4px mark and explicit
GPOS anchors. Composite-only fonts omit the pair's nominal characters. The
real CLI checker uses an independent PNG reader and absolute ink extent /
black area (including the positioned mark), not browser screenshot parity.
The page has padding so raised marks do not clip at the top viewport edge.

```sh
python3 -m pip install --target build/707-python-deps fonttools==4.69.1 uharfbuzz==0.52.0 lxml
PYTHONPATH=build/707-python-deps python3 tests/font/707-make-combining-fixtures.py
make -j2 all
make suite SUITE=tests/suites/707-named-combining-pairs.cpp
python3 tests/font/707-check-combining-render.py --binary build/litebird
# Push first, then the canonical own-suite sanitizer command:
make -j2 asan-suite SUITE=tests/suites/707-named-combining-pairs.cpp
# Alone, after checks finish, with an unchanged saved baseline:
python3 tests/font/707-measure-combining-cost.py --before build/litebird-before-707 --reps 31
```

The fixture generator is byte-identical across repeated runs. The real CLI
improves **3/14 → 14/14** against baseline `d9b3092f` (main `40ceb6d0`).
Cases include both family orders, whole-pair versus composite priority,
Greek, Hebrew, supplementary base and mark, nested canonical composition,
style/weight-before-coverage, reverse member order, unicode-range alternatives,
lazy source successes/failures, retained owners, synthetic italic, nominal
API preservation, multi-mark/join-context exclusions and actual CSS layout.

Engine commit `3aa59e36`, expanded tests `9e3d49ee`, documentation head
`c2538440`:

- **589 plain + 589 canonical ASan/UBSan checks**, no sanitizer report.
- Full plain **730/730 engine suites + 114 cross-origin checks**.
- HTML **1973/1973**, JS **1153/1158**, DOM **678/678**, URL **1188/1188**,
  XML **1718/1718 + 261 canonical forms**, WPT **9570/9824** with 254 listed
  failures and zero new. No floor or expectation changed.
- Differential parse5 **6000** pages, zero corrected differences; XML
  **4000** documents, zero differences where both references agree;
  **3000** round trips unchanged.
- Render assertions **73/75 + 2 recorded failures**, body-origin **41/41**,
  Canvas PNG readback **45016/45016**. Strict before/after RGBA comparison
  across **116 existing pages: zero changed pixels**, tolerance 0.
- Existing font CLI: Phase 661 **12/12**, Phase 669 **3/3**, Phase 684
  **11/11**, Phase 686 **14/14**, Phase 693 configured CLI **14/14**.
  New ordinary CLI **14/14**, from baseline **3/14**.
- Byte-identical fixture regeneration, Python compilation, documentation /
  suite shape and `git diff --check` pass.

Isolated generic fuzzing and controlled costs are recorded below once their
runs end.

## Still open

Complete UAX #29/multi-mark matching, general canonical equivalence beyond
direct pairs, whole-cluster matching across composite subset members,
installed whole-cluster discovery, broader script/emoji/presentation policy,
platform discovery beyond the existing directories/cap, async font loading,
successful-source eviction refetch, installed-file failure retention and
bounded family-list resolution remain open. Nominal cmap coverage is not a
proof of every script's required shaping behavior. This is not complete CSS
cluster fallback.
